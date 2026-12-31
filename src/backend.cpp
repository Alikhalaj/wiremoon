#include "backend.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

Backend::Backend(Tunnels *tunnels, FilePicker *picker, QObject *parent)
    : QObject(parent), m_tunnels(tunnels), m_picker(picker) {
    connect(m_tunnels, &Tunnels::changed, this, &Backend::update);
    connect(m_tunnels, &Tunnels::failed, this, [this](const QString &message) { emit notice(message, true); });
    connect(m_tunnels, &Tunnels::handshakes, this,
            [this](const QString &interface, const QHash<QString, qint64> &times) {
        if (m_selected.value("interface") != interface)
            return;
        m_handshakes.clear();
        for (auto it = times.begin(); it != times.end(); ++it)
            m_handshakes[it.key()] = it.value() ? QVariant(QDateTime::fromSecsSinceEpoch(it.value())) : QVariant();
        emit handshakesChanged();
    });
    if (m_picker) {
        connect(m_picker, &FilePicker::openSelected, this, &Backend::importFiles);
        connect(m_picker, &FilePicker::saveSelected, this,
                [this](const QUrl &url) { exportTo(m_exporting, url); });
        connect(m_picker, &FilePicker::failed, this, [this](const QString &message) { emit notice(message, true); });
    }

    // The kernel has no event for traffic, so this is the app's one poll, and
    // it runs only while the selected tunnel is up.
    m_clock.start();
    m_sampler.setInterval(1000);
    connect(&m_sampler, &QTimer::timeout, this, [this] { sample(m_clock.elapsed()); });

    m_logDebounce.setSingleShot(true);
    m_logDebounce.setInterval(50);
    connect(&m_logDebounce, &QTimer::timeout, this, &Backend::logChanged);
    connect(&m_logProcess, &QProcess::readyReadStandardOutput, this, &Backend::readLog);
    connect(&m_logProcess, &QProcess::stateChanged, this, &Backend::followingChanged);
    connect(&m_logProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            emit notice(tr("Could not read the system log."), true);
    });

    resetTraffic();
    m_tunnels->refresh();
}

Backend::~Backend() {
    m_logProcess.disconnect(this);
    m_logProcess.kill();
    m_logProcess.waitForFinished(500);
}

const Tunnel *Backend::find(const QString &id) const {
    for (const Tunnel &tunnel : m_known)
        if (tunnel.id == id)
            return &tunnel;
    return nullptr;
}

int Backend::selectedIndex() const {
    for (int i = 0; i < m_known.size(); ++i)
        if (m_known[i].id == m_selectedId)
            return i;
    return -1;
}

void Backend::update() {
    static const char *const states[] = {"down", "starting", "up", "stopping"};
    const int index = selectedIndex();
    m_known = m_tunnels->tunnels();
    QVariantList list;
    for (const Tunnel &tunnel : std::as_const(m_known))
        list << QVariantMap{{"id", tunnel.id}, {"name", tunnel.name}, {"state", states[tunnel.state]}};
    if (list != m_list || !m_loaded) {
        m_list = list;
        m_loaded = true;
        emit tunnelsChanged();
    }

    if (find(m_arriving))
        m_selectedId = std::exchange(m_arriving, QString());
    if (!find(m_selectedId)) {
        // The selected one went away: take its neighbor. At the start, take
        // the one in use.
        m_selectedId.clear();
        if (index < 0)
            for (const Tunnel &tunnel : std::as_const(m_known))
                if (tunnel.state == Tunnel::Up && m_selectedId.isEmpty())
                    m_selectedId = tunnel.id;
        if (m_selectedId.isEmpty() && !m_known.isEmpty())
            m_selectedId = m_known[qBound(0, index, int(m_known.size()) - 1)].id;
    }

    QVariantMap selected;
    if (const Tunnel *tunnel = find(m_selectedId)) {
        QVariantList peers;
        for (const WgPeer &peer : tunnel->config.peers)
            peers << QVariantMap{{"publicKey", peer.publicKey},
                                 {"endpoint", peer.endpoint},
                                 {"allowedIps", peer.allowedIps.join(", ")},
                                 {"keepalive", peer.keepalive},
                                 {"presharedKey", !peer.presharedKey.isEmpty()}};
        selected = {{"id", tunnel->id},
                    {"name", tunnel->name},
                    {"interface", tunnel->interface},
                    {"state", states[tunnel->state]},
                    {"autoconnect", tunnel->autoconnect},
                    {"publicKey", WgConfig::publicKeyFor(tunnel->config.privateKey)},
                    {"addresses", tunnel->config.addresses.join(", ")},
                    {"dns", (tunnel->config.dns + tunnel->config.dnsSearch).join(", ")},
                    {"listenPort", tunnel->config.listenPort},
                    {"mtu", tunnel->config.mtu},
                    {"peers", peers}};
    }
    if (selected != m_selected) {
        const bool other = selected.value("id") != m_selected.value("id")
                           || selected.value("state") != m_selected.value("state");
        m_selected = selected;
        if (other) {
            m_handshakes.clear();
            emit handshakesChanged();
            resetTraffic();
        }
        emit selectedChanged();
    }
}

