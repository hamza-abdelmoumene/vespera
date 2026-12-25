// LRC parsing and word timing — pure functions, no I/O, so they can be tested.
//
// Understands what lyric providers and hand-made files actually contain: several
// stamps on one line for repeats, the [offset:] tag, "enhanced" <mm:ss.xx> word
// tags, and the songwriting credits NetEase puts where the first lines go.
#pragma once

#include <QString>
#include <QVector>

namespace vespera {

struct LyricWord {
    qreal time = 0.0;
    QString text;
};

struct LyricLine {
    qreal time = 0.0;
    QString text;
    QVector<LyricWord> words;  // only when the source timed each word
};

namespace lrc {

QVector<LyricLine> parse(const QString &text);

// When each word of `line` starts, then when the last one ends: size words + 1.
// Real word times when the line has them; otherwise a syllable-paced estimate
// that never stretches over the instrumental gap before `nextTime` (< 0: none).
QVector<qreal> wordEdges(const LyricLine &line, qreal nextTime);

// How many words have been sung by `time`: 2.5 is halfway through the third.
qreal wordsSung(const QVector<qreal> &edges, qreal time);

}  // namespace lrc
}  // namespace vespera
