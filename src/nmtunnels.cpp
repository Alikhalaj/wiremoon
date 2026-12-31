#include "nmtunnels.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QFile>
#include <QProcess>

#include <functional>

using MapList = QList<QVariantMap>;

namespace {

const QString nm = "org.freedesktop.NetworkManager";
const QString nmPath = "/org/freedesktop/NetworkManager";
const QString settingsInterface = nm + ".Settings";
const QString profileInterface = nm + ".Settings.Connection";
const QString activeInterface = nm + ".Connection.Active";

QDBusMessage call(const QString &path, const QString &interface, const QString &method,
                  const QVariantList &arguments = {}, int timeout = 5000) {
    QDBusMessage message = QDBusMessage::createMethodCall(nm, path, interface, method);
    message.setArguments(arguments);
    return QDBusConnection::systemBus().call(message, QDBus::Block, timeout);
}

QVariant nmProperty(const QString &path, const QString &interface, const QString &name) {
    const QDBusReply<QDBusVariant> reply =
        call(path, "org.freedesktop.DBus.Properties", "Get", {interface, name});
    return reply.isValid() ? reply.value().variant() : QVariant();
}

// Lists of maps arrive packed from the bus, and unpacked from toSettings().
MapList maps(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QDBusArgument>() ? qdbus_cast<MapList>(value)
                                                                    : value.value<MapList>();
}

QString profilePath(const QString &id) {
    const QDBusReply<QDBusObjectPath> reply =
        call(nmPath + "/Settings", settingsInterface, "GetConnectionByUuid", {id});
    return reply.isValid() ? reply.value().path() : QString();
}

// An action may wait for the user to authenticate, so it gets time.
QString errorOf(const QDBusMessage &reply) {
    return reply.type() == QDBusMessage::ErrorMessage ? reply.errorMessage() : QString();
}

QString deactivateNow(const QString &id) {
    const auto active = qdbus_cast<QList<QDBusObjectPath>>(nmProperty(nmPath, nm, "ActiveConnections"));
    for (const QDBusObjectPath &path : active)
        if (nmProperty(path.path(), activeInterface, "Uuid").toString() == id)
            return errorOf(call(nmPath, nm, "DeactivateConnection", {QVariant::fromValue(path)}, 60000));
    return {};
}

QString activateNow(const QString &path) {
    const QVariant none = QVariant::fromValue(QDBusObjectPath("/"));
    return errorOf(call(nmPath, nm, "ActivateConnection",
                        {QVariant::fromValue(QDBusObjectPath(path)), none, none}, 60000));
}

} // namespace

NmTunnels::NmTunnels(QObject *parent) : Tunnels(parent) {
    qDBusRegisterMetaType<NmSettings>();
    qDBusRegisterMetaType<MapList>();
    m_actions.setMaxThreadCount(1);
    m_reads.setMaxThreadCount(1);

    // One change arrives as several signals; read once they settle.
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(50);
    connect(&m_debounce, &QTimer::timeout, this, &NmTunnels::load);

    QDBusConnection bus = QDBusConnection::systemBus();
    bus.connect(nm, nmPath + "/Settings", settingsInterface, "NewConnection", this, SLOT(somethingChanged()));
    bus.connect(nm, nmPath + "/Settings", settingsInterface, "ConnectionRemoved", this, SLOT(somethingChanged()));
    bus.connect(nm, QString(), profileInterface, "Updated", this, SLOT(somethingChanged()));
    bus.connect(nm, QString(), activeInterface, "StateChanged", this,
                SLOT(activeStateChanged(uint,uint,QDBusMessage)));
    auto *watcher = new QDBusServiceWatcher(nm, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &NmTunnels::somethingChanged);
}

NmTunnels::~NmTunnels() {
    m_reads.waitForDone();
    m_actions.waitForDone();
}

void NmTunnels::somethingChanged() {
    m_debounce.start();
}