void Backend::select(const QString &id) {
    if (id == m_selectedId || !find(id))
        return;
    m_selectedId = id;
    update();
}

void Backend::resetTraffic() {
    m_sampling = false;
    m_receiving.clear();
    m_sending.clear();
    m_traffic = {{"received", 0.0}, {"sent", 0.0}, {"receiving", 0.0}, {"sending", 0.0},
                 {"receivingHistory", QVariantList()}, {"sendingHistory", QVariantList()}, {"known", false}};
    emit trafficChanged();
    if (m_selected.value("state") == "up") {
        sample(m_clock.elapsed());
        m_sampler.start();
    } else {
        m_sampler.stop();
    }
}

void Backend::sample(qint64 now) {
    quint64 received = 0;
    quint64 sent = 0;
    if (!m_tunnels->traffic(m_selected.value("interface").toString(), &received, &sent))
        return;
    if (m_sampling && now > m_lastSample) {
        // A counter that went down belongs to a new interface.
        const double seconds = (now - m_lastSample) / 1000.0;
        const double receiving = received >= m_received ? (received - m_received) / seconds : 0;
        const double sending = sent >= m_sent ? (sent - m_sent) / seconds : 0;
        m_receiving << receiving;
        m_sending << sending;
        while (m_receiving.size() > historyLength) {
            m_receiving.removeFirst();
            m_sending.removeFirst();
        }
        m_traffic["receiving"] = receiving;
        m_traffic["sending"] = sending;
        m_traffic["receivingHistory"] = m_receiving;
        m_traffic["sendingHistory"] = m_sending;
    }
    m_sampling = true;
    m_lastSample = now;
    m_received = received;
    m_sent = sent;
    m_traffic["received"] = double(received);
    m_traffic["sent"] = double(sent);
    m_traffic["known"] = true;
    emit trafficChanged();
}

void Backend::toggle(const QString &id) {
    const Tunnel *tunnel = find(id);
    if (!tunnel || tunnel->state == Tunnel::Stopping)
        return;
    if (tunnel->state != Tunnel::Down) {
        m_tunnels->deactivate(id);
        return;
    }
    // One at a time, as WireGuard for Windows does: two tunnels that both want
    // all traffic would fight over it.
    const QList<Tunnel> known = m_known;
    for (const Tunnel &other : known)
        if (other.id != id && (other.state == Tunnel::Up || other.state == Tunnel::Starting))
            m_tunnels->deactivate(other.id);
    m_tunnels->activate(id);
}

void Backend::setAutoconnect(const QString &id, bool on) {
    if (const Tunnel *found = find(id); found && found->autoconnect != on) {
        Tunnel tunnel = *found;
        tunnel.autoconnect = on;
        m_tunnels->save(tunnel);
    }
}

void Backend::remove(const QString &id) {
    m_tunnels->remove(id);
}

void Backend::askHandshakes() {
    if (m_selected.value("state") == "up")
        m_tunnels->askHandshakes(m_selected.value("interface").toString());
}

void Backend::copy(const QString &text) {
    QGuiApplication::clipboard()->setText(text);
}

void Backend::chooseImport() {
    if (m_picker)
        m_picker->openConfigs();
}

void Backend::chooseExport() {
    const Tunnel *tunnel = find(m_selectedId);
    if (!m_picker || !tunnel)
        return;
    m_exporting = tunnel->id;
    m_picker->saveConfig((WgConfig::isName(tunnel->name) ? tunnel->name : tunnel->interface) + ".conf");
}

QString Backend::freeName(const QString &wanted) const {
    auto taken = [this](const QString &name) {
        return std::any_of(m_known.cbegin(), m_known.cend(), [&](const Tunnel &tunnel) {
            return tunnel.name == name || tunnel.interface == name;
        });
    };
    QString name = wanted;
    for (int i = 2; taken(name); ++i) {
        const QString suffix = '-' + QString::number(i);
        name = wanted.left(15 - suffix.size()) + suffix;
    }
    return name;
}

