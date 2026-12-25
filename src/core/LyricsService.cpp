#include "LyricsService.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>
#include <utility>

namespace vespera {

namespace {
constexpr int kDebounceMs = 60;
constexpr qreal kIndexFudge = 0.1;
const QByteArray kLrclibUa = "vespera (https://github.com/hamza-abdelmoumene/vespera)";
const QByteArray kNetEaseUa =
    "Mozilla/5.0 (X11; Linux x86_64; rv:120.0) Gecko/20100101 Firefox/120.0";

// QUrlQuery leaves "+" alone and servers read it as a space, so "Me + You" would
// be searched as "Me   You". Encode values fully ourselves.
void addParam(QUrlQuery &q, const char *key, const QString &value) {
    q.addQueryItem(QLatin1String(key), QString::fromLatin1(QUrl::toPercentEncoding(value)));
}

// Whatever encoding the file's author used; Latin-1 can decode anything.
QString decode(const QByteArray &bytes) {
    if (bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff"))
        return QStringDecoder(QStringDecoder::Utf16).decode(bytes);
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(bytes);
    return utf8.hasError() ? QString::fromLatin1(bytes) : text;
}

QString readFile(const QString &path) {
    QFile f(path);
    // no lyric sheet is anywhere near this big; don't slurp a mislabelled file
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024) return {};
    return decode(f.readAll());
}

bool containsCi(const QString &hay, const QString &needle) {
    return hay.contains(needle, Qt::CaseInsensitive);
}
}  // namespace

LyricsService::LyricsService(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this)), m_debounce(new QTimer(this)) {
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(kDebounceMs);
    connect(m_debounce, &QTimer::timeout, this, &LyricsService::doLoad);
    loadMap();
}

void LyricsService::setOffset(qreal value) {
    if (qFuzzyCompare(m_offset, value)) return;
    m_offset = value;
    emit offsetChanged();
    if (!m_settingFromPrefs) persistOffset();
}

int LyricsService::indexForTime(qreal time) const {
    if (m_lines.isEmpty()) return -1;
    const qreal target = time - m_offset + kIndexFudge;
    qsizetype lo = 0, hi = m_lines.size();
    while (lo < hi) {
        const qsizetype mid = lo + (hi - lo) / 2;
        if (m_lines.at(mid).time <= target)
            lo = mid + 1;
        else
            hi = mid;
    }
    return int(lo - 1);
}

qreal LyricsService::timeForIndex(int index) const {
    if (index < 0 || index >= m_lines.size()) return -1.0;
    return m_lines.at(index).time + m_offset;
}

qreal LyricsService::endForIndex(int index) const {
    if (index < 0 || index + 1 >= m_lines.size()) return -1.0;
    return m_lines.at(index + 1).time + m_offset;
}

QString LyricsService::lineAt(int index) const {
    return index >= 0 && index < m_lines.size() ? m_lines.at(index).text : QString();
}

qreal LyricsService::wordsSung(int index, qreal time) const {
    if (index < 0 || index >= m_lines.size()) return 0.0;
    const qreal next = index + 1 < m_lines.size() ? m_lines.at(index + 1).time : -1.0;
    return lrc::wordsSung(lrc::wordEdges(m_lines.at(index), next), time - m_offset);
}

void LyricsService::setTrack(const QString &artist, const QString &title, const QString &album,
                             qreal duration, const QString &fileUrl) {
    if (m_demo) return;
    const QString a = artist.trimmed();
    const QString t = title.trimmed();
    if (a == m_artist && t == m_title && album == m_album &&
        fileUrl == m_fileUrl && qFuzzyCompare(duration + 1.0, m_duration + 1.0))
        return;
    m_fileUrl = fileUrl;
    m_artist = a;
    m_title = t;
    m_album = album;
    m_duration = duration;
    emit trackChanged();
    scheduleLoad();
}

