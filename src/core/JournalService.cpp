#include "JournalService.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

#include "MprisController.h"

namespace vespera {

namespace {
constexpr int kMaxStars = 3000;
constexpr double kGolden = 2.399963229728653;  // the angle that never lines up
constexpr int kTickMs = 5000;
}  // namespace

JournalService::JournalService(MprisController *player, const QString &path, QObject *parent)
    : QObject(parent), m_player(player), m_path(path) {
    if (m_path.isEmpty())
        m_path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                 QStringLiteral("/journal.json");
    m_enabled = QSettings().value(QStringLiteral("journal/enabled"), true).toBool();
    load();

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(4000);
    connect(&m_saveTimer, &QTimer::timeout, this, &JournalService::save);
    m_tick.setInterval(kTickMs);
    connect(&m_tick, &QTimer::timeout, this, &JournalService::tick);
    if (m_player) {
        connect(m_player, &MprisController::activeChanged, this, &JournalService::onPlayerChanged);
        onPlayerChanged();
    }
}

JournalService::~JournalService() {
    if (m_demo) return;
    tick();
    flush();
    if (m_saveTimer.isActive()) save();
}

QString JournalService::keyOf(const QString &artist, const QString &title) {
    return artist.toCaseFolded() + QLatin1Char('\n') + title.toCaseFolded();
}

bool JournalService::isSong(const QString &artist, const QString &title, double length) {
    // Unknown length (0) is allowed: plenty of radio and local players omit it.
    return !artist.trimmed().isEmpty() && !title.trimmed().isEmpty() &&
           (length <= 0 || (length >= 40 && length <= 20 * 60));
}

double JournalService::threshold(double length) {
    return length > 0 ? std::min(30.0, length / 2.0) : 30.0;
}

void JournalService::setEnabled(bool on) {
    if (on == m_enabled) return;
    if (!on) {
        tick();
        flush();
        m_tick.stop();
    }
    m_enabled = on;
    QSettings().setValue(QStringLiteral("journal/enabled"), on);
    emit enabledChanged();
    onPlayerChanged();
}

void JournalService::onPlayerChanged() {
    if (m_demo) return;
    tick();  // credit the time up to this moment to the old state
    const QString artist = m_player->artist().trimmed(), title = m_player->title().trimmed();
    if (artist != m_artist || title != m_title) {
        flush();
        m_artist = artist;
        m_title = title;
        m_heard = m_unsaved = 0.0;
        m_counted = false;
        m_lastPosition = 0.0;
        emit currentChanged();
    }
    m_length = m_player->length();  // often arrives a moment after the title
    if (m_enabled && m_player->playing() && isSong(m_artist, m_title, m_length)) {
        if (!m_tick.isActive()) {
            m_since.start();
            m_tick.start();
        }
    } else {
        m_tick.stop();
        m_since.invalidate();
    }
}

void JournalService::tick() {
    if (!m_since.isValid()) return;
    // A laptop that slept through the night didn't listen to music all night.
    const double passed = std::min(double(m_since.restart()) / 1000.0, kTickMs * 2 / 1000.0);
    m_heard += passed;
    m_unsaved += passed;

    // On repeat the title never changes; the position jumping back to the start
    // after a full listen is the next play.
    const double position = m_player->livePosition();
    if (m_counted && m_length > 0 && m_lastPosition > m_length * 0.8 && position < m_length * 0.2) {
        flush();
        m_heard = 0.0;
        m_counted = false;
    }
    m_lastPosition = position;

    if (!m_counted && m_heard >= threshold(m_length)) {
        m_counted = true;
        record(m_artist, m_title, m_player->accent(), int(std::lround(m_unsaved)), true,
               QDateTime::currentSecsSinceEpoch());
        m_unsaved = 0.0;
        emit currentChanged();
    }
}

void JournalService::flush() {
    if (m_counted && m_unsaved >= 1.0)
        record(m_artist, m_title, QColor(), int(std::lround(m_unsaved)), false,
               QDateTime::currentSecsSinceEpoch());
    m_unsaved = 0.0;
}

void JournalService::record(const QString &artist, const QString &title, const QColor &color,
                            int seconds, bool counts, qint64 now) {
    const QString key = keyOf(artist, title);
    auto it = m_index.constFind(key);
    if (it == m_index.constEnd()) {
        if (!counts || m_stars.size() >= kMaxStars) return;
        it = m_index.insert(key, int(m_stars.size()));
        Star s;
        s.artist = artist;
        s.title = title;
        s.first = now;
        m_stars.append(s);
    }
    Star &s = m_stars[it.value()];
    s.seconds += std::max(0, seconds);
    if (counts) {
        ++s.plays;
        s.last = now;
    }
    if (color.isValid()) s.color = color;
    m_saveTimer.start();
    emit changed();
}

int JournalService::currentStar() const { return m_index.value(keyOf(m_artist, m_title), -1); }

// Artists sit on a sunflower spiral in order of discovery, their songs on a small
// one around them. Both depend only on what came before, so nothing ever moves.
QVector<QPointF> JournalService::layout(const QVector<Star> &stars, QVector<int> *groups) {
    QHash<QString, int> artists;
    QVector<int> sizes;
    QVector<QPointF> out;
    out.reserve(stars.size());
    if (groups) groups->clear();
    for (const Star &s : stars) {
        const QString key = s.artist.toCaseFolded();
        auto it = artists.constFind(key);
        if (it == artists.constEnd()) {
            it = artists.insert(key, int(sizes.size()));
            sizes.append(0);
        }
        const int g = it.value(), n = sizes[g]++;
        const double r = std::sqrt(double(g)), a = g * kGolden;
        const double lr = 0.17 * std::sqrt(double(n)), la = n * kGolden + g * 1.7;
        out.append({r * std::cos(a) + lr * std::cos(la), r * std::sin(a) + lr * std::sin(la)});
        if (groups) groups->append(g);
    }
    return out;
}

QVariantList JournalService::stars() const {
    QVector<int> groups;
    const auto points = layout(m_stars, &groups);
    QVariantList out;
    out.reserve(m_stars.size());
    for (qsizetype i = 0; i < m_stars.size(); ++i) {
        const Star &s = m_stars.at(i);
        out.append(QVariantMap{
            {QStringLiteral("artist"), s.artist},
            {QStringLiteral("title"), s.title},
            {QStringLiteral("plays"), s.plays},
            {QStringLiteral("minutes"), int(s.seconds / 60)},
            {QStringLiteral("last"),
             QLocale().toString(QDateTime::fromSecsSinceEpoch(s.last).date(), QLocale::ShortFormat)},
            {QStringLiteral("color"), s.color.isValid() ? s.color : QColor(0xea, 0xf2, 0xff)},
            {QStringLiteral("x"), points.at(i).x()},
            {QStringLiteral("y"), points.at(i).y()},
            {QStringLiteral("group"), groups.at(i)},
        });
    }
    return out;
}

QString JournalService::summary() const {
    if (m_stars.isEmpty()) return {};
    qint64 seconds = 0;
    QHash<QString, qint64> perArtist;
    for (const Star &s : m_stars) {
        seconds += s.seconds;
        perArtist[s.artist] += s.seconds;
    }
    const auto top = std::max_element(perArtist.cbegin(), perArtist.cend());
    const QString time = seconds < 3600 ? tr("%n minute(s)", nullptr, int(seconds / 60))
                                        : tr("%1 hours").arg(double(seconds) / 3600.0, 0, 'f', 1);
    return tr("%1 songs · %2 artists · %3 · brightest: %4")
        .arg(m_stars.size()).arg(perArtist.size()).arg(time, top.key());
}

void JournalService::clear() {
    m_stars.clear();
    m_index.clear();
    m_unsaved = 0.0;
    m_saveTimer.stop();
    if (!m_demo) save();
    emit changed();
    emit currentChanged();
}

void JournalService::load() {
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonArray arr =
        QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("stars")).toArray();
    for (const auto &v : arr) {
        const QJsonObject o = v.toObject();
        Star s;
        s.artist = o.value(QStringLiteral("artist")).toString();
        s.title = o.value(QStringLiteral("title")).toString();
        if (s.artist.isEmpty() || s.title.isEmpty() || m_index.contains(keyOf(s.artist, s.title)))
            continue;
        s.plays = std::max(1, o.value(QStringLiteral("plays")).toInt());
        s.seconds = o.value(QStringLiteral("seconds")).toInteger();
        s.first = o.value(QStringLiteral("first")).toInteger();
        s.last = o.value(QStringLiteral("last")).toInteger();
        s.color = QColor::fromString(o.value(QStringLiteral("color")).toString());
        m_index.insert(keyOf(s.artist, s.title), int(m_stars.size()));
        m_stars.append(s);
    }
}

