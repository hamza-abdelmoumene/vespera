#include "MprisPlayer.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QStringList>

namespace vespera {

namespace {
constexpr auto kPath = "/org/mpris/MediaPlayer2";
constexpr auto kAppIface = "org.mpris.MediaPlayer2";
constexpr auto kPlayerIface = "org.mpris.MediaPlayer2.Player";
constexpr auto kPropsIface = "org.freedesktop.DBus.Properties";
constexpr int kTimeoutMs = 2000;

// Unwrap a QDBusVariant / QDBusArgument-wrapped scalar into a plain QVariant.
QVariant unwrap(const QVariant &v) {
    if (v.canConvert<QDBusVariant>()) return v.value<QDBusVariant>().variant();
    return v;
}

QVariantMap demarshalMap(const QVariant &value) {
    QVariant v = unwrap(value);
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        QVariantMap m;
        arg >> m;
        return m;
    }
    return v.toMap();
}

QStringList demarshalStringList(const QVariant &value) {
    QVariant v = unwrap(value);
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        QStringList out;
        arg.beginArray();
        while (!arg.atEnd()) {
            QString s;
            arg >> s;
            out << s;
        }
        arg.endArray();
        return out;
    }
    if (v.metaType().id() == QMetaType::QString) return {v.toString()};
    return v.toStringList();
}

QString demarshalObjectPath(const QVariant &value) {
    QVariant v = unwrap(value);
    if (v.canConvert<QDBusObjectPath>()) return v.value<QDBusObjectPath>().path();
    return v.toString();
}
}  // namespace

MprisPlayer::MprisPlayer(const QString &service, QObject *parent)
    : QObject(parent), m_service(service) {
    auto bus = QDBusConnection::sessionBus();

    bus.connect(m_service, kPath, kPropsIface, QStringLiteral("PropertiesChanged"), this,
                SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    bus.connect(m_service, kPath, kPlayerIface, QStringLiteral("Seeked"), this,
                SLOT(onSeeked(qlonglong)));

    refreshAll();
}

void MprisPlayer::refreshAll() {
    getAll(kAppIface);
    getAll(kPlayerIface);
}

// Asynchronous on purpose. These used to block, so one frozen player on the bus
// held up Vespera's own launch for D-Bus's default 25 seconds.
void MprisPlayer::getAll(const char *interface) {
    QDBusMessage msg = QDBusMessage::createMethodCall(m_service, kPath, kPropsIface,
                                                      QStringLiteral("GetAll"));
    msg << QString::fromLatin1(interface);
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(msg, kTimeoutMs), this);
    const QString iface = QString::fromLatin1(interface);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, iface](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                const QDBusPendingReply<QVariantMap> reply = *w;
                if (!reply.isError()) onPropertiesChanged(iface, reply.value(), {});
            });
}

void MprisPlayer::applyPlayerProps(const QVariantMap &props) {
    auto has = [&](const char *k) { return props.contains(QLatin1String(k)); };

    if (has("PlaybackStatus"))
        m_status = unwrap(props.value(QStringLiteral("PlaybackStatus"))).toString();
    if (has("Metadata")) m_metadata = demarshalMap(props.value(QStringLiteral("Metadata")));
    if (has("CanGoNext")) m_canGoNext = unwrap(props.value(QStringLiteral("CanGoNext"))).toBool();
    if (has("CanGoPrevious"))
        m_canGoPrevious = unwrap(props.value(QStringLiteral("CanGoPrevious"))).toBool();
    if (has("CanSeek")) m_canSeek = unwrap(props.value(QStringLiteral("CanSeek"))).toBool();
    if (has("CanControl")) m_canControl = unwrap(props.value(QStringLiteral("CanControl"))).toBool();
    if (has("Volume")) m_volume = unwrap(props.value(QStringLiteral("Volume"))).toDouble();
    if (has("Shuffle")) m_shuffle = unwrap(props.value(QStringLiteral("Shuffle"))).toBool();
    if (has("LoopStatus"))
        m_loopStatus = unwrap(props.value(QStringLiteral("LoopStatus"))).toString();

    emit changed();
}

void MprisPlayer::setPlayerProp(const QString &name, const QVariant &value) {
    auto bus = QDBusConnection::sessionBus();
    QDBusMessage msg =
        QDBusMessage::createMethodCall(m_service, kPath, kPropsIface, QStringLiteral("Set"));
    msg << QString::fromLatin1(kPlayerIface) << name << QVariant::fromValue(QDBusVariant(value));
    bus.asyncCall(msg);
}

void MprisPlayer::setVolume(double v) {
    v = qBound(0.0, v, 1.0);
    m_volume = v;
    setPlayerProp(QStringLiteral("Volume"), v);
    emit changed();
}

