// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "NextcloudClient.h"
#include "core/ServerUrl.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSaveFile>
#include <QTimer>

#include <memory>

namespace
{
    const int RequestTimeoutMs = 30000;
    // A download or upload: as long as data keeps moving
    const int QuietTimeoutMs = 60000;
    const QString FormType = QStringLiteral("application/x-www-form-urlencoded");

    // QUrlQuery leaves "+" as it is, which a form reads as a space
    QByteArray encodeForm(const NextcloudClient::Form &form)
    {
        QByteArray body;
        for (const QPair<QString, QString> &field : form) {
            if (!body.isEmpty())
                body += '&';
            body += QUrl::toPercentEncoding(field.first) + '=' + QUrl::toPercentEncoding(field.second);
        }
        return body;
    }

    QByteArray etagOf(const QNetworkReply *reply)
    {
        const QByteArray etag = reply->hasRawHeader("OC-ETag") ? reply->rawHeader("OC-ETag") : reply->rawHeader("ETag");
        return NextcloudClient::quotedEtag(etag);
    }
}

QByteArray NextcloudClient::quotedEtag(const QByteArray &etag)
{
    QByteArray text = etag.trimmed();
    if (text.startsWith("W/"))
        text = text.mid(2);
    if (text.isEmpty())
        return QByteArray();
    if (!text.startsWith('"'))
        text = '"' + text + '"';
    return text;
}

QString NextcloudReply::problem() const
{
    return errorText.isEmpty() ? QString::number(status) : errorText;
}

QJsonObject NextcloudReply::ocsData() const
{
    return QJsonDocument::fromJson(body).object().value(QStringLiteral("ocs")).toObject()
            .value(QStringLiteral("data")).toObject();
}

NextcloudClient::NextcloudClient(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
}

void NextcloudClient::postForm(const QUrl &server, const QString &path, const Form &form, Handler handler)
{
    QNetworkRequest post = request(server, path, QByteArray());
    post.setHeader(QNetworkRequest::ContentTypeHeader, FormType);
    post.setRawHeader("Accept", "application/json");
    track(m_network->post(post, encodeForm(form)), std::move(handler), RequestTimeoutMs);
}

void NextcloudClient::propfind(const QUrl &server, const QString &path, const QByteArray &authorization, int depth,
                               const QByteArray &xml, Handler handler)
{
    QNetworkRequest find = request(server, path, authorization);
    find.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml; charset=utf-8"));
    find.setRawHeader("Depth", QByteArray::number(depth));
    auto *body = new QBuffer; // Qt 5.6 takes only a device here
    body->setData(xml);
    body->open(QIODevice::ReadOnly);
    QNetworkReply *reply = m_network->sendCustomRequest(find, "PROPFIND", body);
    body->setParent(reply);
    track(reply, std::move(handler), RequestTimeoutMs);
}

void NextcloudClient::getOcs(const QUrl &server, const QString &path, const QByteArray &authorization, Handler handler)
{
    track(m_network->get(ocsRequest(server, path, authorization)), std::move(handler), RequestTimeoutMs);
}

void NextcloudClient::deleteOcs(const QUrl &server, const QString &path, const QByteArray &authorization, Handler handler)
{
    track(m_network->deleteResource(ocsRequest(server, path, authorization)), std::move(handler), RequestTimeoutMs);
}

