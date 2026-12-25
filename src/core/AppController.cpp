#include "AppController.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

#include "CardService.h"
#include "LyricsService.h"
#include "MprisController.h"
#include "SleepTimer.h"

namespace vespera {

AppController::AppController(MprisController *mpris, QObject *parent)
    : QObject(parent), m_mpris(mpris) {}

QString AppController::version() const { return QStringLiteral(VESPERA_VERSION); }

void AppController::toggle() { emit toggleRequested(); }
void AppController::show() { emit showRequested(); }
void AppController::hide() { emit hideRequested(); }

void AppController::playPause() {
    if (m_mpris) m_mpris->playPause();
}
void AppController::next() {
    if (m_mpris) m_mpris->next();
}
void AppController::previous() {
    if (m_mpris) m_mpris->previous();
}

void AppController::sleepIn(int minutes) {
    if (!m_sleep) return;
    if (minutes > 0)
        m_sleep->start(minutes);
    else
        m_sleep->cancel();
}

QString AppController::saveCard() { return m_cards ? m_cards->save() : QString(); }

QString AppController::status() const {
    QJsonObject o;
    const bool has = m_mpris && m_mpris->hasPlayer() && !m_mpris->title().isEmpty();
    o[QStringLiteral("status")] =
        has ? m_mpris->playbackStatus().toLower() : QStringLiteral("stopped");
    o[QStringLiteral("player")] = has ? m_mpris->playerName() : QString();
    o[QStringLiteral("artist")] = has ? m_mpris->artist() : QString();
    o[QStringLiteral("title")] = has ? m_mpris->title() : QString();
    o[QStringLiteral("album")] = has ? m_mpris->album() : QString();
    auto tenths = [](double v) { return std::round(v * 10.0) / 10.0; };
    const double pos = has ? m_mpris->livePosition() : 0.0;
    o[QStringLiteral("position")] = tenths(pos);
    o[QStringLiteral("length")] = has ? tenths(m_mpris->length()) : 0.0;
    QString line, next;
    if (has && m_lyrics && m_lyrics->hasLyrics()) {
        const int i = m_lyrics->indexForTime(pos);
        line = m_lyrics->lineAt(i);
        next = m_lyrics->lineAt(i + 1);
    }
    o[QStringLiteral("lyric")] = line;
    o[QStringLiteral("next")] = next;
    o[QStringLiteral("accent")] = m_mpris ? m_mpris->accent().name() : QString();
    o[QStringLiteral("sleep")] = m_sleep ? m_sleep->remaining() : 0;
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

}  // namespace vespera
