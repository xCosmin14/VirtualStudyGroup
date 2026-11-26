#include "register.h"
#include "auth_errors.h"

#include <QString>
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

void Register::prepare_payload_data() {
    this->formConfirmPassword.fill(QChar('\0'));
    this->formConfirmPassword.clear();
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

uint16_t Register::register_request() {
    setErrorMessage(AuthError::None);

    if (this->formName.length() == 0 || this->formUsername.length() == 0 ||
        this->formPassword.length() == 0 || this->formConfirmPassword.length() == 0)
    {
        setErrorMessage(8);
        return 0;
    }

    sanitize_inputs();
    if (!check_username() || !check_name() || !check_password()) return 0;

    prepare_payload_data();

    /*
        LOGICA DE TRIMITERE
    */
    this->formPassword.fill(QChar('\0'));
    this->formPassword.clear();

    return 1;
}