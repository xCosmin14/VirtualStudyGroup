#include "appstate.h"

#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QVariantMap>
#include <QtEndian>

void appendField(QByteArray &buf, const QByteArray &key, const QByteArray &value) {
    buf.append(key); buf.append(':');
    buf.append(QByteArray::number(value.size()));
    buf.append(':'); buf.append(value);
    buf.append("\r\n");
}

QJsonObject readSessionObject() {
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dirPath.isEmpty()) return {};

    QFile session_file(dirPath + QStringLiteral("/session.json"));
    if (!session_file.open(QIODevice::ReadOnly)) return {};

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(session_file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) return {};

    return doc.object();
}

bool sendAuthRequest(NetworkClient *net, const QByteArray &action, RequestId id, const RequestFields &fields, bool quiet) {
    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (net == nullptr || uid.isEmpty() || token.isEmpty()) return false;

    QByteArray body;
    body.reserve(256);
    body.append("[" + action + "]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   QByteArray::number(id));
    appendField(body, "Logged",       id == REQ_LOGIN_CHECK ? "0" : "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);
    for (const auto &[key, value] : fields) appendField(body, key, value);

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    net->sendApiRequest("127.0.0.1", 6767, packet, quiet);
    packet.fill('\0');
    return true;
}

enum { NOTIF_FRIEND_REQUEST = 1, NOTIF_FRIEND_ACCEPTED };

static QString notificationTitle(int type, const QString &actor) {
    switch (type) {
        case NOTIF_FRIEND_REQUEST:  return AppState::tr("%1 ți-a trimis o cerere de prietenie").arg(actor);
        case NOTIF_FRIEND_ACCEPTED: return AppState::tr("%1 ți-a acceptat cererea de prietenie").arg(actor);
        default:                    return AppState::tr("Notificare nouă de la %1").arg(actor);
    }
}

AppState::AppState(NetworkClient *net, QObject *parent) : QObject(parent), m_net(net) {
    if (m_net == nullptr) return;

    m_timer.setInterval(3000);
    QObject::connect(&m_timer, &QTimer::timeout, this, &AppState::poll);

    QObject::connect(
        m_net, &NetworkClient::notificationsResponse, this,
        [this](uint16_t status, const QByteArray &data) {
            if (!m_timer.isActive()) return; // răspuns sosit după logout

            m_waitTicks = 0;
            if (status == 401) return m_timer.stop();
            if (status != 200 || m_sentAfter != m_lastId) return;

            const bool firstLoad = m_lastId == 0;
            bool newFriend = false;
            QVariantList list = firstLoad ? QVariantList() : m_notifications;
            for (const QByteArray &row : data.split('\n')) {
                // id, tip, uid autor, nume autor, grup, detalii, dată, poză (a grupului, dacă există grup, altfel a autorului)
                const QList<QByteArray> parts = row.split('\x1F');
                if (parts.size() != 8) continue;

                m_lastId = parts[0].toLongLong();
                const int type = parts[1].toInt();
                newFriend |= !firstLoad && type == NOTIF_FRIEND_ACCEPTED;
                list.prepend(QVariantMap{
                    {"id",        m_lastId},
                    {"isRequest", type == NOTIF_FRIEND_REQUEST},
                    {"actorUid",  QString::fromUtf8(parts[2])},
                    {"title",     notificationTitle(type, QString::fromUtf8(parts[3]))},
                    {"createdAt", parts[6].toLongLong()},
                    {"name",      QString::fromUtf8(parts[4].isEmpty() ? parts[3] : parts[4])},
                    {"photo",     parts[7].isEmpty() ? QString() : "data:image/png;base64," + QString::fromLatin1(parts[7])}
                });
            }
            if (list == m_notifications) return;
            m_notifications = list;
            emit notificationsChanged();
            if (newFriend) emit friendsChanged();
        }
    );

    QObject::connect(m_net, &NetworkClient::notificationActionResponse, this, [this](uint16_t status) {
        if (status == 200) emit friendsChanged();   // poate fi o cerere acceptată
        else if (status != 404) m_lastId = 0;
    });
    QObject::connect(m_net, &NetworkClient::socketError, this, [this]() { m_lastId = 0; });
}

void AppState::start() {
    stop();
    m_timer.start();
    poll();
}

void AppState::stop() {
    m_timer.stop();
    m_lastId = 0;
    m_waitTicks = 0;
    m_notifications.clear();
    emit notificationsChanged();
}

void AppState::poll() {
    if (m_waitTicks > 0 && --m_waitTicks > 0) return;

    m_waitTicks = 5;
    m_sentAfter = m_lastId;
    sendAuthRequest(m_net, "GET_NOTIFICATIONS", REQ_GET_NOTIFICATIONS, {{"After-ID", QByteArray::number(m_lastId)}}, true);
}

void AppState::removeNotification(qint64 id) {
    m_notifications.removeIf([id](const QVariant &n) { return n.toMap().value("id").toLongLong() == id; });
    emit notificationsChanged();
}

void AppState::answerFriendRequest(qint64 id, const QString &actorUid, bool accept) {
    if (sendAuthRequest(
        m_net, "ANSWER_FRIEND_REQUEST", REQ_NOTIFICATION_ACTION,
        {{"Target-UID", actorUid.toUtf8()}, {"Action", accept ? "1" : "0"}})
    ) removeNotification(id);
}

void AppState::dismissNotification(qint64 id) {
    if (sendAuthRequest(
        m_net, "DISMISS_NOTIFICATION", REQ_NOTIFICATION_ACTION,
        {{"Notification-ID", QByteArray::number(id)}})
    ) removeNotification(id);
}

void AppState::dismissAllNotifications() {
    if (m_notifications.isEmpty()) return;

    const QByteArray newest = QByteArray::number(m_notifications.first().toMap().value("id").toLongLong());
    if (!sendAuthRequest(m_net, "DISMISS_ALL_NOTIFICATIONS", REQ_NOTIFICATION_ACTION, {{"Last-Notification-ID", newest}})) return;

    m_notifications.removeIf([](const QVariant &n) { return !n.toMap().value("isRequest").toBool(); });
    emit notificationsChanged();
}
