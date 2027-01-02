#include "settings.h"
#include "../auth/auth_errors.h"
#include "../state/appstate.h"

#include <QRegularExpression>
#include <QVariantMap>

#include <QBuffer>
#include <QImageReader>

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

    QObject::connect(
        m_net, &NetworkClient::friendsResponse, this,
        [this](uint16_t status, const QByteArray &data) {
            if (status == 401) return setErrorMessage(tr("Sesiunea a expirat. Conectează-te din nou."));
            if (status != 200) return setErrorMessage(tr("Eroare server (cod %1).").arg(status));

            m_friends.clear();
            for (const QByteArray &row : data.split('\n')) {
                // uid, username, nume, poză
                const QList<QByteArray> parts = row.split('\x1F');
                if (parts.size() != 4) continue;   // răspuns gol = niciun prieten

                m_friends.append(QVariantMap{
                    {"uid",      QString::fromUtf8(parts[0])},
                    {"username", QString::fromUtf8(parts[1])},
                    {"name",     QString::fromUtf8(parts[2])},
                    {"photo",    parts[3].isEmpty() ? QString() : "data:image/png;base64," + QString::fromLatin1(parts[3])}
                });
            }
            emit friendsChanged();
        }
    );

    QObject::connect(m_net, &NetworkClient::removeFriendResponse, this, [this](uint16_t status) {
        // 404 = nu mai erați prieteni, deci lista afișată e veche
        if (status == 200 || status == 404) get_friends();
        else if (status == 401) setErrorMessage(tr("Sesiunea a expirat. Conectează-te din nou."));
        else setErrorMessage(tr("Eroare server (cod %1).").arg(status));
    });

    QObject::connect(m_net, &NetworkClient::socketError, this, [this](const QString &err) {
        setErrorMessage(tr("Eroare conexiune: %1").arg(err));
    });
}

void Settings::getMyData() {
    sendAuthRequest(m_net, "GET_MY_DATA", REQ_GET_MY_DATA);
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

    sendAuthRequest(m_net, "CHANGE_USER_DATA", REQ_CHANGE_USER_DATA, {
        {"New-Username", usernameChanged ? newUsername.toUtf8() : QByteArray()},
        {"New-Name",     nameChanged ? name.toUtf8() : QByteArray()},
        {"New-Password", newPassword.toUtf8()}
    });
}

void Settings::changePhoto(const QUrl &file) {
    if (m_net == nullptr) return;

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

    sendAuthRequest(m_net, "CHANGE_USER_DATA", REQ_CHANGE_USER_DATA, {{"Photo", photo}});
}

void Settings::get_friends() {
    sendAuthRequest(m_net, "GET_FRIENDS", REQ_GET_FRIENDS);
}

void Settings::remove_friend(const QString &uid) {
    sendAuthRequest(m_net, "REMOVE_FRIEND", REQ_REMOVE_FRIEND, {{"Target-UID", uid.toUtf8()}});
}
