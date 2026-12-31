#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQuickTextDocument>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "confighighlighter.h"
#include "filepicker.h"
#include "tunnels.h"

class Backend : public QObject {
    Q_OBJECT
    // Each: id, name, state ("down", "starting", "up", "stopping").
    Q_PROPERTY(QVariantList tunnels READ tunnels NOTIFY tunnelsChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY tunnelsChanged)
    Q_PROPERTY(QString selectedId READ selectedId WRITE select NOTIFY selectedChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY selectedChanged)
    // Everything the detail pane shows; empty when there is no tunnel.
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(QVariantMap handshakes READ handshakes NOTIFY handshakesChanged)
    Q_PROPERTY(QVariantMap traffic READ traffic NOTIFY trafficChanged)
    Q_PROPERTY(QVariantList log READ log NOTIFY logChanged)
    Q_PROPERTY(bool following READ following WRITE setFollowing NOTIFY followingChanged)

public:
    // How many seconds of traffic the graph shows.
    static constexpr int historyLength = 60;

    Backend(Tunnels *tunnels, FilePicker *picker, QObject *parent = nullptr);
    ~Backend() override;

    QVariantList tunnels() const { return m_list; }
    bool loaded() const { return m_loaded; }
    QString selectedId() const { return m_selectedId; }
    int selectedIndex() const;
    QVariantMap selected() const { return m_selected; }
    QVariantMap handshakes() const { return m_handshakes; }
    QVariantMap traffic() const { return m_traffic; }
    QVariantList log() const { return m_log; }
    bool following() const { return m_logProcess.state() != QProcess::NotRunning; }

    void select(const QString &id);
    void setFollowing(bool follow);
    // Reads the selected tunnel's counters, as of this many milliseconds.
    void sample(qint64 now);

    Q_INVOKABLE void toggle(const QString &id);
    Q_INVOKABLE void setAutoconnect(const QString &id, bool on);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void askHandshakes();
    Q_INVOKABLE void copy(const QString &text);

    Q_INVOKABLE void chooseImport();
    Q_INVOKABLE void chooseExport();
    Q_INVOKABLE void importFiles(const QList<QUrl> &urls);
    void exportTo(const QString &id, const QUrl &url);

    // The editor. save() answers with what is wrong, or nothing when it saved;
    // an empty id makes a new tunnel.
    Q_INVOKABLE QString newConfig() const;
    Q_INVOKABLE QString configText(const QString &id) const;
    Q_INVOKABLE QString freeName(const QString &wanted) const;
    Q_INVOKABLE QString publicKeyIn(const QString &text) const;
    Q_INVOKABLE QString save(const QString &id, const QString &name, const QString &text);
    Q_INVOKABLE void highlight(QQuickTextDocument *document, const QColor &section, const QColor &key,
                               const QColor &comment);

signals:
    void tunnelsChanged();
    void selectedChanged();
    void handshakesChanged();
    void trafficChanged();
    void logChanged();
    void followingChanged();
    void notice(const QString &message, bool error);

private:
    const Tunnel *find(const QString &id) const;
    void update();
    void resetTraffic();
    void readLog();

    Tunnels *m_tunnels;
    FilePicker *m_picker;
    QList<Tunnel> m_known;
    QVariantList m_list;
    bool m_loaded = false;
    QString m_selectedId;
    // A tunnel just added, to select once it shows up.
    QString m_arriving;
    QString m_exporting;
    QVariantMap m_selected;
    QVariantMap m_handshakes;

    QTimer m_sampler;
    QElapsedTimer m_clock;
    QVariantMap m_traffic;
    QString m_sampled;
    bool m_sampling = false;
    qint64 m_lastSample = 0;
    quint64 m_received = 0;
    quint64 m_sent = 0;
    QVariantList m_receiving;
    QVariantList m_sending;

    QProcess m_logProcess;
    QTimer m_logDebounce;
    QVariantList m_log;
    QPointer<ConfigHighlighter> m_highlighter;
};
