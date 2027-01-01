#include "login.h"
#include "auth_errors.h"
#include "../settings/settings.h"

#include <QRegularExpression>
#include <QtEndian>

#include <QStandardPaths>
#include <QDir>
#include <QSaveFile>
#include <QFile>

#include <QJsonDocument>
#include <QJsonObject>

static const QRegularExpression reUsername("[^a-zA-Z0-9]");
static const QRegularExpression rePassword("[^a-zA-Z0-9!@#$%^&*|]");

void Login::setUsername(const QString &u) {
    this->formUsername = u;
}

void Login::setPassword(const QString &p) {
    this->formPassword = p;
}

void Login::sanitize_inputs() {
    this->formUsername = this->formUsername.trimmed();
}

bool Login::check_username() {
    if (this->formUsername.length() < 8 || this->formUsername.length() > 32) {
        setErrorMessage(AuthError::UsernameLength);
        return false;
    }
    if (this->formUsername.contains(reUsername)) {
        setErrorMessage(AuthError::UsernameInvalidChars);
        return false;
    }
    return true;
}

bool Login::check_password() {
    if (this->formPassword.length() < 8 || this->formPassword.length() > 32) {
        setErrorMessage(AuthError::PasswordLength);
        return false;
    }
    if (this->formPassword.contains(rePassword)) {
        setErrorMessage(AuthError::PasswordInvalidChars);
        return false;
    }
    return true;
}

void appendField(QByteArray &buf, const QByteArray &key, const QByteArray &value) {
    buf.append(key); buf.append(':');
    buf.append(QByteArray::number(value.size()));
    buf.append(':'); buf.append(value);
    buf.append("\r\n");
}

void Login::setErrorMessage(AuthError e) {
    setErrorMessage(static_cast<uint16_t>(e));
}

void Login::setErrorMessage(uint16_t code) {
    this->error = authErrorMessage(code);
    emit errorMessageChanged();
}

QByteArray Login::prepare_payload_data() {
    QByteArray usernameUTF8 = this->formUsername.toUtf8();
    QByteArray passwordUTF8 = this->formPassword.toUtf8();

    this->formPassword.fill(QChar('\0'));
    this->formPassword.clear();

    if (usernameUTF8.size() > 32 || passwordUTF8.size() > 32) {
        passwordUTF8.fill('\0');
        return QByteArray();
    }

    QByteArray body;
    body.reserve(256);
    body.append("[LOGIN]\r\n");
    appendField(body, "Version",    "1");
    appendField(body, "Request-ID", "2");
    appendField(body, "Logged",     "0");
    appendField(body, "Username",   usernameUTF8);
    appendField(body, "Password",   passwordUTF8);

    passwordUTF8.fill('\0');

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);

    body.fill('\0');

    return packet;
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
    appendField(body, "Logged",       "1");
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

