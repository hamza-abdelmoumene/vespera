// Your night sky: every song you really listen to becomes a star.
//
// A small journal kept only on this machine (~/.local/share/vespera). A track
// counts once half of it, or 30 seconds, has played; skips leave no trace. Each
// artist is a constellation, placed by the order you discovered them, so the sky
// grows outward and what is already there never moves.
#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointF>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVector>

namespace vespera {

class MprisController;

struct Star {
    QString artist;
    QString title;
    int plays = 0;
    qint64 seconds = 0;  // time spent listening
    qint64 first = 0;    // unix seconds
    qint64 last = 0;
    QColor color;        // the album's accent when last heard
};

class JournalService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(int count READ count NOTIFY changed)
    // Each: { artist, title, plays, minutes, last, color, x, y, group }, with x / y in
    // units of one constellation's spacing around the centre of the sky.
    Q_PROPERTY(QVariantList stars READ stars NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(int currentStar READ currentStar NOTIFY currentChanged)  // -1: none

public:
    explicit JournalService(MprisController *player, const QString &path = QString(),
                            QObject *parent = nullptr);
    ~JournalService() override;

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    int count() const { return int(m_stars.size()); }
    QVariantList stars() const;
    QString summary() const;
    int currentStar() const;

    Q_INVOKABLE void clear();
    Q_INVOKABLE void loadDemo();

    // Whether what is playing is a song rather than a lecture or a voice note.
    static bool isSong(const QString &artist, const QString &title, double length);
    // How long a track has to play before it counts.
    static double threshold(double length);

    // Records `seconds` of listening; `counts` adds a play. (Public for tests.)
    void record(const QString &artist, const QString &title, const QColor &color, int seconds,
                bool counts, qint64 now);
    static QVector<QPointF> layout(const QVector<Star> &stars, QVector<int> *groups = nullptr);

signals:
    void changed();
    void enabledChanged();
    void currentChanged();

private:
    void onPlayerChanged();
    void tick();
    void flush();
    void load();
    void save();
    static QString keyOf(const QString &artist, const QString &title);

    MprisController *m_player;
    QString m_path;
    bool m_enabled = true;
    bool m_demo = false;
    QVector<Star> m_stars;  // in order of discovery
    QHash<QString, int> m_index;

    // the track being listened to
    QString m_artist, m_title;
    double m_length = 0.0;
    double m_heard = 0.0;    // seconds since it started
    double m_unsaved = 0.0;  // of those, not yet in the journal
    bool m_counted = false;
    double m_lastPosition = 0.0;

    QTimer m_tick;
    QElapsedTimer m_since;
    QTimer m_saveTimer;
};

}  // namespace vespera
