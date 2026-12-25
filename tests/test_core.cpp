// Core tests. Run through ctest, which starts a private D-Bus session: the MPRIS
// tests put a pretend player on it.
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVirtualObject>
#include <QFile>
#include <QJSEngine>
#include <QJSValueIterator>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "CardService.h"
#include "JournalService.h"
#include "Lrc.h"
#include "LyricsService.h"
#include "MprisController.h"
#include "SleepTimer.h"

using namespace vespera;

class FakePlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus MEMBER status)
    Q_PROPERTY(QVariantMap Metadata MEMBER metadata)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double Volume MEMBER volume)
    Q_PROPERTY(bool CanSeek MEMBER canSeek)

public:
    explicit FakePlayer(QObject *parent) : QDBusAbstractAdaptor(parent) {}

    qlonglong position() const {
        return status == QLatin1String("Playing") ? base + clock.nsecsElapsed() / 1000 : base;
    }
    void setTrack(const QString &title, double length, const QString &url = {}) {
        metadata = {{QStringLiteral("xesam:title"), title},
                    {QStringLiteral("xesam:artist"), QStringList{QStringLiteral("Tester")}},
                    {QStringLiteral("xesam:url"), url},
                    {QStringLiteral("mpris:length"), qlonglong(length * 1e6)},
                    {QStringLiteral("mpris:trackid"),
                     QVariant::fromValue(QDBusObjectPath(QStringLiteral("/track/1")))}};
    }

    QString status = QStringLiteral("Paused");
    QVariantMap metadata;
    qlonglong base = 0;
    double volume = 0.8;
    bool canSeek = true;
    int seeks = 0;
    QElapsedTimer clock;

public slots:
    void SetPosition(const QDBusObjectPath &, qlonglong us) { ++seeks; base = us; clock.restart(); }
    void Seek(qlonglong by) { ++seeks; base = position() + by; clock.restart(); }
    void PlayPause() {
        base = position();
        clock.restart();
        status = status == QLatin1String("Playing") ? QStringLiteral("Paused") : QStringLiteral("Playing");
    }
};

// A player on its own bus connection, as a real one would be.
struct Host {
    explicit Host(const QString &name)
        : service(QStringLiteral("org.mpris.MediaPlayer2.") + name), conn(name),
          bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, name)),
          player(new FakePlayer(&object)) {
        player->clock.start();
    }
    ~Host() { leave(); QDBusConnection::disconnectFromBus(conn); }
    bool join() {
        return bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), &object,
                                  QDBusConnection::ExportAdaptors) && bus.registerService(service);
    }
    void leave() { bus.unregisterService(service); }
    void announce(const QVariantMap &changed) {
        QDBusMessage m = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"),
                                                    QStringLiteral("org.freedesktop.DBus.Properties"),
                                                    QStringLiteral("PropertiesChanged"));
        m << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
        bus.send(m);
    }
    QString service, conn;
    QDBusConnection bus;
    QObject object;
    FakePlayer *player;
};

class CoreTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;