QNetworkReply *NextcloudClient::download(const QUrl &server, const QString &path, const QByteArray &authorization,
                                         const QString &file, Progress progress, Handler handler)
{
    QNetworkReply *reply = m_network->get(request(server, path, authorization));
    auto saved = std::make_shared<QSaveFile>(file);
    auto quiet = new QTimer(reply);
    quiet->setSingleShot(true);
    quiet->setInterval(QuietTimeoutMs);
    connect(quiet, &QTimer::timeout, reply, &QNetworkReply::abort);
    quiet->start();
    connect(reply, &QNetworkReply::readyRead, reply, [reply, saved, quiet]() {
        quiet->start();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status < 200 || status >= 300)
            return; // its body is an error page, read at the end
        if (!saved->isOpen() && !saved->open(QIODevice::WriteOnly)) {
            reply->abort();
            return;
        }
        if (saved->write(reply->readAll()) < 0)
            reply->abort();
    });
    connect(reply, &QNetworkReply::downloadProgress, reply, [progress](qint64 received, qint64 total) {
        if (progress)
            progress(received, total);
    });
    connect(reply, &QNetworkReply::finished, this, [reply, saved, handler]() {
        reply->deleteLater();
        NextcloudReply result;
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.etag = etagOf(reply);
        if (reply->error() != QNetworkReply::NoError)
            result.errorText = reply->errorString();
        if (result.ok() && result.errorText.isEmpty()) {
            // An empty file has no readyRead
            if ((!saved->isOpen() && !saved->open(QIODevice::WriteOnly)) || saved->write(reply->readAll()) < 0
                    || !saved->commit()) {
                result.status = 0;
                result.errorText = saved->errorString();
            }
        } else {
            if (reply->isOpen())
                result.body = reply->readAll();
            saved->cancelWriting();
            if (saved->isOpen())
                saved->commit(); // cancelled: removes what was written
            if (result.ok())
                result.status = 0; // aborted
        }
        handler(result);
    });
    return reply;
}

QNetworkReply *NextcloudClient::upload(const QUrl &server, const QString &path, const QByteArray &authorization,
                                       const QString &file, Condition condition, const QByteArray &etag,
                                       Progress progress, Handler handler)
{
    auto *body = new QFile(file);
    if (!body->open(QIODevice::ReadOnly)) {
        NextcloudReply result;
        result.errorText = body->errorString();
        delete body;
        // Not at once: the caller may not be ready for the answer
        QTimer::singleShot(0, this, [handler, result]() { handler(result); });
        return nullptr;
    }
    QNetworkRequest put = request(server, path, authorization);
    put.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    put.setHeader(QNetworkRequest::ContentLengthHeader, body->size());
    if (condition == IfUnchanged)
        put.setRawHeader("If-Match", quotedEtag(etag));
    else if (condition == IfNew)
        put.setRawHeader("If-None-Match", "*");
    QNetworkReply *reply = m_network->put(put, body);
    body->setParent(reply);
    auto quiet = new QTimer(reply);
    quiet->setSingleShot(true);
    quiet->setInterval(QuietTimeoutMs);
    connect(quiet, &QTimer::timeout, reply, &QNetworkReply::abort);
    quiet->start();
    connect(reply, &QNetworkReply::uploadProgress, reply, [progress, quiet](qint64 sent, qint64 total) {
        quiet->start();
        if (progress)
            progress(sent, total);
    });
    connect(reply, &QNetworkReply::finished, this, [reply, handler]() {
        reply->deleteLater();
        NextcloudReply result;
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.etag = etagOf(reply);
        result.body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError)
            result.errorText = reply->errorString();
        handler(result);
    });
    return reply;
}

QNetworkRequest NextcloudClient::ocsRequest(const QUrl &server, const QString &path, const QByteArray &authorization) const
{
    QNetworkRequest ocs = request(server, path, authorization);
    ocs.setRawHeader("Accept", "application/json");
    ocs.setRawHeader("OCS-APIRequest", "true");
    return ocs;
}

QNetworkRequest NextcloudClient::request(const QUrl &server, const QString &path, const QByteArray &authorization) const
{
    QNetworkRequest request(ServerUrl::endpoint(server, path));
    request.setRawHeader("User-Agent", QStringLiteral("FjordOffice/%1 (Sailfish OS)")
                                               .arg(QCoreApplication::applicationVersion()).toUtf8());
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    if (!authorization.isEmpty())
        request.setRawHeader("Authorization", authorization);
    return request;
}

void NextcloudClient::track(QNetworkReply *reply, Handler handler, int timeoutMs)
{
    QTimer::singleShot(timeoutMs, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [reply, handler]() {
        reply->deleteLater();
        NextcloudReply result;
        result.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.etag = etagOf(reply);
        result.body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError)
            result.errorText = reply->errorString();
        handler(result);
    });
}
