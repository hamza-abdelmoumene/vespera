// Vespera — entry point.
//
// Modes:
//   vespera                 launch (or raise a running instance)
//   vespera --compact       launch in the compact mini layout
//   vespera --version       print version and exit
//   vespera <command>       send a control command to the running instance:
//                             toggle | show | hide | play-pause | next | prev |
//                             sleep <minutes|off> | card | status
//
// Single-instance is enforced by owning the D-Bus name org.vespera.Vespera.
#include <QCoreApplication>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <cstdio>

#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <QQuickStyle>

#include "core/AppController.h"
#include "core/AppImageProvider.h"
#include "core/CardService.h"
#include "core/CavaService.h"
#include "core/ControlAdaptor.h"
#include "core/FrameWatch.h"
#include "core/CoverStore.h"
#include "core/EqService.h"
#include "core/JournalService.h"
#include "core/LyricsService.h"
#include "core/MprisController.h"
#include "core/SleepTimer.h"
#include "core/ThemeManager.h"

namespace {
constexpr auto kService = "org.vespera.Vespera";
constexpr auto kPath = "/org/vespera/Vespera";
constexpr auto kIface = "org.vespera.Control";

void printUsage() {
    std::puts(
        "vespera " VESPERA_VERSION " — standalone Linux music player companion\n"
        "\n"
        "Usage:\n"
        "  vespera                launch, or raise the running instance\n"
        "  vespera --compact      launch in the compact mini layout\n"
        "  vespera --version      print version and exit\n"
        "  vespera doctor         report detected players and optional features\n"
        "  vespera --help         show this help\n"
        "\n"
        "Control a running instance (bind these to WM keys):\n"
        "  vespera toggle         show/hide the window\n"
        "  vespera show           show and raise the window\n"
        "  vespera hide           hide the window\n"
        "  vespera play-pause     toggle playback\n"
        "  vespera next           next track\n"
        "  vespera prev           previous track\n"
        "  vespera sleep 30       fade out and pause in 30 minutes (off to cancel)\n"
        "  vespera card           save the current lyric as a picture\n"
        "\n"
        "For status bars and scripts:\n"
        "  vespera status         the current song and lyric\n"
        "        --json           everything, as JSON\n"
        "        --waybar         for a Waybar \"return-type\": \"json\" module\n"
        "        --follow         keep printing whenever it changes");
}

// Logging out or `pkill vespera` ends us with a signal. Turn it into a normal quit,
// so the journal is saved, the volume restored and cava stopped.
int g_signalPipe[2] = {-1, -1};
void quitOnSignal(QCoreApplication *app) {
    if (::pipe2(g_signalPipe, O_CLOEXEC | O_NONBLOCK) != 0) return;
    auto *notifier = new QSocketNotifier(g_signalPipe[0], QSocketNotifier::Read, app);
    QObject::connect(notifier, &QSocketNotifier::activated, app, [] { QCoreApplication::quit(); });
    struct sigaction action = {};
    action.sa_handler = [](int) {
        const char byte = 1;
        [[maybe_unused]] const auto n = ::write(g_signalPipe[1], &byte, 1);
    };
    action.sa_flags = SA_RESTART;
    for (int sig : {SIGTERM, SIGINT, SIGHUP}) ::sigaction(sig, &action, nullptr);
}

// Every service the interface talks to, wired together. The live app and the
// screenshot mode build exactly the same thing.
struct Services {
    vespera::MprisController mpris;
    vespera::AppController app{&mpris};
    vespera::LyricsService lyrics;
    vespera::CavaService cava;
    vespera::EqService eq;
    vespera::ThemeManager style{&mpris};
    vespera::CoverStore cover;
    vespera::FrameWatch frames;
    vespera::SleepTimer sleep{&mpris};
    vespera::JournalService journal{&mpris};
    vespera::CardService cards{&mpris, &lyrics, &style, &cover};
    vespera::AppImageProvider *images = new vespera::AppImageProvider(&cover);  // engine owns it

