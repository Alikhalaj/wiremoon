#include <QClipboard>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "demotunnels.h"
#include "theme.h"
#include "translator.h"

namespace {

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

} // namespace

// Drives the real Main.qml over made-up tunnels. Any QML warning fails.
class WindowTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Translator> m_translator;
    std::unique_ptr<Theme> m_theme;
    std::unique_ptr<DemoTunnels> m_tunnels;
    std::unique_ptr<Backend> m_backend;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    QQuickWindow *m_window = nullptr;
    QStringList m_warnings;

    QQuickItem *find(const QString &name) { return item(m_window->contentItem(), name); }
    QString text(const QString &name) { return find(name)->property("text").toString(); }
    int mode() { return m_window->property("mode").toInt(); }
    QObject *popup(const QString &name) { return m_window->findChild<QObject *>(name); }
    void click(QQuickItem *target) {
        QTest::mouseClick(m_window, Qt::LeftButton, {},
                          target->mapToScene({target->width() / 2, target->height() / 2}).toPoint());
    }

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void init() {
        // A temp language and theme, so the test never depends on the desktop's.
        m_dir = std::make_unique<QTemporaryDir>();
        m_translator = std::make_unique<Translator>(m_dir->path() + "/language");
        QCoreApplication::installTranslator(m_translator.get());
        m_theme = std::make_unique<Theme>(m_dir->path());
        m_tunnels = std::make_unique<DemoTunnels>();
        m_backend = std::make_unique<Backend>(m_tunnels.get(), nullptr);
        m_engine = std::make_unique<QQmlApplicationEngine>();
        m_warnings.clear();
        connect(m_engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                m_warnings << error.toString();
        });
        m_engine->rootContext()->setContextProperty("translator", m_translator.get());
        m_engine->rootContext()->setContextProperty("theme", m_theme.get());
        m_engine->rootContext()->setContextProperty("backend", m_backend.get());
        m_engine->load(QUrl("qrc:/Main.qml"));
        QVERIFY2(!m_engine->rootObjects().isEmpty(), qPrintable(m_warnings.join('\n')));
        m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().first());
        QVERIFY(m_window);
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        m_window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(m_window));
    }

    void cleanup() {
        m_engine.reset();
        m_backend.reset();
        m_tunnels.reset();
        m_theme.reset();
        QCoreApplication::removeTranslator(m_translator.get());
        QVERIFY2(m_warnings.isEmpty(), qPrintable(m_warnings.join('\n')));
    }

    void keyboardSelectsAndToggles() {
        QCOMPARE(text("tunnelName"), QString("amsterdam"));
        QCOMPARE(text("tunnelState"), QString("Active"));
        QTest::keyClick(m_window, Qt::Key_Space);
        QCOMPARE(text("tunnelState"), QString("Inactive"));
        QTest::keyClick(m_window, Qt::Key_Down);
        QCOMPARE(text("tunnelName"), QString("home-lab"));
        QTest::keyClick(m_window, Qt::Key_Space);
        QCOMPARE(text("tunnelState"), QString("Active"));
        QTest::keyClick(m_window, Qt::Key_C);
        QCOMPARE(QGuiApplication::clipboard()->text(), m_backend->selected()["publicKey"].toString());
    }

    void mouseSelectsAndToggles() {
        QTRY_VERIFY(find("tunnel-office"));
        click(find("tunnel-office"));
        QCOMPARE(text("tunnelName"), QString("office"));
        click(find("toggleButton"));
        QCOMPARE(text("tunnelState"), QString("Active"));
        QCOMPARE(m_tunnels->tunnels()[0].state, Tunnel::Down);
    }

    void autoconnectSwitchSaves() {
        auto *control = find("autoconnect");
        QCOMPARE(control->property("checked").toBool(), true);
        QVERIFY(QMetaObject::invokeMethod(control, "toggle"));
        QVERIFY(QMetaObject::invokeMethod(control, "toggled"));
        QCOMPARE(m_tunnels->tunnels()[0].autoconnect, false);
        // It still follows the backend, for this tunnel and the next.
        m_backend->setAutoconnect("amsterdam", true);
        QCOMPARE(control->property("checked").toBool(), true);
        QTest::keyClick(m_window, Qt::Key_Down);
        QCOMPARE(control->property("checked").toBool(), false);
    }

    void detailsOpenAndClose() {
        auto *details = find("details");
        auto *handle = find("detailsHandle");
        const double full = details->height();
        QVERIFY(full > 100);
        auto drag = [&](int distance, double *during = nullptr) {
            const QPoint from = handle->mapToScene({handle->width() / 2, handle->height() / 2}).toPoint();
            QTest::mousePress(m_window, Qt::LeftButton, {}, from);
            for (int step = 1; step <= 4; ++step)
                QTest::mouseMove(m_window, from + QPoint(0, distance * step / 4));
            if (during) {
                // Layouts settle with the next frame; the button is still down.
                QTest::qWait(100);
                *during = details->height();
            }
            QTest::mouseRelease(m_window, Qt::LeftButton, {}, from + QPoint(0, distance));
        };
        // They follow the pointer, then finish closing on their own.
        double during = 0;
        drag(-100, &during);
        QCOMPARE(qRound(full - during), 100);
        QTRY_VERIFY(!details->isVisible());
        drag(100);
        QTRY_COMPARE(details->height(), full);
        // A nudge changes nothing.
        drag(-20);
        QTRY_COMPARE(details->height(), full);
        click(handle);
        QTRY_VERIFY(!details->isVisible());
        QTest::keyClick(m_window, Qt::Key_D);
        QTRY_COMPARE(details->height(), full);
    }

    void editorSavesANewTunnel() {
        QTest::keyClick(m_window, Qt::Key_N);
        QCOMPARE(mode(), 1);
        auto *editor = find("editor");
        QTRY_VERIFY(editor->hasActiveFocus());
        // Letters that are shortcuts elsewhere are only text here.
        for (const char key : {'q', 'n', 'l'})
            QTest::keyClick(m_window, key);
        QCOMPARE(mode(), 1);
        QVERIFY(editor->property("text").toString().endsWith("qnl"));
        QTest::keyClick(m_window, Qt::Key_S, Qt::ControlModifier);
        QVERIFY(text("editorError").startsWith("Line 3"));
        for (int i = 0; i < 3; ++i)
            QTest::keyClick(m_window, Qt::Key_Backspace);
        QTest::keyClick(m_window, Qt::Key_S, Qt::ControlModifier);
        QCOMPARE(mode(), 0);
        QCOMPARE(text("tunnelName"), QString("wg0"));
        QCOMPARE(m_tunnels->tunnels().size(), 4);
        QCOMPARE(editor->property("text").toString(), QString());
    }

    void editorAsksBeforeDiscarding() {
        QTest::keyClick(m_window, Qt::Key_E);
        QTest::keyClick(m_window, Qt::Key_Escape);
        QCOMPARE(mode(), 0);

        QTest::keyClick(m_window, Qt::Key_E);
        QTRY_VERIFY(find("editor")->hasActiveFocus());
        QTest::keyClick(m_window, 'x');
        auto *dialog = popup("discardDialog");
        QTest::keyClick(m_window, Qt::Key_Escape);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(m_window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(mode(), 1);
        QTest::keyClick(m_window, Qt::Key_Escape);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(mode(), 0);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(m_tunnels->tunnels().size(), 3);
    }

    void deletingAsksFirst() {
        auto *dialog = popup("deleteDialog");
        QTest::keyClick(m_window, Qt::Key_Delete);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(m_window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(m_tunnels->tunnels().size(), 3);
        QTest::keyClick(m_window, Qt::Key_Delete);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(m_tunnels->tunnels().size(), 2);
        QCOMPARE(text("tunnelName"), QString("home-lab"));
    }

    void logAndHelpOpenAndClose() {
        QTest::keyClick(m_window, Qt::Key_L);
        QCOMPARE(mode(), 2);
        QTRY_COMPARE(find("logList")->property("count").toInt(), 4);
        QTest::keyClick(m_window, Qt::Key_Escape);
        QCOMPARE(mode(), 0);

        auto *help = popup("help");
        QTest::keyClick(m_window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(m_window, '?');
        QTRY_VERIFY(!help->property("visible").toBool());
    }

    void worksWithoutTunnels() {
        for (const char *id : {"amsterdam", "home-lab", "office"})
            m_backend->remove(id);
        QCOMPARE(m_window->property("hasTunnel").toBool(), false);
        QTest::keyClick(m_window, Qt::Key_Space);
        QTest::keyClick(m_window, Qt::Key_N);
        QCOMPARE(mode(), 1);
    }
};

QTEST_MAIN(WindowTests)
#include "window_tests.moc"
