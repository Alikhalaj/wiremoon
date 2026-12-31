#include "wgconfig.h"

#include <QFileInfo>
#include <QHostAddress>
#include <QRegularExpression>

#include <openssl/evp.h>
#include <openssl/rand.h>

namespace {

bool isAddress(const QString &text) {
    // QHostAddress also takes shorthands such as "10.1", which WireGuard doesn't.
    static const QRegularExpression shorthand("^[0-9.]*$");
    if (shorthand.match(text).hasMatch() && text.count('.') != 3)
        return false;
    QHostAddress address;
    return !text.contains('%') && address.setAddress(text);
}

// "10.0.0.2" and "10.0.0.2/24" both name an address; the result always has a
// prefix, and is empty when the text is neither.
QString withPrefix(const QString &text) {
    const QString address = text.section('/', 0, 0);
    if (!isAddress(address))
        return {};
    const int most = address.contains(':') ? 128 : 32;
    if (!text.contains('/'))
        return address + '/' + QString::number(most);
    bool ok = false;
    const int prefix = text.section('/', 1).toInt(&ok);
    return ok && prefix >= 0 && prefix <= most ? address + '/' + QString::number(prefix) : QString();
}

bool isEndpoint(const QString &text) {
    static const QRegularExpression form("^(?:\\[([0-9A-Fa-f:.]+)\\]|([^\\s:\\[\\]]+)):([0-9]{1,5})$");
    const auto match = form.match(text);
    if (!match.hasMatch() || (!match.captured(1).isEmpty() && !isAddress(match.captured(1))))
        return false;
    const int port = match.captured(3).toInt();
    return port > 0 && port <= 65535;
}

// A number from 0 to most, where "off" is 0.
bool readNumber(const QString &text, uint most, uint *value) {
    bool ok = true;
    const uint number = text.compare("off", Qt::CaseInsensitive) == 0 ? 0 : text.toUInt(&ok, 0);
    if (!ok || number > most)
        return false;
    *value = number;
    return true;
}

} // namespace

WgConfig WgConfig::parse(const QString &text, QString *error, QStringList *notes) {
    WgConfig config;
    enum { Nowhere, Interface, Peer } section = Nowhere;
    error->clear();

    const QStringList lines = text.split('\n');
    for (int i = 0; i < lines.size(); ++i) {
        const QString line = lines[i].section('#', 0, 0).trimmed();
        auto fail = [&](const QString &why) {
            *error = tr("Line %1: %2").arg(QString::number(i + 1), why);
            return WgConfig();
        };
        if (line.isEmpty())
            continue;
        if (line.startsWith('[')) {
            if (line.compare("[Interface]", Qt::CaseInsensitive) == 0) {
                section = Interface;
            } else if (line.compare("[Peer]", Qt::CaseInsensitive) == 0) {
                section = Peer;
                config.peers.append(WgPeer());
            } else {
                return fail(tr("%1 is not a section WireGuard knows").arg(line));
            }
            continue;
        }

        const QString name = line.section('=', 0, 0).trimmed();
        const QString key = name.toLower();
        const QString value = line.section('=', 1).trimmed();
        if (section == Nowhere)
            return fail(tr("this belongs in an [Interface] or [Peer] section"));
        if (!line.contains('=') || value.isEmpty())
            return fail(tr("%1 needs a value").arg(name));

        const QString invalid = tr("%1 is not a valid %2").arg(value, name);
        QStringList items = value.split(',');
        for (QString &item : items)
            item = item.trimmed();
        items.removeAll(QString());
        uint number = 0;

        if (section == Interface) {
            if (key == "privatekey") {
                // The key itself stays out of the message.
                if (!isKey(value))
                    return fail(tr("%1 is not a valid key").arg(name));
                config.privateKey = value;
            } else if (key == "listenport") {
                if (!readNumber(value, 65535, &number))
                    return fail(invalid);
                config.listenPort = int(number);
            } else if (key == "fwmark") {
                if (!readNumber(value, 0xffffffff, &number))
                    return fail(invalid);
                config.fwmark = number;
            } else if (key == "mtu") {
                if (!readNumber(value, 65535, &number))
                    return fail(invalid);
                config.mtu = int(number);
            } else if (key == "address") {
                for (const QString &item : items) {
                    if (withPrefix(item).isEmpty())
                        return fail(tr("%1 is not a valid %2").arg(item, name));
                    config.addresses << withPrefix(item);
                }
            } else if (key == "dns") {
                for (const QString &item : items)
                    (isAddress(item) ? config.dns : config.dnsSearch) << item;
            } else if (key == "table") {
                const QString table = value.toLower();
                if (table != "auto" && table != "off" && !readNumber(table, 0xffffffff, &number))
                    return fail(invalid);
                config.table = table == "auto" ? QString() : table == "off" ? table : QString::number(number);
            } else if (key == "preup" || key == "postup" || key == "predown" || key == "postdown"
                       || key == "saveconfig") {
                if (notes)
                    *notes << tr("%1 is left out: NetworkManager doesn't run a tunnel's scripts.").arg(name);
            } else {
                return fail(tr("%1 is not an [Interface] setting").arg(name));
            }
            continue;
        }

        WgPeer &peer = config.peers.last();
        if (key == "publickey" || key == "presharedkey") {
            if (!isKey(value))
                return fail(tr("%1 is not a valid key").arg(name));
            (key == "publickey" ? peer.publicKey : peer.presharedKey) = value;
        } else if (key == "allowedips") {
            for (const QString &item : items) {
                if (withPrefix(item).isEmpty())
                    return fail(tr("%1 is not a valid %2").arg(item, name));
                peer.allowedIps << withPrefix(item);
            }
        } else if (key == "endpoint") {
            if (!isEndpoint(value))
                return fail(invalid);
            peer.endpoint = value;
        } else if (key == "persistentkeepalive") {
            if (!readNumber(value, 65535, &number))
                return fail(invalid);
            peer.keepalive = int(number);
        } else {
            return fail(tr("%1 is not a [Peer] setting").arg(name));
        }
    }

    if (config.privateKey.isEmpty())
        *error = tr("The [Interface] section needs a PrivateKey.");
    QStringList seen;
    for (const WgPeer &peer : std::as_const(config.peers)) {
        if (peer.publicKey.isEmpty())
            *error = tr("Every [Peer] needs a PublicKey.");
        else if (seen.contains(peer.publicKey))
            *error = tr("Two peers have the same PublicKey.");
        seen << peer.publicKey;
    }
    if (!error->isEmpty())
        return {};

    // NetworkManager keeps DNS servers with the addresses of their family, and
    // refuses them when the tunnel has none.
    QStringList usable;
    for (const QString &server : std::as_const(config.dns)) {
        const bool six = server.contains(':');
        const bool has = std::any_of(config.addresses.cbegin(), config.addresses.cend(),
                                     [six](const QString &address) { return address.contains(':') == six; });
        if (has)
            usable << server;
        else if (notes)
            *notes << tr("DNS server %1 is left out: the tunnel has no address of its kind.").arg(server);
    }
    config.dns = usable;
    return config;
}