private slots:
    void initTestCase() {
        QVERIFY(m_home.isValid());
        for (const char *v : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"})
            qputenv(v, (m_home.path() + QLatin1Char('/') + QLatin1String(v)).toLocal8Bit());
        QCoreApplication::setApplicationName(QStringLiteral("vespera"));
        QCoreApplication::setOrganizationName(QStringLiteral("vespera"));
    }

    // ---- lyrics ----------------------------------------------------------------

    void parsesTheUsualDialects() {
        const auto lines = lrc::parse(QStringLiteral(
            "[ar:Someone]\n[00:10.00][00:50.00]chorus\r\n[00:20]whole second\n[00:07:50]colon\nplain"));
        QCOMPARE(lines.size(), 4);
        QCOMPARE(lines[0].time, 7.5);
        QCOMPARE(lines[1].text, QStringLiteral("chorus"));
        QCOMPARE(lines[2].time, 20.0);
        QCOMPARE(lines[3].time, 50.0);
    }

    void offsetTagMovesLinesEarlier() {
        QCOMPARE(lrc::parse(QStringLiteral("[offset:+500]\n[00:10.00]a"))[0].time, 9.5);
    }

    void wordTagsBecomeTiming() {
        const auto l = lrc::parse(QStringLiteral("[00:01.00]<00:01.00>hello <00:02.50>you"))[0];
        QCOMPARE(l.text, QStringLiteral("hello you"));
        QCOMPARE(l.words.size(), 2);
        const auto edges = lrc::wordEdges(l, 9.0);
        QCOMPARE(edges[1], 2.5);
        QCOMPARE(lrc::wordsSung(edges, 1.75), 0.5);
        QCOMPARE(lrc::wordsSung(edges, 99.0), 2.0);
        QCOMPARE(lrc::wordsSung(edges, 0.0), 0.0);
    }

    void creditsGoButLyricsMentioningThemStay() {
        const auto lines = lrc::parse(QStringLiteral(
            "[00:00.00]Composer: Someone\n[00:01.00]作词 : 某人\n[00:05.00]mixing up the medicine"));
        QCOMPARE(lines.size(), 1);
        QCOMPARE(lines[0].time, 5.0);
    }

    void sweepDoesNotStretchOverAGap() {
        LyricLine l;
        l.time = 10.0;
        l.text = QStringLiteral("two words");
        QVERIFY(lrc::wordEdges(l, 60.0).last() < 12.0);
        QVERIFY(lrc::wordEdges(l, 10.4).last() < 10.4);   // and always ends before the next line
    }

    void lyricsBesideTheFileNeedNoNetwork() {
        const QString audio = m_home.filePath(QStringLiteral("My Song #1.flac"));
        QFile f(m_home.filePath(QStringLiteral("My Song #1.lrc")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[00:01.00]d\xe9j\xe0 vu\n[00:03.00]again\n");   // Latin-1, as old files are
        f.close();
        LyricsService s;
        s.setTrack(QStringLiteral("A"), QStringLiteral("My Song"), {}, 60,
                   QUrl::fromLocalFile(audio).toString());
        QTRY_VERIFY_WITH_TIMEOUT(s.hasLyrics(), 1000);
        QCOMPARE(s.lineAt(0), QStringLiteral("déjà vu"));
        QCOMPARE(s.indexForTime(3.5), 1);
        QCOMPARE(s.endForIndex(0), 3.0);
        QCOMPARE(s.endForIndex(1), -1.0);
        QVERIFY(!s.loading());
    }

    // ---- the block font (JavaScript shared with the QML) ------------------------

    void blockFontKnowsWhatItCanSpell() {
        QFile f(QStringLiteral(VESPERA_QML_DIR "/blockfont.js"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QJSEngine js;
        QString src = QString::fromUtf8(f.readAll()).remove(QStringLiteral(".pragma library"));
        const QJSValue loaded = js.evaluate(src);
        QVERIFY2(!loaded.isError(), qPrintable(loaded.toString()));
        auto eval = [&js](const char *code) { return js.evaluate(QString::fromUtf8(code)); };
        QVERIFY(eval("covers('Déjà vu, don’t — go!')").toBool());
        QVERIFY(eval("covers('party 🎉 time ♪ …')").toBool());
        QCOMPARE(eval("fold('Déjà')").toString(), QStringLiteral("DEJA"));
        for (const char *other : {"covers('사랑해요')", "covers('حبيبي')", "covers('Привет')", "covers('♪')",
                                  "covers('love 사랑')"})
            QVERIFY2(!eval(other).toBool(), other);
        QVERIFY(!eval("GLYPHS['I'].join() === GLYPHS[']'].join()").toBool());
        // every word of the lyric keeps a slot, so karaoke can't drift
        QCOMPARE(eval("layout('go ♪ on now', 20).words.length").toInt(), 4);
        const QJSValue box = eval("(function(){var l=layout('GO ON',40);return l.words[1];})()");
        QVERIFY(box.property(QStringLiteral("from")).toInt() > 10);
        QVERIFY(eval("layout('A B', 40).lines.every(function(l){return l.length<=40;})").toBool());
    }

    // ---- MPRIS -------------------------------------------------------------------

    void pausedPlayerShowsItsRealPosition() {
        Host h(QStringLiteral("paused"));
        h.player->setTrack(QStringLiteral("Song"), 200);
        h.player->base = 90'000'000;
        QVERIFY(h.join());
        MprisController c;
        QTRY_COMPARE(c.title(), QStringLiteral("Song"));
        QTRY_COMPARE(c.position(), 90.0);
        QCOMPARE(c.artist(), QStringLiteral("Tester"));
    }

    void seekingWhilePausedMovesTheBarAtOnce() {
        Host h(QStringLiteral("seek"));
        h.player->setTrack(QStringLiteral("Song"), 200);
        QVERIFY(h.join());
        MprisController c;
        QTRY_VERIFY(c.canSeek());
        c.seekTo(42.0);
        QCOMPARE(c.position(), 42.0);
        QTRY_COMPARE(h.player->base, 42'000'000);
        c.seekTo(999.0);   // clamped to the song
        QCOMPARE(c.position(), 200.0);
    }

    void aFrozenPlayerDoesNotFreezeUs() {
        // A name on the bus whose owner never answers.
        auto stuck = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("stuck"));
        class Silent : public QDBusVirtualObject {
        public:
            QString introspect(const QString &) const override { return {}; }
            bool handleMessage(const QDBusMessage &m, const QDBusConnection &) override {
                m.setDelayedReply(true);
                return true;
            }
        } silent;
        QVERIFY(stuck.registerVirtualObject(QStringLiteral("/org/mpris/MediaPlayer2"), &silent));
        QVERIFY(stuck.registerService(QStringLiteral("org.mpris.MediaPlayer2.stuck")));
        QElapsedTimer t;
        t.start();
        MprisController c;
        QVERIFY2(t.elapsed() < 500, "construction waited for the frozen player");
        QDBusConnection::disconnectFromBus(QStringLiteral("stuck"));
    }

    void theProxyIsNotAPlayer() {
        Host proxy(QStringLiteral("playerctld"));
        proxy.player->setTrack(QStringLiteral("Echo"), 100);
        QVERIFY(proxy.join());
        MprisController c;
        QTest::qWait(150);
        QCOMPARE(c.playerCount(), 0);
        QVERIFY(!c.hasPlayer());
    }

    void closingThePlayerClearsTheCover() {
        Host h(QStringLiteral("closing"));
        h.player->setTrack(QStringLiteral("Song"), 100);
        QVERIFY(h.join());
        MprisController c;
        QTRY_VERIFY(c.hasPlayer());
        QSignalSpy art(&c, &MprisController::artImageReady);
        h.leave();
        QTRY_VERIFY(!c.hasPlayer());
        QCOMPARE(art.size(), 1);
        QVERIFY(art[0][0].value<QImage>().isNull());
    }

    void aLineLoopsUntilTheListenerLeaves() {
        Host h(QStringLiteral("loop"));
        h.player->setTrack(QStringLiteral("Song"), 100);
        h.player->status = QStringLiteral("Playing");
        QVERIFY(h.join());
        MprisController c;
        QTRY_VERIFY(c.playing() && c.canSeek());
        c.loopRange(10.0, 10.8);
        QVERIFY(c.looping());
        QTRY_VERIFY_WITH_TIMEOUT(h.player->seeks >= 3, 4000);   // in, and round again twice
        QVERIFY(c.livePosition() >= 9.5 && c.livePosition() <= 11.5);
        c.clearLoop();
        const int seeks = h.player->seeks;
        QTest::qWait(1200);
        QCOMPARE(h.player->seeks, seeks);
        c.loopRange(20.0, 25.0);
        h.player->setTrack(QStringLiteral("Next"), 100);
        h.announce({{QStringLiteral("Metadata"), h.player->metadata}});
        QTRY_VERIFY(!c.looping());   // a new song ends it
    }

    // ---- journal -----------------------------------------------------------------

    void journalKeepsOnlyRealListens() {
        QVERIFY(JournalService::isSong(QStringLiteral("A"), QStringLiteral("B"), 200));
        QVERIFY(!JournalService::isSong({}, QStringLiteral("Lecture"), 200));
        QVERIFY(!JournalService::isSong(QStringLiteral("A"), QStringLiteral("B"), 5400));
        QCOMPARE(JournalService::threshold(200), 30.0);
        QCOMPARE(JournalService::threshold(44), 22.0);

        const QString path = m_home.filePath(QStringLiteral("journal.json"));
        {
            JournalService j(nullptr, path);
            j.record(QStringLiteral("Artist"), QStringLiteral("One"), Qt::red, 60, true, 1000);
            j.record(QStringLiteral("ARTIST"), QStringLiteral("one"), Qt::blue, 60, true, 2000);
            j.record(QStringLiteral("Artist"), QStringLiteral("Skipped"), Qt::red, 5, false, 2000);
            QCOMPARE(j.count(), 1);   // same song, whatever the capitals; a skip is nothing
            j.record(QStringLiteral("Other"), QStringLiteral("Two"), Qt::red, 60, true, 3000);
        }
        JournalService back(nullptr, path);
        QCOMPARE(back.count(), 2);
        QCOMPARE(back.stars()[0].toMap()[QStringLiteral("plays")].toInt(), 2);
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        back.clear();
        QCOMPARE(JournalService(nullptr, path).count(), 0);
    }

    void starsNeverMoveWhenNewOnesAppear() {
        QVector<Star> stars;
        for (int i = 0; i < 40; ++i) {
            Star s;
            s.artist = QStringLiteral("artist %1").arg(i % 7);
            s.title = QString::number(i);
            stars.append(s);
        }
        const auto before = JournalService::layout(stars.first(25));
        const auto after = JournalService::layout(stars);
        QCOMPARE(after.first(25), before);
        for (int i = 0; i < after.size(); ++i)
            for (int k = i + 1; k < after.size(); ++k)
                QVERIFY(QLineF(after[i], after[k]).length() > 0.05);
    }

    // ---- sleep timer and cards -------------------------------------------------------

    void sleepFadeIsMonotonicAndComplete() {
        QCOMPARE(SleepTimer::fadeVolume(0.8, SleepTimer::kFadeMs), 0.8);
        QCOMPARE(SleepTimer::fadeVolume(0.8, 0), 0.0);
        double last = 0.9;
        for (qint64 left = SleepTimer::kFadeMs; left >= 0; left -= 500) {
            const double v = SleepTimer::fadeVolume(0.8, left);
            QVERIFY(v <= last);
            last = v;
        }
        SleepTimer t(nullptr);
        t.cycle();
        QVERIFY(t.active() && t.remaining() > 14 * 60);
        t.cycle();
        QVERIFY(t.remaining() > 29 * 60);
        t.cycle();
        t.cycle();
        QVERIFY(!t.active());
        QCOMPARE(t.remaining(), 0);
    }

    void cardsDrawForAnyLengthAndScript() {
        for (const QString &lyric : {QStringLiteral("short"), QStringLiteral("사랑해요 오늘 밤도"),
                                     QStringLiteral("يا ليل يا عين"), QString(),
                                     QStringLiteral("a very long line indeed ").repeated(14)}) {
            CardService::Content c;
            c.lyric = lyric;
            c.title = QStringLiteral("Title");
            c.artist = QStringLiteral("Artist");
            c.base = QColor(10, 14, 30);
            c.accent = Qt::cyan;
            c.text = Qt::white;
            const QImage img = CardService::render(c, 600);
            QCOMPARE(img.size(), QSize(600, 600));
            int bright = 0;
            for (int y = 0; y < 600; y += 3)
                for (int x = 0; x < 600; x += 3) bright += qGray(img.pixel(x, y)) > 200;
            QVERIFY(bright > 20);
            QCOMPARE(qGray(img.pixel(5, 300)) < 60, true);   // nothing ran off the edge
            QCOMPARE(qGray(img.pixel(595, 300)) < 60, true);
        }
    }
};

QTEST_MAIN(CoreTest)
#include "test_core.moc"