void NmTunnels::activeStateChanged(uint state, uint reason, const QDBusMessage &message) {
    // Deactivated (4) for a reason other than unknown, none, or the user
    // asking: the tunnel didn't come up, or fell over.
    const QString id = m_active.value(message.path());
    if (state == 4 && reason > 2 && !id.isEmpty()) {
        for (const Tunnel &tunnel : std::as_const(m_tunnels))
            if (tunnel.id == id)
                emit failed(tr("%1 was disconnected. The log says why.").arg(tunnel.name));
    }
    somethingChanged();
}

void NmTunnels::refresh() {
    load();
}

void NmTunnels::load() {
    if (m_loading) {
        m_loadAgain = true;
        return;
    }
    m_loading = true;
    m_reads.start([this] {
        const Snapshot snapshot = read();
        QMetaObject::invokeMethod(this, [this, snapshot] {
            m_loading = false;
            m_tunnels = snapshot.tunnels;
            m_active = snapshot.active;
            emit changed();
            if (snapshot.error != m_lastError && !snapshot.error.isEmpty())
                emit failed(snapshot.error);
            m_lastError = snapshot.error;
            if (std::exchange(m_loadAgain, false))
                load();
        });
    });
}

NmTunnels::Snapshot NmTunnels::read() {
    Snapshot snapshot;
    const QDBusReply<QList<QDBusObjectPath>> profiles =
        call(nmPath + "/Settings", settingsInterface, "ListConnections");
    if (!profiles.isValid()) {
        snapshot.error = tr("NetworkManager isn't answering: %1").arg(profiles.error().message());
        return snapshot;
    }
    for (const QDBusObjectPath &path : profiles.value()) {
        const QDBusReply<NmSettings> reply = call(path.path(), profileInterface, "GetSettings");
        if (!reply.isValid() || reply.value().value("connection").value("type") != "wireguard")
            continue;
        NmSettings settings = reply.value();

        // Secrets come apart from the rest; peers repeat with their keys only.
        const QDBusReply<NmSettings> secrets =
            call(path.path(), profileInterface, "GetSecrets", {QString("wireguard")});
        if (secrets.isValid()) {
            const QVariantMap secret = secrets.value().value("wireguard");
            QVariantMap &wireguard = settings["wireguard"];
            wireguard["private-key"] = secret.value("private-key");
            MapList peers = maps(wireguard.value("peers"));
            for (const QVariantMap &with : maps(secret.value("peers")))
                for (QVariantMap &peer : peers)
                    if (peer.value("public-key") == with.value("public-key") && with.contains("preshared-key"))
                        peer["preshared-key"] = with.value("preshared-key");
            wireguard["peers"] = QVariant::fromValue(peers);
        }
        snapshot.tunnels << fromSettings(settings);
    }

    const auto active = qdbus_cast<QList<QDBusObjectPath>>(nmProperty(nmPath, nm, "ActiveConnections"));
    for (const QDBusObjectPath &path : active) {
        const QString id = nmProperty(path.path(), activeInterface, "Uuid").toString();
        for (Tunnel &tunnel : snapshot.tunnels) {
            if (tunnel.id != id)
                continue;
            snapshot.active[path.path()] = id;
            switch (nmProperty(path.path(), activeInterface, "State").toUInt()) {
            case 1: tunnel.state = Tunnel::Starting; break;
            case 2: tunnel.state = Tunnel::Up; break;
            case 3: tunnel.state = Tunnel::Stopping; break;
            default: break;
            }
        }
    }
    std::sort(snapshot.tunnels.begin(), snapshot.tunnels.end(), [](const Tunnel &a, const Tunnel &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return snapshot;
}

void NmTunnels::run(std::function<QString()> job) {
    m_actions.start([this, job] {
        const QString error = job();
        QMetaObject::invokeMethod(this, [this, error] {
            if (!error.isEmpty())
                emit failed(error);
            somethingChanged();
        });
    });
}

void NmTunnels::save(const Tunnel &tunnel) {
    run([tunnel]() -> QString {
        const QString path = profilePath(tunnel.id);
        if (path.isEmpty())
            return errorOf(call(nmPath + "/Settings", settingsInterface, "AddConnection",
                                {QVariant::fromValue(toSettings(tunnel))}, 60000));

        const QDBusReply<NmSettings> old = call(path, profileInterface, "GetSettings");
        if (!old.isValid())
            return old.error().message();
        const QString error = errorOf(call(path, profileInterface, "Update",
                                           {QVariant::fromValue(toSettings(tunnel, old.value()))}, 60000));
        // An active tunnel runs on the settings it started with until it is
        // activated again. Only its autoconnect changing doesn't need that.
        const Tunnel before = fromSettings(old.value());
        Tunnel after = tunnel;
        const bool sameTunnel = before.name == after.name && [&] {
            // GetSettings has no secrets, so compare without them.
            after.config.privateKey.clear();
            for (WgPeer &peer : after.config.peers)
                peer.presharedKey.clear();
            return before.config.toText() == after.config.toText();
        }();
        if (!error.isEmpty() || (sameTunnel && before.autoconnect != tunnel.autoconnect))
            return error;
        return tunnel.state == Tunnel::Up ? activateNow(path) : QString();
    });
}

void NmTunnels::remove(const QString &id) {
    run([id]() -> QString {
        const QString path = profilePath(id);
        return path.isEmpty() ? QString() : errorOf(call(path, profileInterface, "Delete", {}, 60000));
    });
}

void NmTunnels::activate(const QString &id) {
    run([id] { return activateNow(profilePath(id)); });
}

void NmTunnels::deactivate(const QString &id) {
    run([id] { return deactivateNow(id); });
}

bool NmTunnels::traffic(const QString &interface, quint64 *received, quint64 *sent) const {
    auto count = [&](const QString &name, quint64 *value) {
        QFile file("/sys/class/net/" + interface + "/statistics/" + name);
        bool ok = false;
        if (file.open(QIODevice::ReadOnly))
            *value = file.readAll().trimmed().toULongLong(&ok);
        return ok;
    };
    return !interface.isEmpty() && count("rx_bytes", received) && count("tx_bytes", sent);
}

void NmTunnels::askHandshakes(const QString &interface) {
    auto *process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            emit failed(tr("Could not start pkexec, which reading handshakes needs."));
            process->deleteLater();
        }
    });
    connect(process, &QProcess::finished, this, [this, process, interface](int code) {
        process->deleteLater();
        // 126 is the user dismissing the password dialog.
        if (code == 126)
            return;
        if (code != 0) {
            emit failed(tr("Could not read the handshake: %1")
                            .arg(QString::fromUtf8(process->readAllStandardError()).trimmed()));
            return;
        }
        QHash<QString, qint64> times;
        for (const QByteArray &line : process->readAllStandardOutput().split('\n'))
            if (const QList<QByteArray> parts = line.split('\t'); parts.size() == 2)
                times[QString::fromLatin1(parts[0])] = parts[1].toLongLong();
        emit handshakes(interface, times);
    });
    process->start("pkexec", {"/usr/bin/wg", "show", interface, "latest-handshakes"});
}