void LyricsService::clearTrack() {
    cancelInFlight();
    m_artist.clear();
    m_title.clear();
    m_album.clear();
    m_duration = 0.0;
    m_fileUrl.clear();
    m_debounce->stop();
    emit trackChanged();
    clearLines();
    setLoading(false);
}

void LyricsService::refresh() {
    if (m_demo) return;
    m_skipCache = true;
    scheduleLoad();
}

void LyricsService::loadDemo() {
    m_demo = true;
    m_debounce->stop();
    cancelInFlight();
    m_artist = QStringLiteral("Vesper Lake");
    m_title = QStringLiteral("Lantern Weather");
    emit trackChanged();
    static const char *demo[] = {
        "we let the evening tune itself",       "a streetlight kept the second hand",
        "the radio hummed a lower key",         "and every window turned to gold",
        "we traced the map of what we knew",    "the quiet took its favourite chair",
        "and every star was ours to keep",      "till morning rearranged the sky",
        "we named the colour of the dark",      "and called it home for one more night",
        "the city learned our melody",          "we hummed it back, a little slow",
        "and let the lantern weather stay",     "until the dawn came soft and blue",
    };
    const int n = int(sizeof(demo) / sizeof(demo[0]));
    QVector<LyricLine> lines;
    for (int i = 0; i < n; ++i)
        lines.append(LyricLine{double(i) * 8.0, QLatin1String(demo[i]), {}});
    m_offset = 0.0;
    setLines(std::move(lines));
    setLoading(false);
}

void LyricsService::scheduleLoad() { m_debounce->start(); }

void LyricsService::doLoad() {
    if (m_artist.isEmpty() && m_title.isEmpty()) {
        clearLines();
        setLoading(false);
        return;
    }
    cancelInFlight();
    const int reqId = ++m_requestId;

    // restore persisted per-track offset
    m_settingFromPrefs = true;
    setOffset(m_map.value(trackKey()).toObject().value(QStringLiteral("offset")).toDouble(0.0));
    m_settingFromPrefs = false;

    if (loadLocal()) {
        setLoading(false);
        return;
    }
    setLoading(true);
    clearLines();
    tryLrclibGet(reqId);
}

// An .lrc beside the audio file, then our own cache. The user's own file always
// wins, even on a resync: that is how they correct a bad match.
bool LyricsService::loadLocal() {
    const bool skipCache = std::exchange(m_skipCache, false);
    const QUrl url(m_fileUrl);
    if (url.isLocalFile()) {
        const QFileInfo audio(url.toLocalFile());
        const auto lines =
            lrc::parse(readFile(audio.path() + QLatin1Char('/') + audio.completeBaseName() +
                                QStringLiteral(".lrc")));
        if (!lines.isEmpty()) {
            setLines(lines);
            return true;
        }
    }
    if (skipCache) return false;
    const auto lines = lrc::parse(readFile(cachePath()));
    if (lines.isEmpty()) return false;
    setLines(lines);
    return true;
}

QString LyricsService::cachePath() const {
    if (trackKey().isEmpty()) return {};
    // Length is part of the key: the radio edit and the extended mix share a name
    // but not their timing.
    const QByteArray key =
        (trackKey() + QLatin1Char('\n') + QString::number(qRound(m_duration))).toUtf8();
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
           QStringLiteral("/lyrics/") +
           QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex()) +
           QStringLiteral(".lrc");
}

void LyricsService::found(const QString &lrcText, const QVector<LyricLine> &lines) {
    setLines(lines);
    setLoading(false);
    const QString path = cachePath();
    if (path.isEmpty()) return;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (out.open(QIODevice::WriteOnly) && out.write(lrcText.toUtf8()) >= 0) out.commit();
}

QNetworkReply *LyricsService::getJson(const QUrl &url, const QByteArray &userAgent,
                                      const QByteArray &referer) {
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("User-Agent", userAgent);
    if (!referer.isEmpty()) req.setRawHeader("Referer", referer);
    return m_nam->get(req);
}

