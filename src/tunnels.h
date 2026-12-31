#pragma once

#include <QObject>

#include "wgconfig.h"

struct Tunnel {
    enum State { Down, Starting, Up, Stopping };

    QString id;
    QString name;
    QString interface;
    WgConfig config;
    State state = Down;
    bool autoconnect = false;
};

// Where tunnels live. The app uses NetworkManager; tests and --demo use one
// that only exists in memory. Every action returns at once: its result arrives
// as changed(), or as failed() with a message to show.
class Tunnels : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    virtual QList<Tunnel> tunnels() const = 0;
    virtual void refresh() = 0;
    // Adds the tunnel, or replaces the one with the same id.
    virtual void save(const Tunnel &tunnel) = 0;
    virtual void remove(const QString &id) = 0;
    virtual void activate(const QString &id) = 0;
    virtual void deactivate(const QString &id) = 0;
    // Bytes received and sent since the interface came up.
    virtual bool traffic(const QString &interface, quint64 *received, quint64 *sent) const = 0;
    // Answers with handshakes(). The kernel tells only root, so this may ask
    // for a password.
    virtual void askHandshakes(const QString &interface) = 0;
    virtual QStringList logCommand() const = 0;

signals:
    void changed();
    void failed(const QString &message);
    // Seconds since 1970 by peer public key, 0 when there was none.
    void handshakes(const QString &interface, const QHash<QString, qint64> &times);
};