void MprisPlayer::setShuffle(bool on) {
    m_shuffle = on;
    setPlayerProp(QStringLiteral("Shuffle"), on);
    emit changed();
}

void MprisPlayer::setLoopStatus(const QString &status) {
    m_loopStatus = status;
    setPlayerProp(QStringLiteral("LoopStatus"), status);
    emit changed();
}

void MprisPlayer::onPropertiesChanged(const QString &interface, const QVariantMap &changed,
                                      const QStringList &) {
    if (interface == QLatin1String(kPlayerIface)) {
        applyPlayerProps(changed);
    } else if (interface == QLatin1String(kAppIface)) {
        if (changed.contains(QStringLiteral("Identity")))
            m_identity = unwrap(changed.value(QStringLiteral("Identity"))).toString();
        if (changed.contains(QStringLiteral("DesktopEntry")))
            m_desktopEntry = unwrap(changed.value(QStringLiteral("DesktopEntry"))).toString();
        emit this->changed();  // the name and the ranking both depend on these
    }
}

void MprisPlayer::onSeeked(qlonglong positionUs) {
    emit seeked(double(positionUs) / 1e6);
}

QString MprisPlayer::title() const {
    return unwrap(m_metadata.value(QStringLiteral("xesam:title"))).toString();
}

QString MprisPlayer::artist() const {
    const QStringList a = demarshalStringList(m_metadata.value(QStringLiteral("xesam:artist")));
    return a.join(QStringLiteral(", "));
}

QString MprisPlayer::album() const {
    return unwrap(m_metadata.value(QStringLiteral("xesam:album"))).toString();
}

QString MprisPlayer::artUrl() const {
    return unwrap(m_metadata.value(QStringLiteral("mpris:artUrl"))).toString();
}

QString MprisPlayer::trackId() const {
    return demarshalObjectPath(m_metadata.value(QStringLiteral("mpris:trackid")));
}

QString MprisPlayer::fileUrl() const {
    return unwrap(m_metadata.value(QStringLiteral("xesam:url"))).toString();
}

double MprisPlayer::lengthSeconds() const {
    return double(unwrap(m_metadata.value(QStringLiteral("mpris:length"))).toLongLong()) / 1e6;
}

void MprisPlayer::requestPosition() {
    if (m_positionPending) return;  // still waiting: don't queue up behind a slow player
    m_positionPending = true;
    QDBusMessage msg =
        QDBusMessage::createMethodCall(m_service, kPath, kPropsIface, QStringLiteral("Get"));
    msg << QString::fromLatin1(kPlayerIface) << QStringLiteral("Position");
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(msg, kTimeoutMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                m_positionPending = false;
                const QDBusPendingReply<QDBusVariant> reply = *w;
                if (!reply.isError())
                    emit positionRead(double(reply.value().variant().toLongLong()) / 1e6);
            });
}

void MprisPlayer::playPause() {
    auto bus = QDBusConnection::sessionBus();
    bus.asyncCall(QDBusMessage::createMethodCall(m_service, kPath, kPlayerIface,
                                                 QStringLiteral("PlayPause")));
}

void MprisPlayer::next() {
    auto bus = QDBusConnection::sessionBus();
    bus.asyncCall(
        QDBusMessage::createMethodCall(m_service, kPath, kPlayerIface, QStringLiteral("Next")));
}

void MprisPlayer::previous() {
    auto bus = QDBusConnection::sessionBus();
    bus.asyncCall(
        QDBusMessage::createMethodCall(m_service, kPath, kPlayerIface, QStringLiteral("Previous")));
}

void MprisPlayer::seekBy(double seconds) {
    auto bus = QDBusConnection::sessionBus();
    QDBusMessage msg =
        QDBusMessage::createMethodCall(m_service, kPath, kPlayerIface, QStringLiteral("Seek"));
    msg << qlonglong(seconds * 1e6);
    bus.asyncCall(msg);
}

void MprisPlayer::seekTo(double seconds, double from) {
    seconds = qMax(0.0, seconds);
    const QString id = trackId();
    // SetPosition needs a valid track path; without one, seek by the difference.
    if (!id.startsWith(QLatin1Char('/')) ||
        id == QLatin1String("/org/mpris/MediaPlayer2/TrackList/NoTrack")) {
        seekBy(seconds - from);
        return;
    }
    QDBusMessage msg = QDBusMessage::createMethodCall(m_service, kPath, kPlayerIface,
                                                      QStringLiteral("SetPosition"));
    msg << QVariant::fromValue(QDBusObjectPath(id)) << qlonglong(seconds * 1e6);
    QDBusConnection::sessionBus().asyncCall(msg);
}

}  // namespace vespera
