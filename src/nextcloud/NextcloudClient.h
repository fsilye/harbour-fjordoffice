// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The only place that talks HTTP to Nextcloud: the login flow (forms), WebDAV (PROPFIND, GET and
// PUT of a file) and the OCS API (JSON). It keeps nothing: the server and the Authorization header come
// with each call. Cookies are off, so that only that header counts, and redirects aren't followed.
// From FjordTalk (the same author), where it is Apache-2.0.

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

struct NextcloudReply
{
    int status = 0; // 0: no answer
    QByteArray body;
    QString errorText;
    // The file's version on the server after a GET or PUT (OC-ETag, else ETag), in quotes; empty
    // if the server didn't say
    QByteArray etag;

    bool ok() const { return status >= 200 && status < 300; }
    // What went wrong, for the user
    QString problem() const;
    // "data" of an OCS reply
    QJsonObject ocsData() const;
};

class NextcloudClient : public QObject
{
    Q_OBJECT

public:
    using Handler = std::function<void(const NextcloudReply &)>;
    using Progress = std::function<void(qint64 received, qint64 total)>;
    using Form = QList<QPair<QString, QString>>;

    // When an upload may replace what is on the server
    enum Condition {
        IfUnchanged, // only the version named (If-Match): someone else's changes are never lost
        IfNew, // only where there is no file yet (If-None-Match: *)
        Always // the user chose to replace it
    };

    // An ETag as the headers want it: in quotes
    static QByteArray quotedEtag(const QByteArray &etag);

    explicit NextcloudClient(QObject *parent = nullptr);

    // Paths start at the server's root, e.g. "/remote.php/dav/"
    void postForm(const QUrl &server, const QString &path, const Form &form, Handler handler);
    void propfind(const QUrl &server, const QString &path, const QByteArray &authorization, int depth,
                  const QByteArray &xml, Handler handler);
    void getOcs(const QUrl &server, const QString &path, const QByteArray &authorization, Handler handler);
    void deleteOcs(const QUrl &server, const QString &path, const QByteArray &authorization, Handler handler);
    // Into file, which is there only when all of it came (the reply's body stays empty). Returns
    // the reply, to abort it
    QNetworkReply *download(const QUrl &server, const QString &path, const QByteArray &authorization,
                            const QString &file, Progress progress, Handler handler);
    // The file to path. With IfUnchanged, etag is the version it replaces; a 412 says the server
    // has another (or, with IfNew, that there is a file). Returns the reply, to abort it
    QNetworkReply *upload(const QUrl &server, const QString &path, const QByteArray &authorization,
                          const QString &file, Condition condition, const QByteArray &etag, Progress progress,
                          Handler handler);

private:
    QNetworkRequest request(const QUrl &server, const QString &path, const QByteArray &authorization) const;
    QNetworkRequest ocsRequest(const QUrl &server, const QString &path, const QByteArray &authorization) const;
    void track(QNetworkReply *reply, Handler handler, int timeoutMs);

    QNetworkAccessManager *m_network;
};