    Services() {
        app.setServices(&lyrics, &sleep, &cards);
        QObject::connect(&mpris, &vespera::MprisController::artImageReady, &cover,
                         &vespera::CoverStore::setSource);
        // backdrop grade follows the theme (saturation · brightness · luminance floor)
        auto applyGrade = [this] {
            cover.setGrade(style.coverSaturation(), style.coverBrightness(), style.lumFloor());
        };
        QObject::connect(&style, &vespera::ThemeManager::changed, &cover, applyGrade);
        applyGrade();
    }

    void expose(QQmlApplicationEngine &engine) {
        engine.addImageProvider(QStringLiteral("vespera"), images);
        QQmlContext *ctx = engine.rootContext();
        ctx->setContextProperty(QStringLiteral("Player"), &mpris);
        ctx->setContextProperty(QStringLiteral("App"), &app);
        ctx->setContextProperty(QStringLiteral("Lyrics"), &lyrics);
        ctx->setContextProperty(QStringLiteral("Cava"), &cava);
        ctx->setContextProperty(QStringLiteral("Eq"), &eq);
        ctx->setContextProperty(QStringLiteral("Style"), &style);
        ctx->setContextProperty(QStringLiteral("Cover"), &cover);
        ctx->setContextProperty(QStringLiteral("Frames"), &frames);
        ctx->setContextProperty(QStringLiteral("Sleep"), &sleep);
        ctx->setContextProperty(QStringLiteral("Journal"), &journal);
        ctx->setContextProperty(QStringLiteral("Cards"), &cards);
    }
};

// Map a control word to its D-Bus method name, or empty if not a command.
QString commandMethod(const QString &arg) {
    if (arg == QLatin1String("toggle")) return QStringLiteral("Toggle");
    if (arg == QLatin1String("show")) return QStringLiteral("Show");
    if (arg == QLatin1String("hide")) return QStringLiteral("Hide");
    if (arg == QLatin1String("play-pause") || arg == QLatin1String("playpause"))
        return QStringLiteral("PlayPause");
    if (arg == QLatin1String("next")) return QStringLiteral("Next");
    if (arg == QLatin1String("prev") || arg == QLatin1String("previous"))
        return QStringLiteral("Previous");
    return {};
}

// Developer/CI screenshot mode: render the UI offscreen at an exact size and
// save a PNG. Intended to be run with:
//   QT_QPA_PLATFORM=offscreen vespera --capture <w> <h> <out.png> [compact]
// (default RHI backend — QT_QUICK_BACKEND=software kills the effects layer.
// The per-panel glass blur does not render offscreen either way; captures use
// the C++ frost fallback, so the real glass must be verified live.)
int runCapture(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("vespera"));
    QGuiApplication::setOrganizationName(QStringLiteral("vespera"));