void LyricsService::trackReply(int reqId, QNetworkReply *reply) {
    if (reply) m_pending[reqId].append(QPointer<QNetworkReply>(reply));
}

void LyricsService::cancelInFlight() {
    // abort() emits finished() synchronously, so the reply handlers run right
    // here. Retire the request id first so they bail instead of chaining the
    // next fallback for a track that is gone, and swap the table out so a
    // handler can never append to it while we iterate.
    ++m_requestId;
    const auto pending = std::exchange(m_pending, {});
    for (auto it = pending.begin(); it != pending.end(); ++it)
        for (auto &ptr : it.value())
            if (auto *r = ptr.data()) {
                r->abort();
                r->deleteLater();
            }
}

void LyricsService::tryLrclibGet(int reqId) {
    QUrl url(QStringLiteral("https://lrclib.net/api/get"));
    QUrlQuery q;
    addParam(q, "track_name", m_title);
    addParam(q, "artist_name", m_artist);
    if (!m_album.isEmpty()) addParam(q, "album_name", m_album);
    if (m_duration > 0)
        addParam(q, "duration", QString::number(qRound(m_duration)));
    url.setQuery(q);

    auto *reply = getJson(url, kLrclibUa);
    trackReply(reqId, reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, reqId] {
        reply->deleteLater();
        if (reqId != m_requestId) return;
        QString synced;
        if (reply->error() == QNetworkReply::NoError)
            synced = QJsonDocument::fromJson(reply->readAll())
                         .object()
                         .value(QStringLiteral("syncedLyrics"))
                         .toString();
        const auto lines = lrc::parse(synced);
        if (!lines.isEmpty()) {
            found(synced, lines);
        } else {
            tryLrclibSearch(reqId);
        }
    });
}

void LyricsService::tryLrclibSearch(int reqId) {
    QUrl url(QStringLiteral("https://lrclib.net/api/search"));
    QUrlQuery q;
    addParam(q, "track_name", m_title);
    addParam(q, "artist_name", m_artist);
    url.setQuery(q);

    auto *reply = getJson(url, kLrclibUa);
    trackReply(reqId, reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, reqId] {
        reply->deleteLater();
        if (reqId != m_requestId) return;
        if (reply->error() != QNetworkReply::NoError) {
            tryNetEase(reqId);
            return;
        }
        const QJsonArray arr = QJsonDocument::fromJson(reply->readAll()).array();
        // Prefer the closest duration match that actually has synced lyrics.
        QString best;
        qreal bestDelta = 1e9;
        for (const auto &v : arr) {
            const QJsonObject o = v.toObject();
            const QString synced = o.value(QStringLiteral("syncedLyrics")).toString();
            if (synced.isEmpty()) continue;
            const qreal dur = o.value(QStringLiteral("duration")).toDouble();
            const qreal delta = m_duration > 0 ? std::fabs(dur - m_duration) : 0.0;
            if (delta < bestDelta) {
                bestDelta = delta;
                best = synced;
            }
        }
        const auto lines = lrc::parse(best);
        if (!lines.isEmpty()) {
            found(best, lines);
        } else {
            tryNetEase(reqId);
        }
    });
}

