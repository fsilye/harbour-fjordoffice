// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "NextcloudAccount.h"
#include "NextcloudClient.h"
#include "core/ServerUrl.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace
{
    const QString LoginPath = QStringLiteral("/index.php/login/v2");
    const QString UserPath = QStringLiteral("/ocs/v2.php/cloud/user?format=json");
    const QString TokenPath = QStringLiteral("/ocs/v2.php/core/apppassword?format=json");
    const QString Group = QStringLiteral("nextcloud");

    QString text(const QJsonObject &object, const char *key)
    {
        return object.value(QLatin1String(key)).toString();
    }
}

NextcloudAccount::NextcloudAccount(NextcloudClient *client, const QString &settingsFile, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_settingsFile(settingsFile)
{
    m_pollTimer.setInterval(PollMs);
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &NextcloudAccount::poll);
    load();
}

QByteArray NextcloudAccount::authorization() const
{
    return "Basic " + (m_loginName + QLatin1Char(':') + m_token).toUtf8().toBase64();
}

QString NextcloudAccount::filesPath() const
{
    return QStringLiteral("/remote.php/dav/files/") + QString::fromLatin1(QUrl::toPercentEncoding(m_userId));
}

void NextcloudAccount::login(const QString &server)
{
    cancelLogin();
    const QUrl url = ServerUrl::normalize(server);
    if (!url.isValid() || !ServerUrl::isSafe(url)) {
        setError(BadAddress);
        return;
    }
    setError(NoError);
    m_server = url;
    save();
    emit accountChanged();
    setBusy(true);
    const int request = m_request;
    m_client->postForm(m_server, LoginPath, {}, [this, request](const NextcloudReply &reply) {
        if (request == m_request)
            onLoginPage(reply);
    });
}

void NextcloudAccount::cancelLogin()
{
    ++m_request;
    m_pollTimer.stop();
    m_pollToken.clear();
    if (!loggedIn()) { // a token may just have come
        deleteToken();
        m_token.clear();
    }
    setBusy(false);
}

void NextcloudAccount::logout()
{
    cancelLogin();
    setError(NoError);
    deleteToken();
    forgetToken();
    emit loggedOut();
}

void NextcloudAccount::reject()
{
    forgetToken();
    setError(Expired);
}

// The login page and where to ask must be on a safe address; where to ask must be the same server
void NextcloudAccount::onLoginPage(const NextcloudReply &reply)
{
    const QJsonObject flow = QJsonDocument::fromJson(reply.body).object();
    const QUrl page(text(flow, "login"));
    const QJsonObject poll = flow.value(QStringLiteral("poll")).toObject();
    const QUrl endpoint(text(poll, "endpoint"));
    m_pollToken = text(poll, "token");
    if (reply.status == 0) {
        fail(Unreachable, reply.problem());
    } else if (!reply.ok() || m_pollToken.isEmpty() || !ServerUrl::isSafe(page) || !ServerUrl::isSafe(endpoint)
               || endpoint.host() != m_server.host()) {
        fail(NotNextcloud);
    } else {
        m_pollServer = endpoint;
        m_pollUntil = QDateTime::currentDateTimeUtc().addSecs(LoginMinutes * 60);
        m_pollTimer.start();
        emit browserRequested(page.toString(QUrl::FullyEncoded));
    }
}

void NextcloudAccount::poll()
{
    if (QDateTime::currentDateTimeUtc() > m_pollUntil) {
        fail(TimedOut);
        return;
    }
    const int request = m_request;
    QUrl server = m_pollServer;
    const QString path = server.path(QUrl::FullyEncoded);
    server.setPath(QString());
    m_client->postForm(server, path, {{QStringLiteral("token"), m_pollToken}}, [this, request](const NextcloudReply &reply) {
        if (request == m_request)
            onPoll(reply);
    });
}

// 404 until the user is done; a lost connection is tried again. The server gives the app password
// only once
void NextcloudAccount::onPoll(const NextcloudReply &reply)
{
    if (!reply.ok()) {
        m_pollTimer.start();
        return;
    }
    const QJsonObject login = QJsonDocument::fromJson(reply.body).object();
    m_loginName = text(login, "loginName");
    m_token = text(login, "appPassword");
    m_pollToken.clear();
    if (m_loginName.isEmpty() || m_token.isEmpty()) {
        fail(Refused);
        return;
    }
    const int request = m_request;
    m_client->getOcs(m_server, UserPath, authorization(), [this, request](const NextcloudReply &reply) {
        if (request == m_request)
            onUser(reply);
    });
}

void NextcloudAccount::onUser(const NextcloudReply &reply)
{
    const QJsonObject user = reply.ocsData();
    const QString userId = text(user, "id");
    if (!reply.ok() || userId.isEmpty()) {
        deleteToken();
        forgetToken();
        fail(Unreachable, reply.problem());
        return;
    }
    m_userId = userId;
    m_displayName = text(user, "displayname");
    if (m_displayName.isEmpty())
        m_displayName = text(user, "display-name");
    save();
    setBusy(false);
    emit accountChanged();
    emit loginFinished();
}

void NextcloudAccount::fail(Error error, const QString &detail)
{
    cancelLogin();
    setError(error, detail);
}

// As well as it goes: the user can also delete it in Nextcloud (Personal settings, Security,
// Devices & sessions)
void NextcloudAccount::deleteToken()
{
    if (!m_token.isEmpty() && m_server.isValid())
        m_client->deleteOcs(m_server, TokenPath, authorization(), [](const NextcloudReply &) {});
}

void NextcloudAccount::forgetToken()
{
    m_loginName.clear();
    m_token.clear();
    m_userId.clear();
    m_displayName.clear();
    save();
    emit accountChanged();
}

void NextcloudAccount::load()
{
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    settings.beginGroup(Group);
    m_server = ServerUrl::normalize(settings.value(QStringLiteral("server")).toString());
    m_loginName = settings.value(QStringLiteral("loginName")).toString();
    m_token = settings.value(QStringLiteral("appPassword")).toString();
    m_userId = settings.value(QStringLiteral("userId")).toString();
    m_displayName = settings.value(QStringLiteral("displayName")).toString();
}

// Only the user may read the file: it has the app password
void NextcloudAccount::save() const
{
    QDir().mkpath(QFileInfo(m_settingsFile).absolutePath());
    QFile file(m_settingsFile);
    if (!file.exists() && file.open(QIODevice::WriteOnly))
        file.close();
    QFile::setPermissions(m_settingsFile, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    {
        QSettings settings(m_settingsFile, QSettings::IniFormat);
        settings.beginGroup(Group);
        settings.setValue(QStringLiteral("server"), serverText());
        settings.setValue(QStringLiteral("loginName"), m_loginName);
        settings.setValue(QStringLiteral("appPassword"), m_token);
        settings.setValue(QStringLiteral("userId"), m_userId);
        settings.setValue(QStringLiteral("displayName"), m_displayName);
    }
}

void NextcloudAccount::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void NextcloudAccount::setError(Error error, const QString &detail)
{
    if (m_error == error && m_errorDetail == detail)
        return;
    m_error = error;
    m_errorDetail = detail;
    emit errorChanged();
}
