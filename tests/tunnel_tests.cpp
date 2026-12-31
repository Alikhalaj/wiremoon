#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "demotunnels.h"
#include "nmtunnels.h"

namespace {

// Keys made up for these tests; no tunnel uses them.
const QString privateKey = "yAnz5TF+lXXJte14tji3zlMNq+hd2rYUIgJBgB3fBmk=";
const QString peerKey = "xTIBA5rboUvnH4htodjb6e697QjLERt1NAB4mZqp8Dg=";
const QString sharedKey = "FpCyhws9cxwWoV4xELtfJvjJN+zQVRPISllRWgeopVE=";

const QString full = "[Interface]\n"
                     "PrivateKey = " + privateKey + "\n"
                     "ListenPort = 51820\n"
                     "FwMark = 0xca6c\n"
                     "Address = 10.0.0.2/24, fd00::2/128\n"
                     "DNS = 10.0.0.1, fd00::1, corp.example\n"
                     "MTU = 1380\n"
                     "Table = off\n"
                     "\n[Peer]\n"
                     "PublicKey = " + peerKey + "\n"
                     "PresharedKey = " + sharedKey + "\n"
                     "AllowedIPs = 0.0.0.0/0, ::/0\n"
                     "Endpoint = [2001:db8::1]:51820\n"
                     "PersistentKeepalive = 25\n";
const QString minimal = "[Interface]\nPrivateKey = " + privateKey + "\n";

QString errorIn(const QString &text) {
    QString error;
    WgConfig::parse(text, &error);
    return error;
}

QUrl write(const QTemporaryDir &dir, const QString &name, const QString &text) {
    QFile file(dir.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0)
        return {};
    return QUrl::fromLocalFile(file.fileName());
}

// Remembers what the backend asked for, in order.
class RecordingTunnels : public DemoTunnels {
public:
    QStringList asked;
    void activate(const QString &id) override { asked << "up " + id; DemoTunnels::activate(id); }
    void deactivate(const QString &id) override { asked << "down " + id; DemoTunnels::deactivate(id); }
};

} // namespace

class TunnelTests : public QObject {
    Q_OBJECT

private slots:
    void configSurvivesARoundTrip() {
        QString error;
        const WgConfig config = WgConfig::parse(full, &error);
        QCOMPARE(error, QString());
        QCOMPARE(config.toText(), full);
    }

    void configTakesWhatWgQuickTakes() {
        QString error;
        const WgConfig config = WgConfig::parse("# mine\r\n[interface]\r\nprivatekey=" + privateKey
                                                + " # secret\r\nAddress = 10.0.0.2\r\nAddress = fd00::2\r\n"
                                                  "[PEER]\nPublicKey=" + peerKey
                                                + "\nPersistentKeepalive = off\nEndpoint = vpn.example.com:1\n",
                                                &error);
        QCOMPARE(error, QString());
        QCOMPARE(config.addresses, QStringList({"10.0.0.2/32", "fd00::2/128"}));
        QCOMPARE(config.peers.size(), 1);
        QCOMPARE(config.peers[0].keepalive, 0);
    }