void LyricsService::tryNetEase(int reqId) {
    QUrl url(QStringLiteral("https://music.163.com/api/search/get"));
    QUrlQuery q;
    addParam(q, "s", m_title + QLatin1Char(' ') + m_artist);
    addParam(q, "type", QStringLiteral("1"));
    addParam(q, "limit", QStringLiteral("5"));
    url.setQuery(q);

    auto *reply = getJson(url, kNetEaseUa, "https://music.163.com/");
    trackReply(reqId, reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, reqId] {
        reply->deleteLater();
        if (reqId != m_requestId) return;
        if (reply->error() != QNetworkReply::NoError) {
            setLoading(false);
            return;
        }
        const QJsonArray songs = QJsonDocument::fromJson(reply->readAll())
                                     .object()
                                     .value(QStringLiteral("result"))
                                     .toObject()
                                     .value(QStringLiteral("songs"))
                                     .toArray();
        qint64 bestId = -1;
        for (const auto &v : songs) {
            const QJsonObject s = v.toObject();
            const QJsonArray artists = s.value(QStringLiteral("artists")).toArray();
            if (artists.isEmpty()) continue;
            const QString sArtist = artists.first().toObject().value(QStringLiteral("name")).toString();
            if (containsCi(m_artist, sArtist) || containsCi(sArtist, m_artist)) {
                bestId = qint64(s.value(QStringLiteral("id")).toDouble());
                break;
            }
        }
        if (bestId < 0) {
            setLoading(false);
            return;
        }
        QUrl lurl(QStringLiteral("https://music.163.com/api/song/lyric"));
        QUrlQuery lq;
        addParam(lq, "id", QString::number(bestId));
        addParam(lq, "lv", QStringLiteral("1"));
        addParam(lq, "kv", QStringLiteral("1"));
        addParam(lq, "tv", QStringLiteral("-1"));
        lurl.setQuery(lq);
        auto *lr = getJson(lurl, kNetEaseUa, "https://music.163.com/");
        trackReply(reqId, lr);
        connect(lr, &QNetworkReply::finished, this, [this, lr, reqId] {
            lr->deleteLater();
            if (reqId != m_requestId) return;
            QString body;
            if (lr->error() == QNetworkReply::NoError)
                body = QJsonDocument::fromJson(lr->readAll())
                          .object()
                          .value(QStringLiteral("lrc"))
                          .toObject()
                          .value(QStringLiteral("lyric"))
                          .toString();
            const auto lines = lrc::parse(body);
            if (!lines.isEmpty())
                found(body, lines);
            else
                setLoading(false);
        });
    });
}

void LyricsService::setLoading(bool value) {
    if (m_loading == value) return;
    m_loading = value;
    emit loadingChanged();
}

void LyricsService::setLines(QVector<LyricLine> lines) {
    std::sort(lines.begin(), lines.end(),
              [](const LyricLine &a, const LyricLine &b) { return a.time < b.time; });
    m_lines = std::move(lines);
    QStringList list;
    list.reserve(m_lines.size());
    for (const auto &l : std::as_const(m_lines)) list.append(l.text);
    m_lyrics = std::move(list);
    emit lyricsChanged();
    const bool has = !m_lines.isEmpty();
    if (has != m_hasLyrics) {
        m_hasLyrics = has;
        emit hasLyricsChanged();
    }
}

void LyricsService::clearLines() {
    // Keep m_lyrics so the QML fade-out can run; just flip availability.
    if (m_hasLyrics) {
        m_hasLyrics = false;
        emit hasLyricsChanged();
    }
}

// ---- per-track offset persistence -----------------------------------------

QString LyricsService::trackKey() const {
    if (m_artist.isEmpty() && m_title.isEmpty()) return {};
    return m_artist + QStringLiteral(" - ") + m_title;
}

QString LyricsService::mapPath() const {
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.local/share/vespera");
    return base + QStringLiteral("/lyrics_map.json");
}

void LyricsService::loadMap() {
    m_map = {};
    QFile f(mapPath());
    if (f.open(QIODevice::ReadOnly)) {
        m_map = QJsonDocument::fromJson(f.readAll()).object();
    }
    m_mapLoaded = true;
}

void LyricsService::persistOffset() {
    if (!m_mapLoaded || trackKey().isEmpty()) return;
    QJsonObject entry = m_map.value(trackKey()).toObject();
    entry.insert(QStringLiteral("offset"), m_offset);
    m_map.insert(trackKey(), entry);

    const QString path = mapPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    const QByteArray bytes = QJsonDocument(m_map).toJson(QJsonDocument::Compact);
    if (out.write(bytes) == bytes.size()) out.commit();
}

}  // namespace vespera
