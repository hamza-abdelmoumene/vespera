#include "CardService.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextLayout>

#include "CoverStore.h"
#include "LyricsService.h"
#include "MprisController.h"
#include "ThemeManager.h"

namespace vespera {

namespace {
// The biggest size at which `text` fits the box, and the rect it then takes.
QFont fitText(const QString &text, QFont font, const QRectF &box, int from, int to) {
    for (int px = from; px > to; px -= 4) {
        font.setPixelSize(px);
        const QRectF r = QFontMetricsF(font).boundingRect(box, Qt::AlignLeft | Qt::TextWordWrap, text);
        if (r.height() <= box.height() && r.width() <= box.width()) return font;
    }
    font.setPixelSize(to);
    return font;
}

QFont family(const QString &name, int weight) {
    QFont f;
    if (!name.isEmpty()) f.setFamily(name);
    f.setWeight(QFont::Weight(weight));
    return f;
}
}  // namespace

CardService::CardService(MprisController *player, LyricsService *lyrics, ThemeManager *style,
                         CoverStore *cover, QObject *parent)
    : QObject(parent), m_player(player), m_lyrics(lyrics), m_style(style), m_cover(cover) {}

QImage CardService::render(const Content &c, int size) {
    QImage out(size, size, QImage::Format_RGB32);
    out.fill(c.base);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform |
                     QPainter::TextAntialiasing);
    const QRectF full(0, 0, size, size);

    if (!c.blurred.isNull()) {
        p.setOpacity(0.75);
        p.drawImage(full, c.blurred);
        p.setOpacity(1.0);
    }
    // Darken toward the foot, where the small print goes.
    QLinearGradient shade(0, 0, 0, size);
    auto veil = [&](qreal alpha) { QColor v = c.base; v.setAlphaF(float(alpha)); return v; };
    shade.setColorAt(0.0, veil(0.45));
    shade.setColorAt(0.55, veil(0.62));
    shade.setColorAt(1.0, veil(0.94));
    p.fillRect(full, shade);

    const qreal m = size * 0.085;
    const qreal foot = size * 0.13;
    const bool hasLyric = !c.lyric.trimmed().isEmpty();

    // the line itself
    const QString big = hasLyric ? c.lyric : c.title;
    const QRectF box(m, m, size - 2 * m, size - 2 * m - foot - size * 0.06);
    const QFont font = fitText(big, family(c.displayFamily, QFont::Bold), box,
                               int(size * 0.125), int(size * 0.03));
    p.setFont(font);
    p.setPen(c.text);
    const Qt::Alignment side = big.isRightToLeft() ? Qt::AlignRight | Qt::AlignAbsolute : Qt::AlignLeft;
    p.drawText(box, int(side | Qt::AlignVCenter) | Qt::TextWordWrap, big);

    // credit: cover, title, artist
    qreal x = m;
    const qreal y = size - m - foot;
    if (!c.cover.isNull()) {
        const QRectF art(x, y, foot, foot);
        QPainterPath clip;
        clip.addRoundedRect(art, foot * 0.12, foot * 0.12);
        p.save();
        p.setClipPath(clip);
        p.drawImage(art, c.cover);
        p.restore();
        x += foot + size * 0.028;
    } else {
        p.fillRect(QRectF(x, y, size * 0.007, foot), c.accent);
        x += size * 0.03;
    }
    const qreal w = size - m - x;
    auto line = [&](const QString &text, QFont f, int px, const QColor &color, qreal top) {
        f.setPixelSize(px);
        p.setFont(f);
        p.setPen(color);
        p.drawText(QRectF(x, top, w, px * 1.5), Qt::AlignLeft | Qt::AlignVCenter | Qt::AlignAbsolute,
                   QFontMetricsF(f).elidedText(text, Qt::ElideRight, w));
    };
    const int t = int(size * 0.036), a = int(size * 0.026);
    if (hasLyric) line(c.title, family(c.displayFamily, QFont::DemiBold), t, c.text, y + foot * 0.12);
    line(c.artist, family(c.monoFamily, QFont::Normal), a, c.accent,
         hasLyric ? y + foot * 0.12 + t * 1.6 : y + (foot - a * 1.5) / 2);
    p.end();
    return out;
}

CardService::Content CardService::current() const {
    Content c;
    if (m_lyrics->hasLyrics())
        c.lyric = m_lyrics->lineAt(m_lyrics->indexForTime(m_player->livePosition()));
    c.title = m_player->title();
    c.artist = m_player->artist();
    c.base = m_style->base();
    c.accent = m_style->accent();
    c.text = m_style->text();
    c.displayFamily = m_style->displayFamily();
    c.monoFamily = m_style->monoFamily();
    c.blurred = m_cover->blurred(90);
    c.cover = m_cover->original();
    return c;
}

QString CardService::save() {
    if (!m_player->hasPlayer() || m_player->title().isEmpty()) {
        emit failed(tr("Nothing is playing"));
        return {};
    }
    const Content c = current();

    QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (dir.isEmpty()) dir = QDir::homePath();
    dir += QStringLiteral("/Vespera");
    QString slug = c.title.toLower();
    static const QRegularExpression notName(QStringLiteral("[^\\p{L}\\p{N}]+"));
    slug = slug.replace(notName, QStringLiteral("-")).left(48);
    const QString path = QStringLiteral("%1/%2-%3.png")
                             .arg(dir, slug.isEmpty() ? QStringLiteral("card") : slug,
                                  QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    const QImage img = render(c);
    if (!QDir().mkpath(dir) || !img.save(path)) {
        emit failed(tr("Could not write to %1").arg(dir));
        return {};
    }
    if (auto *clip = QGuiApplication::clipboard()) clip->setImage(img);
    emit saved(path);
    return path;
}

}  // namespace vespera