    const int w = argc > 2 ? QString::fromLocal8Bit(argv[2]).toInt() : 1000;
    const int h = argc > 3 ? QString::fromLocal8Bit(argv[3]).toInt() : 640;
    const QString out =
        argc > 4 ? QString::fromLocal8Bit(argv[4]) : QStringLiteral("vespera.png");
    bool compact = false, demo = false, picker = false, interact = false, sky = false, card = false;
    int demoVariant = 0;
    for (int i = 5; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == QLatin1String("compact")) compact = true;
        else if (a == QLatin1String("demo")) demo = true;
        else if (a == QLatin1String("demo2")) { demo = true; demoVariant = 1; }
        else if (a == QLatin1String("picker")) picker = true;
        else if (a == QLatin1String("interact")) interact = true;
        else if (a == QLatin1String("sky")) sky = true;
        else if (a == QLatin1String("card")) card = true;
        else if (a == QLatin1String("list")) qputenv("VESPERA_LYRICS_LIST", "1");
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    Services sv;
    QQmlApplicationEngine engine;
    sv.expose(engine);
    engine.rootContext()->setContextProperty(QStringLiteral("startCompact"), compact);
    // capture-only hooks: drive the transient EQ effect + lyrics hand-scroll
    // state so those interactions can be screenshotted deterministically.
    engine.rootContext()->setContextProperty(QStringLiteral("captureTide"), interact);
    engine.rootContext()->setContextProperty(QStringLiteral("captureScrolled"), interact);
    // offscreen capture can't render the effects layer — panels fall back to frost
    engine.rootContext()->setContextProperty(QStringLiteral("glassAvailable"), false);
    engine.loadFromModule("Vespera", "Main");
    if (engine.rootObjects().isEmpty()) {
        QQmlComponent probe(&engine);
        probe.loadFromModule("Vespera", "Main");
        for (const QQmlError &e : probe.errors())
            std::fprintf(stderr, "vespera QML: %s\n", e.toString().toLocal8Bit().constData());
        return 1;
    }

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!win) {
        std::fprintf(stderr, "vespera: root is not a window\n");
        return 1;
    }
    if (demo) {
        sv.mpris.loadDemo(demoVariant);
        sv.lyrics.loadDemo();
        sv.cava.loadDemo();
        sv.eq.loadDemo();
        sv.journal.loadDemo();
        // demo art never reaches the store via MPRIS; seed it with the synthetic
        // cover so the blurred backdrop renders in captures.
        sv.cover.setSource(sv.images->coverImage(demoVariant));
    }
    if (interact) {
        // fire the EQ preset-change moment so the capture lands mid-flight
        // (comet head + shockwave + echoes visible), not at rest. The delay is
        // tunable via VESPERA_FX_DELAY for screenshotting different points in
        // the animation (default: early, while the shockwave ring is visible).
        const int fxDelay = qEnvironmentVariableIntValue("VESPERA_FX_DELAY") > 0
                                 ? qEnvironmentVariableIntValue("VESPERA_FX_DELAY") : 120;
        QTimer::singleShot(fxDelay, &sv.eq, [&sv]() { sv.eq.applyPreset(QStringLiteral("Bass")); });
    }

    win->resize(w, h);
    win->setVisible(true);
    win->setProperty("helpOpen", QVariant(false));
    if (picker) win->setProperty("pickerOpen", QVariant(true));
    if (sky) win->setProperty("skyOpen", QVariant(true));

    // Demo data is static (no network); live captures wait for metadata + art +
    // lyrics to arrive. Then grab and quit.
    QTimer::singleShot(demo ? 900 : 3200, &app, [&sv, win, out, w, card]() {
        const QImage img = card ? vespera::CardService::render(sv.cards.current(), w) : win->grabWindow();
        if (!img.isNull() && img.save(out))
            std::fprintf(stderr, "vespera: wrote %s (%dx%d)\n", out.toLocal8Bit().constData(),
                         img.width(), img.height());
        else
            std::fprintf(stderr, "vespera: capture failed\n");
        QGuiApplication::quit();
    });
    return QGuiApplication::exec();
}

// `vespera doctor` — report the session-bus / MPRIS state and which optional
// programs are present and what each unlocks. Everything degrades gracefully.
int runDoctor(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    auto found = [](const QString &e) { return !QStandardPaths::findExecutable(e).isEmpty(); };

    std::printf("vespera %s — environment check\n\n", VESPERA_VERSION);

    auto bus = QDBusConnection::sessionBus();
    const bool busOk = bus.isConnected();
    std::printf("  %-16s %s\n", "session bus",
                busOk ? "[ ok ]" : "[ -- ]  MPRIS control unavailable");

    int players = 0;
    if (busOk && bus.interface()) {
        const QStringList names = bus.interface()->registeredServiceNames().value();
        for (const QString &n : names)
            if (n.startsWith(QLatin1String("org.mpris.MediaPlayer2."))) ++players;
    }
    std::printf("  %-16s %d detected\n\n", "MPRIS players", players);

    struct Dep {
        const char *bin;
        const char *unlocks;
    };
    static const Dep deps[] = {
        {"cava", "audio visualizer"},
        {"easyeffects", "10-band equalizer"},
    };
    std::puts("  optional features:");
    for (const Dep &d : deps)
        std::printf("    %-14s %s  %s\n", d.bin, found(QLatin1String(d.bin)) ? "[ ok ]" : "[ -- ]",
                    d.unlocks);

    std::puts("\n  synced lyrics use lrclib.net over HTTPS (no local dependency).");
    return 0;
}

