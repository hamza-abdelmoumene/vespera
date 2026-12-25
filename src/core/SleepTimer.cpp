#include "SleepTimer.h"

#include <algorithm>
#include <cmath>

#include "MprisController.h"

namespace vespera {

SleepTimer::SleepTimer(MprisController *player, QObject *parent)
    : QObject(parent), m_player(player) {
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &SleepTimer::tick);
}

qint64 SleepTimer::leftMs() const {
    return m_tick.isActive() ? std::max<qint64>(0, m_total - m_clock.elapsed()) : 0;
}

int SleepTimer::remaining() const { return int((leftMs() + 999) / 1000); }

double SleepTimer::fadeVolume(double full, qint64 left) {
    const double t = std::clamp(double(left) / double(kFadeMs), 0.0, 1.0);
    return full * std::sin(t * M_PI / 2.0);
}

void SleepTimer::start(int minutes) {
    if (m_tick.isActive()) finish(false);  // restore the volume if we were fading
    m_minutes = std::clamp(minutes, 1, 24 * 60);
    m_total = qint64(m_minutes) * 60000;
    m_clock.start();
    m_tick.setInterval(1000);
    m_tick.start();
    emit changed();
}

void SleepTimer::cancel() {
    if (m_tick.isActive()) finish(false);
}

void SleepTimer::cycle() {
    if (!m_tick.isActive()) start(15);
    else if (m_minutes < 30) start(30);
    else if (m_minutes < 60) start(60);
    else cancel();
}

void SleepTimer::tick() {
    const qint64 left = leftMs();
    if (left <= 0) {
        finish(true);
        emit finished();
        return;
    }
    if (left <= kFadeMs && m_player && m_player->playing()) {
        const double now = m_player->volume();
        if (m_volume < 0) {
            m_volume = now;
            m_tick.setInterval(200);
        } else if (m_lastSet >= 0 && now > m_lastSet + 0.08) {
            // Someone turned it back up: they are still awake.
            m_volume = -1.0;
            m_lastSet = -1.0;
            finish(false);
            return;
        }
        m_lastSet = fadeVolume(m_volume, left);
        m_player->setVolume(m_lastSet);
    }
    emit changed();
}

void SleepTimer::finish(bool pause) {
    m_tick.stop();
    const double restore = m_volume;
    m_volume = m_lastSet = -1.0;
    m_minutes = 0;
    if (pause && m_player && m_player->playing()) m_player->playPause();
    if (restore >= 0 && m_player) {
        if (pause)  // after the pause has reached the player, or it blares for a moment
            QTimer::singleShot(700, m_player, [p = m_player, restore] { p->setVolume(restore); });
        else
            m_player->setVolume(restore);
    }
    emit changed();
}

}  // namespace vespera
