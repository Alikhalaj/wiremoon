// Checks NmTunnels against the real NetworkManager with a tunnel of its own.
// It routes only 10.255.254.0/30 to an unreachable peer and uses the service
// directly, so tunnels the user has up are left alone. It prints no keys.

#include <QSignalSpy>
#include <QtTest>

#include "nmtunnels.h"

class LiveCheck : public QObject {
    Q_OBJECT

    const QString m_id = "5f0e6d0a-6f0b-4c55-9d0e-77697265746d";
    NmTunnels m_tunnels;

    const Tunnel *mine() {
        static Tunnel found;
        for (const Tunnel &tunnel : m_tunnels.tunnels())
            if (tunnel.id == m_id) {
                found = tunnel;
                return &found;
            }
        return nullptr;
    }

private slots:
    void lifecycle() {
        QSignalSpy failures(&m_tunnels, &Tunnels::failed);
        QSignalSpy changes(&m_tunnels, &Tunnels::changed);
        m_tunnels.refresh();
        QVERIFY(changes.wait());
        QHash<QString, int> before;
        for (const Tunnel &tunnel : m_tunnels.tunnels())
            before[tunnel.id] = tunnel.state;
        QVERIFY(!mine());

        QString error;
        Tunnel tunnel;
        tunnel.id = m_id;
        tunnel.name = tunnel.interface = "wmcheck0";
        tunnel.config = WgConfig::parse("[Interface]\nPrivateKey = " + WgConfig::generatePrivateKey()
                                        + "\nAddress = 10.255.254.1/32, fd77:6972::1/128\nMTU = 1400\n[Peer]\nPublicKey = "
                                        + WgConfig::publicKeyFor(WgConfig::generatePrivateKey())
                                        + "\nPresharedKey = " + WgConfig::generatePrivateKey()
                                        + "\nAllowedIPs = 10.255.254.0/30\nEndpoint = 192.0.2.1:51820\n", &error);
        QCOMPARE(error, QString());
        m_tunnels.save(tunnel);
        QTRY_VERIFY(mine());
        QVERIFY(mine()->config.toText() == tunnel.config.toText());
        QCOMPARE(mine()->autoconnect, false);
        QCOMPARE(mine()->state, Tunnel::Down);

        tunnel.config.mtu = 1300;
        m_tunnels.save(tunnel);
        QTRY_COMPARE(mine()->config.mtu, 1300);
        QVERIFY(mine()->config.toText() == tunnel.config.toText());

        m_tunnels.activate(m_id);
        QTRY_COMPARE(mine()->state, Tunnel::Up);
        quint64 received = 1;
        quint64 sent = 1;
        QVERIFY(m_tunnels.traffic("wmcheck0", &received, &sent));
        m_tunnels.deactivate(m_id);
        QTRY_COMPARE(mine()->state, Tunnel::Down);

        m_tunnels.remove(m_id);
        QTRY_VERIFY(!mine());
        QVERIFY2(failures.isEmpty(), failures.isEmpty() ? "" : qPrintable(failures[0][0].toString()));
        for (const Tunnel &other : m_tunnels.tunnels())
            QCOMPARE(int(other.state), before.value(other.id));
    }

    // Runs even when a check above failed, so nothing is left behind.
    void cleanupTestCase() {
        if (mine()) {
            m_tunnels.remove(m_id);
            QTRY_VERIFY(!mine());
        }
    }
};

QTEST_GUILESS_MAIN(LiveCheck)
#include "live_check.moc"