int notRunning() {
    std::fprintf(stderr, "vespera is not running. Start it with `vespera`.\n");
    return 1;
}

int runClientCommand(int argc, char **argv, const QString &method, const QVariantList &args = {},
                     bool printsReply = false) {
    QCoreApplication app(argc, argv);
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        std::fprintf(stderr, "vespera: cannot connect to the session bus.\n");
        return 1;
    }
    if (!bus.interface()->isServiceRegistered(QString::fromLatin1(kService))) return notRunning();
    QDBusInterface iface(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                         QString::fromLatin1(kIface), bus);
    const QDBusMessage reply = iface.callWithArgumentList(QDBus::Block, method, args);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        std::fprintf(stderr, "vespera: %s\n(Was it updated while running? Restart it.)\n",
                     reply.errorMessage().toLocal8Bit().constData());
        return 1;
    }
    if (printsReply) {
        const QString text = reply.arguments().value(0).toString();
        if (text.isEmpty()) {
            std::fprintf(stderr, "vespera: nothing to save right now.\n");
            return 1;
        }
        std::puts(text.toLocal8Bit().constData());
    }
    return 0;
}

QByteArray formatStatus(const QByteArray &json, const QString &format) {
    if (format == QLatin1String("--json")) return json;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    auto str = [&o](const char *key) { return o.value(QLatin1String(key)).toString(); };
    const QString status = str("status").isEmpty() ? QStringLiteral("stopped") : str("status");
    QStringList names{str("artist"), str("title")};
    names.removeAll(QString());
    const QString song = names.join(QStringLiteral(" — "));
    if (format == QLatin1String("--waybar")) {
        // Waybar reads both fields as Pango markup.
        QStringList tip{song, str("lyric"), str("next")};
        tip.removeAll(QString());
        const QString text = str("lyric").isEmpty() ? song : str("lyric");
        return QJsonDocument(QJsonObject{
                                 {QStringLiteral("text"), text.toHtmlEscaped()},
                                 {QStringLiteral("tooltip"), tip.join(QLatin1Char('\n')).toHtmlEscaped()},
                                 {QStringLiteral("class"), status},
                                 {QStringLiteral("alt"), status}})
            .toJson(QJsonDocument::Compact);
    }
    if (song.isEmpty()) return QByteArrayLiteral("Nothing playing");
    return (str("lyric").isEmpty() ? song : song + QStringLiteral("  ♪ ") + str("lyric")).toUtf8();
}

int runStatus(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QString format;
    bool follow = false;
    for (int i = 2; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == QLatin1String("--follow")) follow = true;
        else if (a == QLatin1String("--json") || a == QLatin1String("--waybar")) format = a;
        else {
            std::fprintf(stderr, "vespera status: unknown option '%s'\n", argv[i]);
            return 2;
        }
    }
    auto bus = QDBusConnection::sessionBus();
    auto ask = [&bus]() -> QByteArray {
        QDBusMessage m = QDBusMessage::createMethodCall(QString::fromLatin1(kService),
                                                        QString::fromLatin1(kPath),
                                                        QString::fromLatin1(kIface),
                                                        QStringLiteral("Status"));
        m.setAutoStartService(false);
        const QDBusReply<QString> r = bus.call(m, QDBus::Block, 1000);
        return r.isValid() ? r.value().toUtf8() : QByteArray();
    };
    if (!follow) {
        const QByteArray now = ask();
        if (now.isEmpty()) return notRunning();
        std::puts(formatStatus(now, format).constData());
        return 0;
    }
    // A bar outlives the app it shows: keep going when Vespera isn't running, and
    // pick it up again when it comes back.
    QByteArray last;
    QJsonObject lastKey;
    for (bool first = true;; first = false) {
        const QByteArray now = ask();
        QJsonObject key = QJsonDocument::fromJson(now).object();
        for (const char *k : {"position", "sleep", "accent"}) key.remove(QLatin1String(k));
        if (first || key != lastKey) {
            lastKey = key;
            const QByteArray line = now.isEmpty() && format == QLatin1String("--json")
                                        ? QByteArrayLiteral("{\"status\":\"stopped\"}")
                                        : formatStatus(now, format);
            if (first || line != last || format == QLatin1String("--json"))
                if (std::puts(line.constData()) < 0 || std::fflush(stdout) != 0) return 0;
            last = line;
        }
        QThread::msleep(now.isEmpty() ? 2000 : 200);
    }
}
}  // namespace

