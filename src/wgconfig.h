#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

struct WgPeer {
    QString publicKey;
    QString presharedKey;
    QString endpoint;
    QStringList allowedIps;
    int keepalive = 0;
};

// A tunnel's configuration, as a wg-quick .conf file describes it.
struct WgConfig {
    Q_DECLARE_TR_FUNCTIONS(WgConfig)

public:
    QString privateKey;
    int listenPort = 0;
    uint fwmark = 0;
    int mtu = 0;
    QString table;
    QStringList addresses;
    QStringList dns;
    QStringList dnsSearch;
    QList<WgPeer> peers;

    // Reads a .conf. On failure *error says which line is wrong and why.
    // Settings that are understood but can't be applied go to *notes.
    static WgConfig parse(const QString &text, QString *error, QStringList *notes = nullptr);
    QString toText() const;

    // Curve25519 keys in WireGuard's base64. An invalid key gives an empty one.
    static QString generatePrivateKey();
    static QString publicKeyFor(const QString &privateKey);
    static bool isKey(const QString &key);
    // A tunnel's name is also its network interface's, so Linux limits it.
    static bool isName(const QString &name);
    static QString nameFromFile(const QString &path);
};
