// Lyric cards: the line being sung as a picture, in the colours on screen, set
// over the album's own blurred cover. Drawn with QPainter so it comes out the
// same on any machine, whatever the window looks like at that moment.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>

namespace vespera {

class CoverStore;
class LyricsService;
class MprisController;
class ThemeManager;

class CardService : public QObject {
    Q_OBJECT
public:
    CardService(MprisController *player, LyricsService *lyrics, ThemeManager *style,
                CoverStore *cover, QObject *parent = nullptr);

    // Saves a card of the current line (or of the song, when nothing is being
    // sung), puts it on the clipboard, and returns the file. "" on failure.
    Q_INVOKABLE QString save();

    struct Content {
        QString lyric, title, artist;
        QColor base, accent, text;
        QString displayFamily, monoFamily;
        QImage blurred, cover;  // both optional
    };
    static QImage render(const Content &c, int size = 1200);
    Content current() const;  // what a card saved now would say

signals:
    void saved(const QString &path);
    void failed(const QString &reason);

private:
    MprisController *m_player;
    LyricsService *m_lyrics;
    ThemeManager *m_style;
    CoverStore *m_cover;
};

}  // namespace vespera