static bool writeSessionObject(const QJsonObject &obj) {
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dirPath.isEmpty() || !QDir().mkpath(dirPath)) return false;

    QSaveFile file(dirPath + QStringLiteral("/session.json"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;

#ifdef Q_OS_UNIX
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif

    const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    if (file.write(json) != json.size()) {
        file.cancelWriting();
        return false;
    }

    return file.commit();
}

bool Login::loadDarkMode() {
    const QJsonObject obj = readSessionObject();
    m_darkMode = obj.value(QStringLiteral("dark_mode")).toBool(false);
    return m_darkMode;
}

bool Login::saveDarkMode(bool darkMode) {
    QJsonObject obj = readSessionObject();
    if (obj.contains(QStringLiteral("dark_mode")) &&
        obj.value(QStringLiteral("dark_mode")).toBool() == darkMode) {
        m_darkMode = darkMode;
        return true;
    }

    obj[QStringLiteral("dark_mode")] = darkMode;
    if (!writeSessionObject(obj)) return false;

    m_darkMode = darkMode;
    return true;
}

bool Login::saveSession(const QString &uid, const QString &token) {
    QJsonObject session = readSessionObject();
    session[QStringLiteral("uid")] = uid;
    session[QStringLiteral("device_token")] = token;
    if (!session.contains(QStringLiteral("dark_mode"))) {
        session[QStringLiteral("dark_mode")] = m_darkMode;
    }
    return writeSessionObject(session);
}

bool Login::get_startup_status() {
    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();

    if (uid.isEmpty() || token.isEmpty()) return false;

    QByteArray body;
    body.reserve(256);
    body.append("[LOGIN_CHECK]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   "3");
    appendField(body, "Logged",       "0");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    if (m_net == nullptr) return false;
    m_startupCheckPending = true;
    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');

    return true;
}

void Login::clearSession() {
    QJsonObject session = readSessionObject();
    session.remove(QStringLiteral("uid"));
    session.remove(QStringLiteral("device_token"));
    if (!session.contains(QStringLiteral("dark_mode"))) {
        session[QStringLiteral("dark_mode")] = m_darkMode;
    }
    writeSessionObject(session);

    this->formUsername.clear();
    this->formPassword.fill(QChar('\0'));
    this->formPassword.clear();
    this->error.clear();
    emit errorMessageChanged();
}

void Login::logout() {
    if (m_net == nullptr) {
        clearSession();
        emit logoutSuccess();
        return;
    }

    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (uid.isEmpty() || token.isEmpty()) {
        clearSession();
        emit logoutSuccess();
        return;
    }

    QByteArray body;
    body.reserve(256);
    body.append("[LOGOUT]\r\n");
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   "4");
    appendField(body, "Logged",       "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    m_logoutPending = true;
    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');
}


uint8_t Login::login_request() {
    if (m_loginPending) return 0;
    setErrorMessage(AuthError::None);

    if (this->formUsername.isEmpty() || this->formPassword.isEmpty()) {
        setErrorMessage(AuthError::EmptyFields);
        return 0;
    }

    sanitize_inputs();
    if (!check_username() || !check_password()) return 0;

    QByteArray payload = prepare_payload_data();
    if (payload.isEmpty()) return 0;

    m_loginPending = true;
    m_net->sendApiRequest("127.0.0.1", 6767, payload);
    payload.fill('\0');

    return 1;
}

Login::Login(NetworkClient *net, QObject *parent) : QObject(parent), m_net(net) {
    if (m_net == nullptr) return;

    QObject::connect(
        m_net, &NetworkClient::loginResponse, this,
        [this](uint16_t status, const QString uid, const QString token) {
            m_loginPending = false;
            if (status == 200) {
                if (!saveSession(uid, token)) {
                    this->error = tr("Nu s-a putut salva sesiunea.");
                    emit errorMessageChanged();
                    return;
                }
                emit loginSuccess();
            } else if (status == 401)
                setErrorMessage(AuthError::WrongInputs);
            else if (status == 400)
                setErrorMessage(AuthError::InvalidLoginFormat);
            else if (status == 500)
                setErrorMessage(AuthError::ConnectionError);
            else {
                this->error = tr("Eroare server (cod %1).").arg(status);
                emit errorMessageChanged();
            }
        }
    );

    QObject::connect(
        m_net, &NetworkClient::loginCheckResponse, this,
        [this](uint16_t status) {
            m_startupCheckPending = false;
            if (status == 200) emit loginSuccess();
        }
    );

    QObject::connect(
        m_net, &NetworkClient::logoutResponse, this,
        [this](uint16_t status) {
            Q_UNUSED(status);
            m_logoutPending = false;
            clearSession();
            emit logoutSuccess();
        }
    );

    // Serverul poate închide fără răspuns; altfel login-ul ar rămâne blocat
    QObject::connect(m_net, &NetworkClient::disconnected, this, [this]() { m_loginPending = false; });

    QObject::connect(m_net, &NetworkClient::socketError, this, [this](const QString &err) {
        m_loginPending = false;
        if (m_startupCheckPending) {
            m_startupCheckPending = false;
            return;
        }
        if (m_logoutPending) {
            m_logoutPending = false;
            clearSession();
            emit logoutSuccess();
            return;
        }
        this->error = tr("Eroare conexiune: %1").arg(err);
        emit errorMessageChanged();
    });
}