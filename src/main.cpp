// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "engine/DocumentController.h"

#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <QStandardPaths>
#include <QtQml>

#include <sailfishapp.h>

#include <clocale>

#include <unistd.h>

namespace
{
    const int StopTimeoutMs = 2000;

    EnginePaths enginePaths()
    {
        EnginePaths paths;
        paths.install = QStringLiteral("/usr/share/harbour-fjordoffice");
        paths.data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        paths.cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        // The library's time tells builds of the same version apart
        const QFileInfo library(paths.install + QStringLiteral("/lib/libfjordengine.so"));
        paths.buildId = QStringLiteral(APP_VERSION " ") + library.lastModified().toString(Qt::ISODate);
        return paths;
    }
}

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // The same names as in the .desktop file: Sailjail lets the app write only to their folders
    app->setOrganizationName(QStringLiteral("io.github.fsilye"));
    app->setApplicationName(QStringLiteral("harbour-fjordoffice"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));
    // Qt takes over the user's locale; the engine's C++ reads numbers with a decimal point
    std::setlocale(LC_NUMERIC, "C");

    qmlRegisterUncreatableType<DocumentController>("FjordOffice", 1, 0, "DocumentController", QString());
    DocumentController document(enginePaths());
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), app->applicationVersion());
    view->rootContext()->setContextProperty(QStringLiteral("openDocument"), &document);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    const int result = app->exec();
    // A document being opened can't be interrupted, and the user has closed the app
    if (!document.stop(StopTimeoutMs))
        _exit(result);
    return result;
}
