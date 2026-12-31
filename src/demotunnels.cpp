#include "demotunnels.h"

#include <QDateTime>

#include <cmath>

DemoTunnels::DemoTunnels(QObject *parent) : Tunnels(parent) {
    auto add = [this](const QString &name, const QString &address, const QString &host, const QStringList &allowed) {
        Tunnel tunnel;
        tunnel.id = tunnel.name = tunnel.interface = name;
        tunnel.config.privateKey = WgConfig::generatePrivateKey();
        tunnel.config.addresses = QStringList{address};
        tunnel.config.dns = QStringList{"10.20.0.1"};
        tunnel.config.mtu = 1420;
        WgPeer peer;
        peer.publicKey = WgConfig::publicKeyFor(WgConfig::generatePrivateKey());
        peer.presharedKey = WgConfig::generatePrivateKey();
        peer.endpoint = host + ":51820";
        peer.allowedIps = allowed;
        peer.keepalive = 25;
        tunnel.config.peers << peer;
        m_tunnels << tunnel;
    };
    add("amsterdam", "10.20.0.2/32", "ams.example.com", {"0.0.0.0/0"});
    add("home-lab", "10.8.0.5/24", "home.example.net", {"10.8.0.0/24", "192.168.1.0/24"});
    add("office", "172.16.4.12/24", "vpn.example.org", {"172.16.0.0/16"});
    m_tunnels[0].state = Tunnel::Up;
    m_tunnels[0].autoconnect = true;
}

void DemoTunnels::save(const Tunnel &tunnel) {
    for (Tunnel &old : m_tunnels) {
        if (old.id == tunnel.id) {
            const Tunnel::State state = old.state;
            old = tunnel;
            old.state = state;
            emit changed();
            return;
        }
    }
    m_tunnels << tunnel;
    emit changed();
}

void DemoTunnels::remove(const QString &id) {
    m_tunnels.removeIf([&](const Tunnel &tunnel) { return tunnel.id == id; });
    emit changed();
}

void DemoTunnels::setState(const QString &id, Tunnel::State state) {
    for (Tunnel &tunnel : m_tunnels)
        if (tunnel.id == id)
            tunnel.state = state;
    emit changed();
}

bool DemoTunnels::traffic(const QString &, quint64 *received, quint64 *sent) const {
    ++m_step;
    m_received += quint64(1.9e6 + 1.3e6 * std::sin(m_step / 6.0) + 5e5 * std::sin(m_step / 1.7));
    m_sent += quint64(4.5e5 + 2.6e5 * std::sin(m_step / 9.0 + 2) + 1.2e5 * std::sin(m_step / 2.3));
    *received = m_received;
    *sent = m_sent;
    return true;
}

void DemoTunnels::askHandshakes(const QString &interface) {
    QHash<QString, qint64> times;
    for (const Tunnel &tunnel : std::as_const(m_tunnels))
        if (tunnel.interface == interface)
            for (const WgPeer &peer : tunnel.config.peers)
                times[peer.publicKey] = QDateTime::currentSecsSinceEpoch() - 42;
    emit handshakes(interface, times);
}

QStringList DemoTunnels::logCommand() const {
    const QString line = "2026-01-01T09:41:0%1+00:00 NetworkManager[1]: <%2>  [1.1] device (amsterdam): %3";
    return {"printf", "%s\\n", line.arg("1", "info", "state change: disconnected -> prepare"),
            line.arg("2", "warn", "wireguard: ams.example.com took 2 tries to resolve"),
            line.arg("3", "info", "state change: secondaries -> activated"),
            line.arg("4", "info", "Activation: successful, device activated.")};
}