QString WgConfig::toText() const {
    QString text = "[Interface]\n";
    auto put = [&text](const char *key, const QString &value) {
        if (!value.isEmpty() && value != "0")
            text += QString("%1 = %2\n").arg(QLatin1String(key), value);
    };
    put("PrivateKey", privateKey);
    put("ListenPort", QString::number(listenPort));
    if (fwmark)
        put("FwMark", "0x" + QString::number(fwmark, 16));
    put("Address", addresses.join(", "));
    put("DNS", (dns + dnsSearch).join(", "));
    put("MTU", QString::number(mtu));
    put("Table", table);
    for (const WgPeer &peer : peers) {
        text += "\n[Peer]\n";
        put("PublicKey", peer.publicKey);
        put("PresharedKey", peer.presharedKey);
        put("AllowedIPs", peer.allowedIps.join(", "));
        put("Endpoint", peer.endpoint);
        put("PersistentKeepalive", QString::number(peer.keepalive));
    }
    return text;
}

QString WgConfig::generatePrivateKey() {
    unsigned char key[32];
    if (RAND_bytes(key, sizeof key) != 1)
        return {};
    // Clamped, as `wg genkey` does.
    key[0] &= 248;
    key[31] = (key[31] & 127) | 64;
    return QByteArray(reinterpret_cast<const char *>(key), sizeof key).toBase64();
}

QString WgConfig::publicKeyFor(const QString &privateKey) {
    if (!isKey(privateKey))
        return {};
    const QByteArray raw = QByteArray::fromBase64(privateKey.toLatin1());
    EVP_PKEY *pair = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, nullptr,
                                                  reinterpret_cast<const unsigned char *>(raw.constData()), 32);
    unsigned char key[32];
    size_t size = sizeof key;
    const bool ok = pair && EVP_PKEY_get_raw_public_key(pair, key, &size) == 1;
    EVP_PKEY_free(pair);
    return ok ? QString(QByteArray(reinterpret_cast<const char *>(key), sizeof key).toBase64()) : QString();
}

bool WgConfig::isKey(const QString &key) {
    const auto decoded = QByteArray::fromBase64Encoding(key.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    return key.size() == 44 && decoded && decoded.decoded.size() == 32;
}

bool WgConfig::isName(const QString &name) {
    static const QRegularExpression form("^[A-Za-z0-9_=+.-]{1,15}$");
    return form.match(name).hasMatch() && name != "." && name != "..";
}

QString WgConfig::nameFromFile(const QString &path) {
    static const QRegularExpression other("[^A-Za-z0-9_=+.-]+");
    const QString name = QFileInfo(path).completeBaseName().replace(other, "-").left(15);
    return isName(name) ? name : QString("wg0");
}
