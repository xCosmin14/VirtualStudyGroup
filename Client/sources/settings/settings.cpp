#include "settings.h"
#include "../auth/login.h"

#include <QJsonObject>
#include <QRegularExpression>
#include <QtEndian>

#include <QBuffer>
#include <QImageReader>

// Aceleași reguli ca la Register, altfel utilizatorul nu s-ar mai putea loga cu datele noi
static const QRegularExpression reUsername("[^a-zA-Z0-9]");
static const QRegularExpression reName("[^\\p{L} ]");
static const QRegularExpression rePassword("[^a-zA-Z0-9!@#$%^&*|]");

static bool badLength(const QString &s) { return s.length() < 8 || s.length() > 32; }

void Settings::setErrorMessage(const QString &message) {
    m_error = message;
    emit errorMessageChanged();
}

Settings::Settings(NetworkClient *net, QObject *parent) : QObject(parent), m_net(net) {
    if (m_net == nullptr) return;

    QObject::connect(
        m_net, &NetworkClient::getMyDataResponse, this,
        [this](uint16_t status, const QString name, const QString username, const QByteArray &photo) {
            if (status != 200) return;

            m_name = name;
            m_username = username;
            m_photo = photo.isEmpty() ? QString() : "data:image/png;base64," + QString::fromLatin1(photo.toBase64());
            emit myDataChanged();
            setErrorMessage(QString());
        }
    );

    QObject::connect(
        m_net, &NetworkClient::changeUserDataResponse, this,
        [this](uint16_t status) {
            if (status == 200) {
                emit userDataSaved();
                getMyData();
            }
            else if (status == 409) setErrorMessage(authErrorMessage(AuthError::UsernameExists));
            else if (status == 401) setErrorMessage(tr("Sesiunea a expirat. Conectează-te din nou."));
            else setErrorMessage(tr("Eroare server (cod %1).").arg(status));
        }
    );

    QObject::connect(m_net, &NetworkClient::socketError, this, [this](const QString &err) {
        setErrorMessage(tr("Eroare conexiune: %1").arg(err));
    });
}

void Settings::getMyData() {
    if (m_net == nullptr) return;

    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (uid.isEmpty() || token.isEmpty()) return;

    QByteArray body;
    body.reserve(256);
    body.append("[GET_MY_DATA]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   "5");
    appendField(body, "Logged",       "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');
}

void Settings::changeUserData(const QString &newUsername, const QString &newName,
                              const QString &newPassword, const QString &confirmPassword) {
    if (m_net == nullptr) return;

    const QString name = newName.simplified().normalized(QString::NormalizationForm_C);
    const bool usernameChanged = newUsername != m_username;
    const bool nameChanged     = name != m_name;
    const bool passwordChanged = !newPassword.isEmpty() || !confirmPassword.isEmpty();

    AuthError e = AuthError::None;
    if      (usernameChanged && badLength(newUsername))           e = AuthError::UsernameLength;
    else if (usernameChanged && newUsername.contains(reUsername)) e = AuthError::UsernameInvalidChars;
    else if (nameChanged && badLength(name))                      e = AuthError::NameLength;
    else if (nameChanged && name.contains(reName))                e = AuthError::NameInvalidChars;
    else if (passwordChanged && badLength(newPassword))           e = AuthError::PasswordLength;
    else if (passwordChanged && newPassword != confirmPassword)   e = AuthError::PasswordsMismatch;
    else if (passwordChanged && newPassword.contains(rePassword)) e = AuthError::PasswordInvalidChars;

    setErrorMessage(authErrorMessage(e));
    if (e != AuthError::None) return;
    if (!usernameChanged && !nameChanged && !passwordChanged) return;

    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (uid.isEmpty() || token.isEmpty()) return;

    QByteArray body;
    body.reserve(256);
    body.append("[CHANGE_USER_DATA]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   "6");
    appendField(body, "Logged",       "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);
    appendField(body, "New-Username", usernameChanged ? newUsername.toUtf8() : QByteArray());
    appendField(body, "New-Name",     nameChanged ? name.toUtf8() : QByteArray());
    appendField(body, "New-Password", newPassword.toUtf8());

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');
}

void Settings::changePhoto(const QUrl &file) {
    if (m_net == nullptr) return;

    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (uid.isEmpty() || token.isEmpty()) return;

    QImageReader reader(file.toLocalFile());
    reader.setAutoTransform(true);   // pozele de pe telefon pot fi rotite
    QImage img = reader.read();
    if (img.isNull()) {
        setErrorMessage(tr("Imaginea nu poate fi citită."));
        return;
    }

    img = img.scaled(256, 256, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    img = img.copy((img.width() - 256) / 2, (img.height() - 256) / 2, 256, 256); //o centrează după ce îi dă mărimea fixă
    QByteArray photo;
    QBuffer buffer(&photo);
    buffer.open(QIODevice::WriteOnly);
    if (!img.save(&buffer, "PNG")) return;

    QByteArray body;
    body.reserve(256);
    body.append("[CHANGE_USER_DATA]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   "6");
    appendField(body, "Logged",       "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);
    appendField(body, "Photo", photo);


    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');
}