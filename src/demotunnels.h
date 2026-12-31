#pragma once

#include "tunnels.h"

// Made-up tunnels in memory, for the tests, screenshots, and `wiremoon --demo`.
class DemoTunnels : public Tunnels {
    Q_OBJECT

public:
    explicit DemoTunnels(QObject *parent = nullptr);

    QList<Tunnel> tunnels() const override { return m_tunnels; }
    void refresh() override { emit changed(); }
    void save(const Tunnel &tunnel) override;
    void remove(const QString &id) override;
    void activate(const QString &id) override { setState(id, Tunnel::Up); }
    void deactivate(const QString &id) override { setState(id, Tunnel::Down); }
    bool traffic(const QString &interface, quint64 *received, quint64 *sent) const override;
    void askHandshakes(const QString &interface) override;
    QStringList logCommand() const override;

private:
    void setState(const QString &id, Tunnel::State state);

    QList<Tunnel> m_tunnels;
    mutable int m_step = 0;
    mutable quint64 m_received = 734003200;
    mutable quint64 m_sent = 58720256;
};
