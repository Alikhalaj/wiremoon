#pragma once

#include <functional>

#include <QDBusMessage>
#include <QMap>
#include <QThreadPool>
#include <QTimer>
#include <QVariantMap>

#include "tunnels.h"

// A connection as NetworkManager's D-Bus API carries it: a{sa{sv}}.
using NmSettings = QMap<QString, QVariantMap>;
Q_DECLARE_METATYPE(NmSettings)

// WireGuard profiles in NetworkManager. It lets the desktop's user manage
// them without root, and brings tunnels up without wg-quick.
class NmTunnels : public Tunnels {
    Q_OBJECT

public:
    explicit NmTunnels(QObject *parent = nullptr);
    ~NmTunnels() override;

    QList<Tunnel> tunnels() const override { return m_tunnels; }
    void refresh() override;
    void save(const Tunnel &tunnel) override;
    void remove(const QString &id) override;
    void activate(const QString &id) override;
    void deactivate(const QString &id) override;
    bool traffic(const QString &interface, quint64 *received, quint64 *sent) const override;
    void askHandshakes(const QString &interface) override;
    QStringList logCommand() const override;

    // The tunnel as settings, keeping whatever else base holds.
    static NmSettings toSettings(const Tunnel &tunnel, NmSettings base = {});
    static Tunnel fromSettings(const NmSettings &settings);

private slots:
    void somethingChanged();
    void activeStateChanged(uint state, uint reason, const QDBusMessage &message);

private:
    struct Snapshot {
        QList<Tunnel> tunnels;
        QHash<QString, QString> active; // Active connection path to tunnel id.
        QString error;
    };
    static Snapshot read();
    void run(std::function<QString()> job);
    void load();

    QList<Tunnel> m_tunnels;
    QHash<QString, QString> m_active;
    QString m_lastError;
    QTimer m_debounce;
    bool m_loading = false;
    bool m_loadAgain = false;
    // One thread, so actions happen in the order they were asked for.
    QThreadPool m_actions;
    QThreadPool m_reads;
};
