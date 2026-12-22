// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The user's login to one Nextcloud server, made in the web browser as Nextcloud's own apps do it
// (Login Flow v2). The user gives only the address: login() asks the server for a login page
// (browserRequested), where the user logs in as usual, single sign-on included. Meanwhile the
// server is asked every PollMs whether that is done; it then gives a login name and an app
// password made for FjordOffice. FjordOffice never sees the user's own password.
//
// The app password is kept in the settings file until logout(), which also deletes it on the
// server. From FjordTalk (the same author), where it is Apache-2.0. QML: "nextcloud".

#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QUrl>

class NextcloudClient;
struct NextcloudReply;

class NextcloudAccount : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY accountChanged)
    // A login is under way, in the browser or with the server
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged) // the server's or the network's words
    Q_PROPERTY(QString server READ serverText NOTIFY accountChanged)
    Q_PROPERTY(QString host READ host NOTIFY accountChanged)
    Q_PROPERTY(QString userId READ userId NOTIFY accountChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY accountChanged)

public:
    // The texts are QML's
    enum Error {
        NoError,
        BadAddress, // not an https address
        Unreachable, // errorDetail says why
        NotNextcloud, // no login flow there
        TimedOut, // not done in the browser in time
        Refused, // the server gave no app password
        Expired // the server no longer takes the app password
    };
    Q_ENUM(Error)

    static constexpr int PollMs = 2000;
    static constexpr int LoginMinutes = 20; // as long as Nextcloud waits

    NextcloudAccount(NextcloudClient *client, const QString &settingsFile, QObject *parent = nullptr);

    bool loggedIn() const { return !m_token.isEmpty() && !m_userId.isEmpty(); }
    bool busy() const { return m_busy; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    QUrl server() const { return m_server; }
    QString serverText() const { return m_server.toString(); }
    QString host() const { return m_server.host(); }
    QString userId() const { return m_userId; }
    QString displayName() const { return m_displayName.isEmpty() ? m_userId : m_displayName; }
    // The Authorization header for requests to the server
    QByteArray authorization() const;
    // WebDAV: the user's files, without a "/" at the end
    QString filesPath() const;

    Q_INVOKABLE void login(const QString &server);
    Q_INVOKABLE void cancelLogin();
    Q_INVOKABLE void logout();
    // The server no longer takes the app password
    void reject();

signals:
    void busyChanged();
    void errorChanged();
    void accountChanged();
    void browserRequested(const QString &url);
    void loginFinished();
    void loggedOut();

private:
    void load();
    void save() const;
    void onLoginPage(const NextcloudReply &reply);
    void poll();
    void onPoll(const NextcloudReply &reply);
    void onUser(const NextcloudReply &reply);
    void fail(Error error, const QString &detail = QString());
    void deleteToken();
    void forgetToken();
    void setBusy(bool busy);
    void setError(Error error, const QString &detail = QString());

    NextcloudClient *m_client;
    const QString m_settingsFile;
    QUrl m_server;
    QUrl m_pollServer; // where the server said to ask
    QString m_loginName; // may differ from the user id
    QString m_token;
    QString m_userId;
    QString m_displayName;
    QString m_pollToken;
    QDateTime m_pollUntil;
    QTimer m_pollTimer;
    Error m_error = NoError;
    QString m_errorDetail;
    int m_request = 0; // replies to an earlier login are ignored
    bool m_busy = false;
};