QStringList NmTunnels::logCommand() const {
    return {"journalctl", "--unit=NetworkManager", "--output=short-iso", "--no-hostname", "--lines=3000", "--follow"};
}

NmSettings NmTunnels::toSettings(const Tunnel &tunnel, NmSettings base) {
    const WgConfig &config = tunnel.config;

    QVariantMap &connection = base["connection"];
    connection["id"] = tunnel.name;
    connection["uuid"] = tunnel.id;
    connection["type"] = "wireguard";
    connection["interface-name"] = tunnel.interface;
    connection["autoconnect"] = tunnel.autoconnect;

    QVariantMap &wireguard = base["wireguard"];
    wireguard["private-key"] = config.privateKey;
    wireguard["private-key-flags"] = 0u;
    wireguard["listen-port"] = uint(config.listenPort);
    wireguard["fwmark"] = config.fwmark;
    wireguard["mtu"] = uint(config.mtu);
    wireguard["peer-routes"] = config.table != "off";
    MapList peers;
    for (const WgPeer &from : config.peers) {
        QVariantMap peer{{"public-key", from.publicKey}, {"allowed-ips", from.allowedIps}};
        if (!from.presharedKey.isEmpty()) {
            peer["preshared-key"] = from.presharedKey;
            peer["preshared-key-flags"] = 0u;
        }
        if (!from.endpoint.isEmpty())
            peer["endpoint"] = from.endpoint;
        if (from.keepalive)
            peer["persistent-keepalive"] = uint(from.keepalive);
        peers << peer;
    }
    wireguard["peers"] = QVariant::fromValue(peers);

    for (const bool six : {false, true}) {
        QVariantMap &ip = base[six ? "ipv6" : "ipv4"];
        MapList addresses;
        for (const QString &address : config.addresses)
            if (address.contains(':') == six)
                addresses << QVariantMap{{"address", address.section('/', 0, 0)},
                                         {"prefix", address.section('/', 1).toUInt()}};
        QStringList servers;
        for (const QString &server : config.dns)
            if (server.contains(':') == six)
                servers << server;

        // The older spellings of the same settings would compete with these.
        for (const char *old : {"addresses", "dns", "routes"})
            ip.remove(old);
        ip["method"] = addresses.isEmpty() ? "disabled" : "manual";
        ip["address-data"] = QVariant::fromValue(addresses);
        ip["dns-data"] = servers;
        // "~" sends every name to the tunnel's DNS, as nmcli's import does.
        ip["dns-search"] = servers.isEmpty() ? QStringList()
                           : config.dnsSearch.isEmpty() ? QStringList{"~"}
                                                        : config.dnsSearch;
        ip["route-table"] = config.table == "off" ? 0u : config.table.toUInt();
    }
    return base;
}

