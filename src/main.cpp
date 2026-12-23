// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/RecentFiles.h"
#include "engine/Converter.h"
#include "engine/DocumentController.h"
#include "nextcloud/NextcloudAccount.h"
#include "nextcloud/NextcloudClient.h"
#include "nextcloud/NextcloudFiles.h"
#include "nextcloud/NextcloudSync.h"
#include "platform/FileOpener.h"
#include "view/DocumentView.h"
#include "view/DocumentInput.h"
#include "view/PreviewImages.h"
#include "view/FieldFrames.h"
#include "view/SelectionView.h"
#include "view/SheetHeadings.h"
#include "view/SheetView.h"

#include <QDateTime>
#include <QDir>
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
    const char InstallDir[] = "/usr/share/harbour-fjordoffice";
    const int StopTimeoutMs = 2000;

    EnginePaths enginePaths()
    {
        EnginePaths paths;
        paths.install = QString::fromLatin1(InstallDir);
        paths.data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        paths.cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        // The library's time tells builds of the same version apart
        const QFileInfo library(paths.install + QStringLiteral("/lib/libfjordengine.so"));
        paths.buildId = QStringLiteral(APP_VERSION " ") + library.lastModified().toString(Qt::ISODate);
        // Not applicationFilePath(): that is the booster's when one started the app
        paths.converter = QStringLiteral("/usr/bin/harbour-fjordoffice");
        return paths;
    }
}

int main(int argc, char *argv[])
{
    if (Converter::requested(argc, argv))
        _exit(Converter::run(InstallDir, argv));

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // The same names as in the .desktop file: Sailjail lets the app write only to their folders
    app->setOrganizationName(QStringLiteral("io.github.fsilye"));
    app->setApplicationName(QStringLiteral("harbour-fjordoffice"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));
    // Qt takes over the user's locale; the engine's C++ reads numbers with a decimal point
    std::setlocale(LC_NUMERIC, "C");

    qmlRegisterUncreatableType<DocumentController>("FjordOffice", 1, 0, "DocumentController", QString());
    qmlRegisterType<DocumentView>("FjordOffice", 1, 0, "DocumentView");
    qmlRegisterType<DocumentInput>("FjordOffice", 1, 0, "DocumentInput");
    qmlRegisterType<SelectionView>("FjordOffice", 1, 0, "SelectionView");
    qmlRegisterType<FieldFrames>("FjordOffice", 1, 0, "FieldFrames");
    qmlRegisterType<SheetHeadings>("FjordOffice", 1, 0, "SheetHeadings");
    qmlRegisterType<SheetView>("FjordOffice", 1, 0, "SheetView");
    qmlRegisterUncreatableType<NextcloudAccount>("FjordOffice", 1, 0, "NextcloudAccount", QString());
    qmlRegisterUncreatableType<NextcloudFiles>("FjordOffice", 1, 0, "NextcloudFiles", QString());
    qmlRegisterUncreatableType<NextcloudSync>("FjordOffice", 1, 0, "NextcloudSync", QString());
    const EnginePaths paths = enginePaths();
    DocumentController document(paths);
    RecentFiles recentFiles(paths.data + QStringLiteral("/recent.json"));
    FileOpener fileOpener;
    NextcloudClient nextcloudClient;
    NextcloudAccount nextcloud(&nextcloudClient, paths.data + QStringLiteral("/settings.conf"));
    // 0.28 kept read-only copies in the cache; from 0.29 they are in the data folder, so that
    // changes not uploaded yet survive
    QDir(paths.cache + QStringLiteral("/nextcloud")).removeRecursively();
    NextcloudSync nextcloudSync(&nextcloudClient, &nextcloud, paths.data + QStringLiteral("/nextcloud"),
                                paths.data + QStringLiteral("/nextcloud.json"),
                                [&document](const QString &path) { return document.recoveryTime(path).isValid(); });
    QObject::connect(&document, &DocumentController::fileSaved, &nextcloudSync, &NextcloudSync::saved);
    NextcloudFiles nextcloudFiles(&nextcloudClient, &nextcloud, paths.data + QStringLiteral("/nextcloud"), &nextcloudSync);
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->addImageProvider(QStringLiteral("previews"), new PreviewImages);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), app->applicationVersion());
    view->rootContext()->setContextProperty(QStringLiteral("openDocument"), &document);
    view->rootContext()->setContextProperty(QStringLiteral("recentFiles"), &recentFiles);
    view->rootContext()->setContextProperty(QStringLiteral("fileOpener"), &fileOpener);
    view->rootContext()->setContextProperty(QStringLiteral("nextcloud"), &nextcloud);
    view->rootContext()->setContextProperty(QStringLiteral("nextcloudFiles"), &nextcloudFiles);
    view->rootContext()->setContextProperty(QStringLiteral("nextcloudSync"), &nextcloudSync);
    view->setSource(SailfishApp::pathToMainQml());
    // Calls come in exec(), when the pages are there
    fileOpener.listen();
    view->show();
    const int result = app->exec();
    // The engine can't always be interrupted, and the user has closed the app
    if (!document.stop(StopTimeoutMs))
        _exit(result);
    return result;
}
