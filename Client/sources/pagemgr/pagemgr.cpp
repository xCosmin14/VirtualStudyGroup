#include "pagemgr.h"

QString Pages::getCurrentPath() const { return currentPathStr; }

QVector<QString> Pages::getCurrentPathArr() const { return currentPathArr; }

bool Pages::canGoBack() const { return historyIndex > 0; }

bool Pages::canGoForward() const { return historyIndex + 1 < history.size(); }

void Pages::applyPath(const QString &path) {
    currentPathStr = path;
    currentPathArr = path.split('/', Qt::SkipEmptyParts);
    emit currentPathChanged();
}

void Pages::setCurrentPath(const QString &path) {
    if (currentPathStr == path) return;

    history.resize(historyIndex + 1);
    history.append(path);
    historyIndex = history.size() - 1;

    applyPath(path);
    emit historyChanged();
}

void Pages::goBack() {
    if (!canGoBack()) return;

    --historyIndex;
    applyPath(history[historyIndex]);
    emit historyChanged();
}

void Pages::goForward() {
    if (!canGoForward()) return;

    ++historyIndex;
    applyPath(history[historyIndex]);
    emit historyChanged();
}