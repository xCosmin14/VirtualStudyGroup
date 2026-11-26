#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class Pages : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentPath READ getCurrentPath WRITE setCurrentPath NOTIFY currentPathChanged)
    Q_PROPERTY(QVector<QString> currentPathArr READ getCurrentPathArr NOTIFY currentPathChanged)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY historyChanged)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY historyChanged)

private:
    QString currentPathStr;
    QVector<QString> currentPathArr;
    QVector<QString> history;
    int historyIndex = -1;

    void applyPath(const QString &path);

public:
    QString getCurrentPath() const;
    QVector<QString> getCurrentPathArr() const;
    bool canGoBack() const;
    bool canGoForward() const;

    explicit Pages(QObject *parent = nullptr) : QObject(parent) {
        setCurrentPath("/register");
    }

    Q_INVOKABLE void setCurrentPath(const QString &path);
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void goForward();

signals:
    void currentPathChanged();
    void historyChanged();
};