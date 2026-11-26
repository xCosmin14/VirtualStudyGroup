#include "login.h"
#include "auth_errors.h"

#include <QRegularExpression>
#include <QDebug>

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
        setErrorMessage(1);
        return false;
    }
    if (this->formUsername.contains(reUsername)) {
        setErrorMessage(2);
        return false;
    }
    return true;
}

bool Login::check_password() {
    if (this->formPassword.length() < 8 || this->formPassword.length() > 32) {
        setErrorMessage(6);
        return false;
    }
    if (this->formPassword.contains(rePassword)) {
        setErrorMessage(7);
        return false;
    }
    return true;
}

void Login::setErrorMessage(AuthError e) {
    setErrorMessage(static_cast<uint16_t>(e));
}

void Login::setErrorMessage(uint16_t code) {
    this->error = authErrorMessage(code);
    emit errorMessageChanged();
}

QByteArray Login::prepare_payload_data() {
    /*
        LOGICA PENTRU CREAREA FORMATULUI PROPRIU DE PAYLOAD
    */

    this->formPassword.fill(QChar('\0'));
    this->formPassword.clear();

    return "";
}

uint8_t Login::login_request() {
    setErrorMessage(AuthError::None);

    if (this->formUsername.length() == 0 || this->formPassword.length() == 0) {
        setErrorMessage(8);
        return 0;
    }

    sanitize_inputs();

    if (!check_username() || !check_password()) return 0;

    QByteArray packet = prepare_payload_data();

    // După trimitere, șterge și buffer-ul pachetului din memorie:
    packet.fill('\0');

    return 1;
}