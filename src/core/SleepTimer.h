// Sleep timer: after the chosen time the music fades out, pauses, and the volume
// goes back to where it was, so the next morning isn't silent.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

namespace vespera {

class MprisController;

class SleepTimer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(int remaining READ remaining NOTIFY changed)  // seconds, 0 when off

public:
    explicit SleepTimer(MprisController *player, QObject *parent = nullptr);
    ~SleepTimer() override { cancel(); }  // never leave the player turned down

    bool active() const { return m_tick.isActive(); }
    int remaining() const;

    Q_INVOKABLE void start(int minutes);
    Q_INVOKABLE void cancel();
    // What the header button does: off → 15 → 30 → 60 minutes → off.
    Q_INVOKABLE void cycle();

    // The volume at `left` ms before the end, from `full`. Quiet comes on slowly
    // at first, which is what makes a fade go unnoticed.
    static double fadeVolume(double full, qint64 left);
    static constexpr qint64 kFadeMs = 30000;

signals:
    void changed();
    void finished();

private:
    void tick();
    void finish(bool pause);
    qint64 leftMs() const;

    MprisController *m_player;
    QTimer m_tick;
    QElapsedTimer m_clock;
    qint64 m_total = 0;
    int m_minutes = 0;
    double m_volume = -1.0;  // the listener's own level, once fading has begun
    double m_lastSet = -1.0;
};

}  // namespace vespera
