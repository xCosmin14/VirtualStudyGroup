#include "register.h"
#include "auth_errors.h"

#include <QString>
#include <QtEndian>
#include <QRegularExpression>

static const QRegularExpression reUsername("[^a-zA-Z0-9]");
static const QRegularExpression reName("[^\\p{L} ]");
static const QRegularExpression rePassword("[^a-zA-Z0-9!@#$%^&*|]");

void Register::setUsername(const QString &u) {
    this->formUsername = u;
}

void Register::setName(const QString &n) {
    this->formName = n;
}

void Register::setPassword(const QString &p) {
    this->formPassword = p;
}

void Register::setConfirmPassword(const QString &cp) {
    this->formConfirmPassword = cp;
}

void Register::sanitize_inputs() {
    this->formUsername = this->formUsername.trimmed();
    this->formName = this->formName.simplified();
    this->formName = this->formName.normalized(QString::NormalizationForm_C);
}

static void appendField(QByteArray &buf, const QByteArray &key, const QByteArray &value) {
    buf.append(key); buf.append(':');
    buf.append(QByteArray::number(value.size()));
    buf.append(':'); buf.append(value);
    buf.append("\r\n");
}

QByteArray Register::prepare_payload_data() {
    this->formConfirmPassword.fill(QChar('\0'));
    this->formConfirmPassword.clear();

    QByteArray nameUTF8     = this->formName.toUtf8();
    QByteArray usernameUTF8 = this->formUsername.toUtf8();
    QByteArray passwordUTF8 = this->formPassword.toUtf8();

    this->formPassword.fill(QChar('\0'));
    this->formPassword.clear();

    if (nameUTF8.size() > 128 || usernameUTF8.size() > 32 || passwordUTF8.size() > 32) {
        passwordUTF8.fill('\0');
        return QByteArray();
    }

    QByteArray body;
    body.reserve(256);
    body.append("[REGISTER]\r\n");
    appendField(body, "Version",    "1");
    appendField(body, "Request-ID", "1");
    appendField(body, "Logged",     "0");
    appendField(body, "Name",       nameUTF8);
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


bool Register::check_username() {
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

bool Register::check_name() {
    if (this->formName.length() < 8 || this->formName.length() > 32) {
        setErrorMessage(AuthError::NameLength);
        return false;
    }
    if (this->formName.contains(reName)) {
        setErrorMessage(AuthError::NameInvalidChars);
        return false;
    }
    return true;
}

bool Register::check_password() {
    if (this->formPassword.length() < 8 || this->formPassword.length() > 32) {
        setErrorMessage(AuthError::PasswordLength);
        return false;
    }
    if (this->formPassword != this->formConfirmPassword) {
        setErrorMessage(AuthError::PasswordsMismatch);
        return false;
    }
    if (this->formPassword.contains(rePassword) || this->formConfirmPassword.contains(rePassword)) {
        setErrorMessage(AuthError::PasswordInvalidChars);
        return false;
    }
    return true;
}

void Register::setErrorMessage(AuthError e) {
    setErrorMessage(static_cast<uint16_t>(e));
}

void Register::setErrorMessage(uint16_t code) {
    this->error = authErrorMessage(code);
    emit errorMessageChanged();
}


Register::Register(NetworkClient *net, QObject *parent) : QObject(parent), m_net(net)
{
    QObject::connect(m_net, &NetworkClient::registerResponse, this, [this](uint16_t status) {
        if (status == 201) emit registerSuccess();
        else if (status >= 400 && status <= 500) setErrorMessage(AuthError::UsernameExists);
        else setErrorMessage(AuthError::ConnectionError);

    });

    QObject::connect(m_net, &NetworkClient::socketError, this, [this](const QString &err) {
        this->error = tr("Eroare conexiune: %1").arg(err);
        emit errorMessageChanged();
    });
}


uint16_t Register::register_request() {
    setErrorMessage(AuthError::None);

    if (this->formName.isEmpty() || this->formUsername.isEmpty() ||
        this->formPassword.isEmpty() || this->formConfirmPassword.isEmpty())
    {
        setErrorMessage(8);
        return 0;
    }

    sanitize_inputs();
    if (!check_username() || !check_name() || !check_password()) return 0;

    QByteArray payload = prepare_payload_data();
    if (payload.isEmpty() || m_net == nullptr) return 0;

    m_net->sendApiRequest("127.0.0.1", 6767, payload);
    payload.fill('\0');

    return 1;
}