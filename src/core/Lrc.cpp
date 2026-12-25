#include "Lrc.h"

#include <QRegularExpression>
#include <QStringList>
#include <algorithm>

namespace vespera::lrc {

namespace {
// Seconds a syllable takes at an unhurried pace, and the share of a tight line's
// slot spent singing (the rest is the breath before the next one).
constexpr qreal kSyllable = 0.34;
constexpr qreal kFill = 0.94;

qreal seconds(const QRegularExpressionMatch &m) {
    QString sec = m.captured(2);
    sec.replace(QLatin1Char(':'), QLatin1Char('.'));
    return m.captured(1).toInt() * 60.0 + sec.toDouble();
}

QStringList splitWords(const QString &text) {
    static const QRegularExpression space(QStringLiteral("\\s+"));
    return text.split(space, Qt::SkipEmptyParts);
}

bool isCredit(const QString &lyric) {
    static const QStringList keywords = {
        QStringLiteral("作词"),     QStringLiteral("作曲"),     QStringLiteral("编曲"),
        QStringLiteral("制作"),     QStringLiteral("词："),     QStringLiteral("曲："),
        QStringLiteral("Lyricist"), QStringLiteral("Composer"), QStringLiteral("Arranger"),
        QStringLiteral("Producer"), QStringLiteral("Mixing"),   QStringLiteral("Mastering"),
    };
    // A credit is "role: name". Requiring the colon keeps a sung line that merely
    // contains one of the words ("mixing up the medicine") on screen.
    if (!lyric.contains(QLatin1Char(':')) && !lyric.contains(QChar(0xFF1A))) return false;
    return std::any_of(keywords.begin(), keywords.end(), [&](const QString &k) {
        return lyric.contains(k, Qt::CaseInsensitive);
    });
}

qreal weight(const QString &word) {
    int letters = 0, vowelGroups = 0;
    bool inVowel = false, dense = false;
    static const QString vowels = QStringLiteral("aeiouy");
    // Decomposed, so é counts as the vowel it is.
    for (const QChar c : word.normalized(QString::NormalizationForm_D).toLower()) {
        if (!c.isLetterOrNumber()) continue;
        ++letters;
        if (c.unicode() >= 0x1100) dense = true;
        const bool v = vowels.contains(c);
        if (v && !inVowel) ++vowelGroups;
        inVowel = v;
    }
    if (letters == 0) return 0.3;
    if (dense) {  // Hangul, kana, Han: one glyph is one syllable
        int glyphs = 0;
        for (const QChar c : word) glyphs += c.isLetterOrNumber() ? 1 : 0;
        return glyphs;
    }
    if (vowelGroups > 1 && word.endsWith(QLatin1Char('e'), Qt::CaseInsensitive)) --vowelGroups;
    return vowelGroups > 0 ? vowelGroups : std::max(1.0, letters / 2.5);
}
}  // namespace

QVector<LyricLine> parse(const QString &text) {
    QVector<LyricLine> result;
    if (text.isEmpty()) return result;

    static const QRegularExpression lineStamp(
        QStringLiteral("\\G\\s*\\[(\\d{1,3}):(\\d{1,2}(?:[.:]\\d{1,3})?)\\]"));
    static const QRegularExpression wordStamp(
        QStringLiteral("<(\\d{1,3}):(\\d{1,2}(?:[.:]\\d{1,3})?)>"));
    static const QRegularExpression offsetTag(
        QStringLiteral("^\\s*\\[offset:\\s*([+-]?\\d+)\\s*\\]"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);

    // Per the format, a positive offset makes the lyrics appear sooner.
    const auto om = offsetTag.match(text);
    const qreal shift = om.hasMatch() ? om.captured(1).toInt() / 1000.0 : 0.0;

    static const QRegularExpression newline(QStringLiteral("\\r\\n|\\n|\\r"));
    for (const QString &raw : text.split(newline)) {
        QVector<qreal> stamps;
        qsizetype pos = 0;
        for (auto m = lineStamp.match(raw); m.hasMatch(); m = lineStamp.match(raw, pos)) {
            stamps.append(seconds(m));
            pos = m.capturedEnd();
        }
        if (stamps.isEmpty()) continue;

        // body: plain text, plus a time for every word that follows a <stamp>
        const QString body = raw.mid(pos);
        QVector<LyricWord> words;
        QString lyric;
        qsizetype at = 0;
        qreal wordTime = -1.0;
        auto take = [&](const QString &piece) {
            lyric += piece;
            if (wordTime >= 0)
                for (const QString &w : splitWords(piece))
                    words.append({std::max(0.0, wordTime - shift), w});
        };
        for (auto it = wordStamp.globalMatch(body); it.hasNext();) {
            const auto m = it.next();
            take(body.mid(at, m.capturedStart() - at));
            wordTime = seconds(m);
            at = m.capturedEnd();
        }
        take(body.mid(at));
        const QStringList plain = splitWords(lyric);
        lyric = plain.join(QLatin1Char(' '));
        // Trust the word times only when they account for the whole line.
        if (words.size() != plain.size() || stamps.size() > 1) words.clear();

        if (stamps.first() < 20.0 && isCredit(lyric)) continue;
        for (const qreal t : stamps) result.append({std::max(0.0, t - shift), lyric, words});
    }

    std::stable_sort(result.begin(), result.end(),
                     [](const LyricLine &a, const LyricLine &b) { return a.time < b.time; });
    return result;
}

QVector<qreal> wordEdges(const LyricLine &line, qreal nextTime) {
    const QStringList words = splitWords(line.text);
    if (words.isEmpty()) return {line.time};
    QVector<qreal> weights;
    qreal total = 0.0;
    for (const QString &w : words) {
        weights.append(weight(w));
        total += weights.last();
    }
    QVector<qreal> edges;
    edges.reserve(words.size() + 1);
    if (line.words.size() == words.size()) {
        for (const LyricWord &w : line.words) edges.append(w.time);
        qreal last = edges.last() + weights.last() * kSyllable * 1.5;
        if (nextTime > edges.last()) last = std::min(last, nextTime);
        edges.append(last);
        return edges;
    }
    qreal slot = total * kSyllable;
    if (nextTime > line.time) slot = std::min(slot, (nextTime - line.time) * kFill);
    qreal done = 0.0;
    edges.append(line.time);
    for (const qreal w : std::as_const(weights)) {
        done += w;
        edges.append(line.time + slot * done / total);
    }
    return edges;
}

qreal wordsSung(const QVector<qreal> &edges, qreal time) {
    const qsizetype n = edges.size() - 1;
    if (n <= 0 || time <= edges.first()) return 0.0;
    if (time >= edges.last()) return qreal(n);
    const auto it = std::upper_bound(edges.begin(), edges.end(), time);
    const qsizetype i = std::clamp<qsizetype>(it - edges.begin() - 1, 0, n - 1);
    const qreal span = edges.at(i + 1) - edges.at(i);
    return qreal(i) + (span > 0 ? std::min(1.0, (time - edges.at(i)) / span) : 1.0);
}

}  // namespace vespera::lrc