    void configSaysWhatIsWrong_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("error");
        QTest::newRow("empty") << "" << "The [Interface] section needs a PrivateKey.";
        QTest::newRow("outside") << "MTU = 1" << "Line 1: this belongs in an [Interface] or [Peer] section";
        QTest::newRow("section") << "[Wat]" << "Line 1: [Wat] is not a section WireGuard knows";
        QTest::newRow("setting") << minimal + "Color = red" << "Line 3: Color is not an [Interface] setting";
        QTest::newRow("value") << minimal + "MTU" << "Line 3: MTU needs a value";
        QTest::newRow("key") << "[Interface]\nPrivateKey = abc" << "Line 2: PrivateKey is not a valid key";
        QTest::newRow("address") << minimal + "Address = 10.0.0.2/33" << "Line 3: 10.0.0.2/33 is not a valid Address";
        QTest::newRow("shorthand") << minimal + "Address = 10.1" << "Line 3: 10.1 is not a valid Address";
        QTest::newRow("port") << minimal + "ListenPort = 70000" << "Line 3: 70000 is not a valid ListenPort";
        QTest::newRow("endpoint") << minimal + "[Peer]\nEndpoint = example.com"
                                  << "Line 4: example.com is not a valid Endpoint";
        QTest::newRow("peer key") << minimal + "[Peer]\nAllowedIPs = ::/0" << "Every [Peer] needs a PublicKey.";
        const QString peer = "[Peer]\nPublicKey = " + peerKey + "\n";
        QTest::newRow("twice") << minimal + peer + peer << "Two peers have the same PublicKey.";
    }
    void configSaysWhatIsWrong() {
        QFETCH(QString, text);
        QFETCH(QString, error);
        QCOMPARE(errorIn(text), error);
    }

    void configNotesWhatItLeavesOut() {
        QString error;
        QStringList notes;
        const WgConfig config = WgConfig::parse(minimal + "Address = 10.0.0.2/32\nDNS = fd00::1\nPostUp = reboot\n",
                                                &error, &notes);
        QCOMPARE(error, QString());
        QCOMPARE(notes.size(), 2);
        QVERIFY(config.dns.isEmpty());
    }

    void keysMatchWireGuards() {
        // What `wg pubkey` answers for this private key.
        QCOMPARE(WgConfig::publicKeyFor(privateKey), QString("HIgo9xNzJMWLKASShiTqIybxZ0U3wGLiUeJ1PKf8ykw="));
        QCOMPARE(WgConfig::publicKeyFor("nonsense"), QString());
        const QString key = WgConfig::generatePrivateKey();
        QVERIFY(WgConfig::isKey(key));
        QVERIFY(key != WgConfig::generatePrivateKey());
    }

    void namesFitAnInterface() {
        QVERIFY(WgConfig::isName("wg-home_1"));
        QVERIFY(!WgConfig::isName("sixteen-letters-"));
        QVERIFY(!WgConfig::isName("a b"));
        QVERIFY(!WgConfig::isName(".."));
        QCOMPARE(WgConfig::nameFromFile("/x/My VPN (new) long name.conf"), QString("My-VPN-new-long"));
        QCOMPARE(WgConfig::nameFromFile("/x/wg0.conf"), QString("wg0"));
    }

    void settingsSurviveARoundTrip() {
        QString error;
        Tunnel tunnel;
        tunnel.id = "some-uuid";
        tunnel.name = tunnel.interface = "wg0";
        tunnel.config = WgConfig::parse(full, &error);
        const NmSettings settings = NmTunnels::toSettings(tunnel);
        QCOMPARE(settings["connection"]["autoconnect"].toBool(), false);
        const Tunnel back = NmTunnels::fromSettings(settings);
        QCOMPARE(back.id, tunnel.id);
        QCOMPARE(back.interface, tunnel.interface);
        QCOMPARE(back.config.toText(), full);
    }

    void settingsKeepWhatTheyDontKnow() {
        QString error;
        Tunnel tunnel;
        tunnel.config = WgConfig::parse(minimal + "Address = 10.0.0.2/32\nDNS = 10.0.0.1\n", &error);
        NmSettings base;
        base["connection"]["zone"] = "home";
        base["ipv4"]["route-metric"] = 50;
        base["ipv4"]["dns"] = "old";
        const NmSettings settings = NmTunnels::toSettings(tunnel, base);
        QCOMPARE(settings["connection"]["zone"].toString(), QString("home"));
        QCOMPARE(settings["ipv4"]["route-metric"].toInt(), 50);
        QVERIFY(!settings["ipv4"].contains("dns"));
        QCOMPARE(settings["ipv4"]["method"].toString(), QString("manual"));
        QCOMPARE(settings["ipv6"]["method"].toString(), QString("disabled"));
        // All names go to the tunnel's DNS, and that isn't shown as a domain.
        QCOMPARE(settings["ipv4"]["dns-search"].toStringList(), QStringList{"~"});
        QVERIFY(NmTunnels::fromSettings(settings).config.dnsSearch.isEmpty());
    }

    void activatingTakesTheOthersDownFirst() {
        RecordingTunnels tunnels;
        Backend backend(&tunnels, nullptr);
        QCOMPARE(backend.selectedId(), QString("amsterdam"));
        backend.toggle("office");
        QCOMPARE(tunnels.asked, QStringList({"down amsterdam", "up office"}));
        backend.toggle("office");
        QCOMPARE(tunnels.asked.last(), QString("down office"));
    }

    void trafficBecomesRates() {
        class Counters : public DemoTunnels {
        public:
            mutable quint64 bytes = 1000;
            bool traffic(const QString &, quint64 *received, quint64 *sent) const override {
                *received = bytes;
                *sent = bytes / 2;
                return true;
            }
        } tunnels;
        Backend backend(&tunnels, nullptr);
        // Any starting time will do, one before the clock's zero included.
        backend.sample(-5000);
        backend.sample(-4000);
        QCOMPARE(backend.traffic()["receivingHistory"].toList().size(), 1);
        backend.sample(100000);
        tunnels.bytes = 5000;
        backend.sample(102000);
        QCOMPARE(backend.traffic()["receiving"].toDouble(), 2000.0);
        QCOMPARE(backend.traffic()["sending"].toDouble(), 1000.0);
        // The interface was made anew, so its counters started over.
        tunnels.bytes = 10;
        backend.sample(103000);
        QCOMPARE(backend.traffic()["receiving"].toDouble(), 0.0);
        for (int i = 0; i < 100; ++i)
            backend.sample(104000 + i * 1000);
        QCOMPARE(backend.traffic()["receivingHistory"].toList().size(), Backend::historyLength);
    }

    void importsFilesAndReportsBadOnes() {
        QTemporaryDir dir;
        DemoTunnels tunnels;
        Backend backend(&tunnels, nullptr);
        QSignalSpy notices(&backend, &Backend::notice);
        backend.importFiles({write(dir, "office.conf", full), write(dir, "bad.conf", "[Interface]\nPrivateKey = x")});
        QCOMPARE(tunnels.tunnels().size(), 4);
        // "office" was taken, and what arrived is selected but not connected.
        QCOMPARE(backend.selected()["name"].toString(), QString("office-2"));
        QCOMPARE(backend.selected()["state"].toString(), QString("down"));
        QCOMPARE(backend.selected()["autoconnect"].toBool(), false);
        QCOMPARE(notices.size(), 1);
        QCOMPARE(notices[0][0].toString(), QString("bad.conf: Line 2: PrivateKey is not a valid key"));
        QCOMPARE(notices[0][1].toBool(), true);
    }

    void exportsForTheOwnerOnly() {
        QTemporaryDir dir;
        DemoTunnels tunnels;
        Backend backend(&tunnels, nullptr);
        const QUrl url = QUrl::fromLocalFile(dir.filePath("out.conf"));
        backend.exportTo("office", url);
        QFile file(url.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(file.readAll()), backend.configText("office"));
        QCOMPARE(file.permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
    }

    void savingChecksTheNameAndTheText() {
        DemoTunnels tunnels;
        Backend backend(&tunnels, nullptr);
        QVERIFY(!backend.save("", "a b", minimal).isEmpty());
        QCOMPARE(backend.save("", "office", minimal), QString("There is already a tunnel named office."));
        QVERIFY(!backend.save("office", "office", "nonsense").isEmpty());
        QCOMPARE(tunnels.tunnels().size(), 3);
        QCOMPARE(backend.save("office", "work", minimal), QString());
        QCOMPARE(tunnels.tunnels()[2].name, QString("work"));
        QCOMPARE(backend.save("", "fresh", backend.newConfig()), QString());
        QCOMPARE(backend.selected()["name"].toString(), QString("fresh"));
    }

    void removingSelectsTheNeighbor() {
        DemoTunnels tunnels;
        Backend backend(&tunnels, nullptr);
        backend.select("office");
        backend.remove("office");
        QCOMPARE(backend.selectedId(), QString("home-lab"));
        backend.remove("home-lab");
        backend.remove("amsterdam");
        QCOMPARE(backend.selectedId(), QString());
        QVERIFY(backend.selected().isEmpty());
    }

    void logKeepsTunnelLines() {
        class Logging : public DemoTunnels {
        public:
            QStringList logCommand() const override {
                return {"printf", "%s\\n",
                        "2026-01-01T10:00:00+00:00 NetworkManager[1]: <info>  [1.2] device (office): up",
                        "2026-01-01T10:00:01+00:00 NetworkManager[1]: <warn>  [1.2] device (wlan0): scanning",
                        "2026-01-01T10:00:02+00:00 NetworkManager[1]: <warn>  [1.2] wireguard: odd"};
            }
        } tunnels;
        Backend backend(&tunnels, nullptr);
        backend.setFollowing(true);
        QTRY_COMPARE(backend.log().size(), 2);
        QCOMPARE(backend.log()[0].toMap()["text"].toString(), QString("device (office): up"));
        QCOMPARE(backend.log()[1].toMap()["level"].toString(), QString("warn"));
        QCOMPARE(backend.log()[1].toMap()["time"].toString(), QString("10:00:02"));
    }
};

QTEST_MAIN(TunnelTests)
#include "tunnel_tests.moc"
