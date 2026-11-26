#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlEngine>

#include "sources/pagemgr/pagemgr.h"

#include "sources/auth/register.h"
#include "sources/auth/login.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);

    Pages pageMgr;

    Register registerForm; Login loginForm;


    qmlRegisterSingletonInstance("Client", 1, 0, "PageMgr", &pageMgr);

    qmlRegisterSingletonInstance("Client", 1, 0, "RegisterForm", &registerForm);
    qmlRegisterSingletonInstance("Client", 1, 0, "LoginForm", &loginForm);


    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Client", "Main");

    return QGuiApplication::exec();
}