int main(int argc, char **argv) {
    const QString arg1 = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();

    if (arg1 == QLatin1String("--version") || arg1 == QLatin1String("-v") ||
        arg1 == QLatin1String("version")) {
        std::puts(VESPERA_VERSION);
        return 0;
    }
    if (arg1 == QLatin1String("--help") || arg1 == QLatin1String("-h") ||
        arg1 == QLatin1String("help")) {
        printUsage();
        return 0;
    }

    if (arg1 == QLatin1String("doctor")) return runDoctor(argc, argv);
    if (arg1 == QLatin1String("--capture")) return runCapture(argc, argv);

    // Control words are sent to the running instance; they never spawn a GUI.
    if (arg1 == QLatin1String("status")) return runStatus(argc, argv);
    if (arg1 == QLatin1String("card"))
        return runClientCommand(argc, argv, QStringLiteral("SaveCard"), {}, true);
    if (arg1 == QLatin1String("sleep")) {
        const QString value = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
        bool ok = false;
        const int minutes = value == QLatin1String("off") ? 0 : value.toInt(&ok);
        if (!ok && value != QLatin1String("off")) {
            std::fprintf(stderr, "Usage: vespera sleep <minutes|off>\n");
            return 2;
        }
        return runClientCommand(argc, argv, QStringLiteral("Sleep"), {std::max(0, minutes)});
    }
    const QString method = commandMethod(arg1);
    if (!method.isEmpty()) return runClientCommand(argc, argv, method);

    const bool compact = (arg1 == QLatin1String("--compact"));
    if (!arg1.isEmpty() && !compact) {
        std::fprintf(stderr, "vespera: unknown argument '%s'\n\n", argv[1]);
        printUsage();
        return 2;
    }

    // ---- launch path ----
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("vespera"));
    QGuiApplication::setOrganizationName(QStringLiteral("vespera"));
    QGuiApplication::setApplicationVersion(QStringLiteral(VESPERA_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("vespera"));

    auto bus = QDBusConnection::sessionBus();
    const bool becameOwner = bus.isConnected() && bus.registerService(QString::fromLatin1(kService));
    if (bus.isConnected() && !becameOwner) {
        // Another instance already owns the name — raise it and exit.
        QDBusInterface iface(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                             QString::fromLatin1(kIface), bus);
        iface.call(QStringLiteral("Show"));
        return 0;
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    quitOnSignal(&app);
    Services sv;
    new vespera::ControlAdaptor(&sv.app);
    if (becameOwner)
        bus.registerObject(QString::fromLatin1(kPath), &sv.app, QDBusConnection::ExportAdaptors);

    QQmlApplicationEngine engine;
    sv.expose(engine);
    engine.rootContext()->setContextProperty(QStringLiteral("startCompact"), compact);
    engine.rootContext()->setContextProperty(QStringLiteral("captureTide"), false);
    engine.rootContext()->setContextProperty(QStringLiteral("captureScrolled"), false);
    // real per-panel backdrop-blur glass; VESPERA_NO_GLASS forces the frost
    // fallback (GlassPanel additionally checks for the software render backend)
    engine.rootContext()->setContextProperty(
        QStringLiteral("glassAvailable"),
        !qEnvironmentVariableIsSet("VESPERA_NO_GLASS"));

    engine.loadFromModule("Vespera", "Main");
    if (engine.rootObjects().isEmpty()) {
        QQmlComponent probe(&engine);
        probe.loadFromModule("Vespera", "Main");
        const auto errs = probe.errors();
        for (const QQmlError &e : errs)
            std::fprintf(stderr, "vespera QML: %s\n", e.toString().toLocal8Bit().constData());
        std::fprintf(stderr, "vespera: failed to load the QML interface.\n");
        return 1;
    }
    if (auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first()))
        sv.frames.attach(win);

    return QGuiApplication::exec();
}
