// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "engine/EngineTest.h"

#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <QtQml>

#include <sailfishapp.h>

#include <clocale>

#include <unistd.h>

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // The same names as in the .desktop file: Sailjail lets the app write only to their folders
    app->setOrganizationName(QStringLiteral("io.github.fsilye"));
    app->setApplicationName(QStringLiteral("harbour-fjordoffice"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));
    // Qt takes over the user's locale; the engine's C++ reads numbers with a decimal point
    std::setlocale(LC_NUMERIC, "C");

    qmlRegisterUncreatableType<EngineTest>("FjordOffice", 1, 0, "EngineTest", QString());
    EngineTest engineTest;
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), app->applicationVersion());
    view->rootContext()->setContextProperty(QStringLiteral("engineTest"), &engineTest);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    const int result = app->exec();
    // The engine can't be interrupted; don't wait for it when the app is closed during the test
    if (engineTest.isRunning())
        _exit(result);
    return result;
}
