// Bridges D-Bus / IPC commands and QML window control.
//
// The running instance owns org.vespera.Vespera; a ControlAdaptor forwards
// Toggle/Show/Hide/PlayPause/Next/Previous here. Player commands are executed
// directly against the MPRIS controller; window commands are emitted as
// signals for QML (which owns the actual Window) to act on.
#pragma once

#include <QObject>
#include <QString>

namespace vespera {

class CardService;
class LyricsService;
class MprisController;
class SleepTimer;

class AppController : public QObject {
    Q_OBJECT
public:
    explicit AppController(MprisController *mpris, QObject *parent = nullptr);

    // The services some commands need on top of the player.
    void setServices(LyricsService *lyrics, SleepTimer *sleep, CardService *cards) {
        m_lyrics = lyrics;
        m_sleep = sleep;
        m_cards = cards;
    }

    Q_INVOKABLE QString version() const;

    // Invoked by the D-Bus adaptor (and usable from QML).
    void toggle();
    void show();
    void hide();
    void playPause();
    void next();
    void previous();
    void sleepIn(int minutes);  // 0 cancels
    QString saveCard();         // path of the picture, or "" with nothing to draw
    QString status() const;     // the current track and lyric, as JSON

signals:
    void toggleRequested();
    void showRequested();
    void hideRequested();

private:
    MprisController *m_mpris;
    LyricsService *m_lyrics = nullptr;
    SleepTimer *m_sleep = nullptr;
    CardService *m_cards = nullptr;
};

}  // namespace vespera