Tunnel NmTunnels::fromSettings(const NmSettings &settings) {
    Tunnel tunnel;
    const QVariantMap connection = settings.value("connection");
    tunnel.id = connection.value("uuid").toString();
    tunnel.name = connection.value("id").toString();
    tunnel.interface = connection.value("interface-name").toString();
    // NetworkManager leaves out what is at its default, and this one is true.
    tunnel.autoconnect = connection.value("autoconnect", true).toBool();

    const QVariantMap wireguard = settings.value("wireguard");
    WgConfig &config = tunnel.config;
    config.privateKey = wireguard.value("private-key").toString();
    config.listenPort = wireguard.value("listen-port").toInt();
    config.fwmark = wireguard.value("fwmark").toUInt();
    config.mtu = wireguard.value("mtu").toInt();
    for (const QVariantMap &from : maps(wireguard.value("peers"))) {
        WgPeer peer;
        peer.publicKey = from.value("public-key").toString();
        peer.presharedKey = from.value("preshared-key").toString();
        peer.endpoint = from.value("endpoint").toString();
        peer.allowedIps = from.value("allowed-ips").toStringList();
        peer.keepalive = from.value("persistent-keepalive").toInt();
        config.peers << peer;
    }
    for (const char *family : {"ipv4", "ipv6"}) {
        const QVariantMap ip = settings.value(family);
        for (const QVariantMap &address : maps(ip.value("address-data")))
            config.addresses << address.value("address").toString() + '/' + address.value("prefix").toString();
        config.dns << ip.value("dns-data").toStringList();
        for (const QString &domain : ip.value("dns-search").toStringList())
            if (domain != "~" && !config.dnsSearch.contains(domain))
                config.dnsSearch << domain;
        if (const uint table = ip.value("route-table").toUInt())
            config.table = QString::number(table);
    }
    if (!wireguard.value("peer-routes", true).toBool())
        config.table = "off";
    return tunnel;
}