void JournalService::save() {
    m_saveTimer.stop();
    QJsonArray arr;
    for (const Star &s : std::as_const(m_stars))
        arr.append(QJsonObject{{QStringLiteral("artist"), s.artist},
                               {QStringLiteral("title"), s.title},
                               {QStringLiteral("plays"), s.plays},
                               {QStringLiteral("seconds"), s.seconds},
                               {QStringLiteral("first"), s.first},
                               {QStringLiteral("last"), s.last},
                               {QStringLiteral("color"), s.color.isValid() ? s.color.name() : QString()}});
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile out(m_path);
    if (!out.open(QIODevice::WriteOnly)) return;
    // It is nobody's business but the listener's.
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const QByteArray bytes =
        QJsonDocument(QJsonObject{{QStringLiteral("stars"), arr}}).toJson(QJsonDocument::Compact);
    if (out.write(bytes) == bytes.size()) out.commit();
}

// An invented listening history for screenshots.
void JournalService::loadDemo() {
    m_demo = true;
    m_tick.stop();
    m_saveTimer.stop();
    m_stars.clear();
    m_index.clear();
    static const char *artists[] = {
        "Vesper Lake", "Kestrel Lume", "The Paper Moons", "Ondine Vale", "Harbour Static", "Juno Field",
        "Night Ferry", "Marlow & Pine", "Saffron Tide", "Low Orchard", "Elio Marsh", "Tin Lanterns",
        "Copper Hymn", "Wren Atlas", "Glass Meridian", "Sable Coast", "Honey Arcade", "Fern Signal"};
    static const char *words[] = {"Lantern Weather", "Amber in the Dark", "Second Hand", "Quiet Chair",
        "Low Tide Radio", "Gold Window", "Slow Ember", "Paper Streets", "Half Past Blue", "Soft Machine"};
    static const QRgb colors[] = {0x6fe9ff, 0xf6b26b, 0xb490ff, 0xf07d9c, 0x9fe8b0, 0xffe08a, 0x8fb4ff};
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    quint32 seed = 7;
    auto next = [&seed](int n) { seed = seed * 1103515245u + 12345u; return int((seed >> 16) % quint32(n)); };
    for (int g = 0; g < 18; ++g) {
        const int songs = 2 + next(8);
        for (int i = 0; i < songs; ++i) {
            const QString title = QLatin1String(words[(i + g) % 10]);
            const QString artist = QLatin1String(artists[g]);
            const int plays = 1 + (next(5) == 0 ? 8 + next(18) : next(6));
            for (int k = 0; k < plays; ++k)
                record(artist, title, QColor::fromRgb(colors[(g + next(2)) % 7]), 200, true, now - next(90) * 86400);
        }
    }
    m_saveTimer.stop();
    m_artist = QStringLiteral("Vesper Lake");
    m_title = QStringLiteral("Lantern Weather");
    emit changed();
    emit currentChanged();
}

}  // namespace vespera