void Backend::importFiles(const QList<QUrl> &urls) {
    QStringList problems;
    QStringList notes;
    for (const QUrl &url : urls) {
        const QString path = url.toLocalFile();
        const QString fileName = QFileInfo(path).fileName();
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            problems << QString("%1: %2").arg(fileName, file.errorString());
            continue;
        }
        // Far larger than any configuration, and small enough to read here.
        const QByteArray contents = file.read(1 << 20);
        QString error;
        QStringList left;
        Tunnel tunnel;
        tunnel.config = WgConfig::parse(QString::fromUtf8(contents), &error, &left);
        if (!error.isEmpty()) {
            problems << QString("%1: %2").arg(fileName, error);
            continue;
        }
        tunnel.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        tunnel.name = tunnel.interface = freeName(WgConfig::nameFromFile(path));
        // Known at once, so the next file can't take the same name.
        m_known << tunnel;
        m_arriving = tunnel.id;
        notes << left;
        m_tunnels->save(tunnel);
    }
    notes.removeDuplicates();
    if (!problems.isEmpty() || !notes.isEmpty())
        emit notice((problems + notes).join('\n'), !problems.isEmpty());
}

void Backend::exportTo(const QString &id, const QUrl &url) {
    const Tunnel *tunnel = find(id);
    if (!tunnel)
        return;
    // It holds the private key, so only its owner may read it.
    QSaveFile file(url.toLocalFile());
    file.setDirectWriteFallback(false);
    const QByteArray text = tunnel->config.toText().toUtf8();
    if (file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(text) == text.size() && file.commit())
        emit notice(tr("Exported to %1. The file holds the private key, so keep it safe.").arg(file.fileName()), false);
    else
        emit notice(tr("Could not export: %1").arg(file.errorString()), true);
}

QString Backend::newConfig() const {
    WgConfig config;
    config.privateKey = WgConfig::generatePrivateKey();
    return config.toText();
}

QString Backend::configText(const QString &id) const {
    const Tunnel *tunnel = find(id);
    return tunnel ? tunnel->config.toText() : QString();
}

QString Backend::publicKeyIn(const QString &text) const {
    static const QRegularExpression line("^\\s*PrivateKey\\s*=\\s*([A-Za-z0-9+/=]+)",
                                         QRegularExpression::MultilineOption
                                             | QRegularExpression::CaseInsensitiveOption);
    return WgConfig::publicKeyFor(line.match(text).captured(1));
}

QString Backend::save(const QString &id, const QString &name, const QString &text) {
    const Tunnel *old = find(id);
    Tunnel tunnel = old ? *old : Tunnel();
    // NetworkManager allows any name, so one it already had may stay.
    if (!old || name != old->name) {
        if (!WgConfig::isName(name))
            return tr("A name is 1 to 15 letters, digits, or any of _ = + . -");
        for (const Tunnel &other : std::as_const(m_known))
            if (other.id != id && (other.name == name || other.interface == name))
                return tr("There is already a tunnel named %1.").arg(name);
        tunnel.name = tunnel.interface = name;
    }
    QString error;
    QStringList notes;
    tunnel.config = WgConfig::parse(text, &error, &notes);
    if (!error.isEmpty())
        return error;
    if (!old) {
        tunnel.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_arriving = tunnel.id;
    }
    m_tunnels->save(tunnel);
    if (!notes.isEmpty())
        emit notice(notes.join('\n'), false);
    return {};
}

void Backend::highlight(QQuickTextDocument *document, const QColor &section, const QColor &key,
                        const QColor &comment) {
    if (!m_highlighter || m_highlighter->document() != document->textDocument()) {
        delete m_highlighter;
        m_highlighter = new ConfigHighlighter(document->textDocument());
    }
    m_highlighter->setColors(section, key, comment);
}

void Backend::setFollowing(bool follow) {
    if (follow == following())
        return;
    if (follow) {
        m_log.clear();
        emit logChanged();
        QStringList command = m_tunnels->logCommand();
        const QString program = command.takeFirst();
        m_logProcess.start(program, command);
    } else {
        m_logProcess.terminate();
    }
}

void Backend::readLog() {
    static const QRegularExpression form("^(\\S+)T(\\d\\d:\\d\\d:\\d\\d)\\S* \\S+: (?:<(\\w+)>\\s+)?(?:\\[[0-9.]+\\] )?(.*)$");
    while (m_logProcess.canReadLine()) {
        const QString line = QString::fromUtf8(m_logProcess.readLine()).trimmed();
        // NetworkManager logs every connection; keep what is about tunnels.
        const bool ours = line.contains("wireguard", Qt::CaseInsensitive)
                          || std::any_of(m_known.cbegin(), m_known.cend(), [&](const Tunnel &tunnel) {
                                 return line.contains('(' + tunnel.interface + ')') || line.contains(tunnel.id)
                                        || line.contains('\'' + tunnel.name + '\'');
                             });
        const auto match = form.match(line);
        if (!ours || !match.hasMatch())
            continue;
        m_log << QVariantMap{{"date", match.captured(1)}, {"time", match.captured(2)},
                             {"level", match.captured(3)}, {"text", match.captured(4)}};
        while (m_log.size() > 1000)
            m_log.removeFirst();
        if (!m_logDebounce.isActive())
            m_logDebounce.start();
    }
}
