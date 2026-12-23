// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "NextcloudSync.h"
#include "NextcloudAccount.h"
#include "NextcloudClient.h"
#include "core/DavXml.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkConfigurationManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QUrl>

#include <algorithm>

namespace
{
    const QByteArray EtagQuery = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<d:propfind xmlns:d=\"DAV:\"><d:prop><d:getetag/></d:prop></d:propfind>");

    bool hasChanges(int state)
    {
        return state == NextcloudSync::Pending || state == NextcloudSync::Conflict || state == NextcloudSync::Uploading;
    }

    void removeCopy(const QString &path)
    {
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QFile::remove(path);
    }
}

NextcloudSync::NextcloudSync(NextcloudClient *client, NextcloudAccount *account, const QString &folder,
                             const QString &recordsFile, std::function<bool(const QString &)> keep, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_account(account)
    , m_folder(folder)
    , m_recordsFile(recordsFile)
    , m_keep(std::move(keep))
    , m_network(new QNetworkConfigurationManager(this))
{
    load();
    cleanUp();
    m_retry.setInterval(RetryMs);
    connect(&m_retry, &QTimer::timeout, this, &NextcloudSync::uploadAll);
    connect(m_network, &QNetworkConfigurationManager::onlineStateChanged, this, [this](bool online) {
        if (online)
            uploadAll();
    });
    connect(account, &NextcloudAccount::accountChanged, this, [this]() {
        if (m_account->loggedIn())
            uploadAll();
    });
    // What was left the last time
    QTimer::singleShot(0, this, &NextcloudSync::uploadAll);
}

QString NextcloudSync::accountKey() const
{
    return m_account->serverText() + QLatin1Char('\n') + m_account->userId();
}

QString NextcloudSync::davPath(const QString &remote) const
{
    return m_account->filesPath() + QString::fromLatin1(QUrl::toPercentEncoding(remote, "/"));
}

QStringList NextcloudSync::waiting() const
{
    QList<QPair<qint64, QString>> list;
    for (auto it = m_records.constBegin(); it != m_records.constEnd(); ++it)
        if (hasChanges(it->state) || (m_keep && m_keep(it.key())))
            list.append(qMakePair(it->changedAt, it.key()));
    std::sort(list.begin(), list.end());
    QStringList paths;
    for (const auto &entry : list)
        paths.append(entry.second);
    return paths;
}

void NextcloudSync::track(const QString &local, const QString &remote, const QByteArray &etag, bool writable)
{
    Record record;
    record.remote = remote;
    record.etag = NextcloudClient::quotedEtag(etag);
    record.account = accountKey();
    record.writable = writable;
    record.changedAt = QDateTime::currentMSecsSinceEpoch();
    m_records.insert(local, record);
    save();
    bump();
}

QString NextcloudSync::changedCopy(const QString &remote) const
{
    const QString account = accountKey();
    for (auto it = m_records.constBegin(); it != m_records.constEnd(); ++it)
        if (it->remote == remote && it->account == account && (hasChanges(it->state) || (m_keep && m_keep(it.key())))
                && QFile::exists(it.key()))
            return it.key();
    return QString();
}

int NextcloudSync::state(const QString &local) const
{
    return m_records.contains(local) ? m_records.value(local).state : NotNextcloud;
}

int NextcloudSync::problem(const QString &local) const
{
    return m_records.value(local).problem;
}

QString NextcloudSync::problemDetail(const QString &local) const
{
    return m_records.value(local).detail;
}

bool NextcloudSync::writable(const QString &local) const
{
    return m_records.contains(local) && m_records.value(local).writable;
}

QString NextcloudSync::remotePath(const QString &local) const
{
    return m_records.value(local).remote;
}

void NextcloudSync::saved(const QString &path)
{
    if (!m_records.contains(path)) {
        // A .docx beside a copy whose format the engine can't write: a new file beside that one
        const QFileInfo file(path);
        QString from;
        for (auto it = m_records.constBegin(); it != m_records.constEnd() && from.isEmpty(); ++it) {
            const QFileInfo copy(it.key());
            if (copy.absolutePath() == file.absolutePath() && copy.completeBaseName() == file.completeBaseName())
                from = it.key();
        }
        if (from.isEmpty())
            return;
        Record record = m_records.value(from);
        record.remote = record.remote.section(QLatin1Char('/'), 0, -2) + QLatin1Char('/') + file.fileName();
        record.etag.clear();
        record.writable = true;
        record.state = Pending;
        m_records.insert(path, record);
    }
    Record &record = m_records[path];
    record.changedAt = QDateTime::currentMSecsSinceEpoch();
    if (record.state != Conflict && !m_uploads.value(path))
        record.state = Pending;
    save();
    if (record.state == Conflict) {
        // The choice is still the user's; the new changes go with it
        bump();
        return;
    }
    upload(path);
}

void NextcloudSync::upload(const QString &local)
{
    if (!m_records.contains(local))
        return;
    const Record &record = m_records.value(local);
    if (record.state == Conflict || record.state == Synced || record.state == Outdated)
        return;
    start(local, record.etag.isEmpty() ? NextcloudClient::IfNew : NextcloudClient::IfUnchanged);
}

void NextcloudSync::uploadAll()
{
    for (const QString &local : m_records.keys())
        if (m_records.value(local).state == Pending)
            upload(local);
}

void NextcloudSync::start(const QString &local, int condition)
{
    // Another saving while one is uploaded: after it, on top of the version it makes. An upload
    // that is aborted may still have arrived, and the next one would then be a false conflict
    if (m_uploads.value(local)) {
        m_again.insert(local, condition);
        return;
    }
    const Record record = m_records.value(local);
    if (!m_account->loggedIn() || record.account != accountKey()) {
        setState(local, Pending, LoggedOut);
        return;
    }
    if (!QFile::exists(local)) {
        setState(local, Pending, Failed, QStringLiteral("no copy"));
        return;
    }
    setState(local, Uploading);
    const QString remote = record.remote;
    const int id = ++m_uploadId;
    m_uploadIds.insert(local, id);
    QNetworkReply *reply = m_client->upload(m_account->server(), davPath(remote), m_account->authorization(), local,
                                            NextcloudClient::Condition(condition), record.etag, nullptr,
                                            [this, local, remote, id](const NextcloudReply &answer) {
                                                if (m_uploadIds.value(local) == id)
                                                    onUploaded(local, remote, answer);
                                            });
    m_uploads.insert(local, reply);
}

void NextcloudSync::onUploaded(const QString &local, const QString &remote, const NextcloudReply &reply)
{
    m_uploads.remove(local);
    m_uploadIds.remove(local);
    const bool again = m_again.contains(local);
    const int condition = m_again.take(local);
    if (!m_records.contains(local) || m_records.value(local).remote != remote)
        return;
    if (reply.ok()) {
        Record &record = m_records[local];
        record.etag = reply.etag;
        record.state = Synced;
        record.problem = NoProblem;
        record.detail.clear();
        save();
        bump();
        emit uploaded(local, remote.section(QLatin1Char('/'), -1));
        // The server didn't say which version it is now: asked, or the next upload would conflict
        if (reply.etag.isEmpty())
            check(local);
        if (again) {
            m_records[local].state = Pending;
            start(local, condition == NextcloudClient::Always ? NextcloudClient::IfUnchanged : condition);
        }
        return;
    }
    switch (reply.status) {
    case 412:
        setState(local, Conflict);
        emit conflict(local);
        return;
    case 401:
        m_account->reject();
        setState(local, Pending, LoggedOut);
        return;
    case 403: setState(local, Pending, NotAllowed); break;
    case 423: setState(local, Pending, Locked); break;
    case 507: setState(local, Pending, NoSpaceOnServer); break;
    case 0: setState(local, Pending, Offline, reply.problem()); break;
    default: setState(local, Pending, Failed, reply.problem()); break;
    }
    if (again)
        start(local, condition);
}

void NextcloudSync::check(const QString &local)
{
    if (!m_records.contains(local) || !m_account->loggedIn() || m_records.value(local).account != accountKey())
        return;
    const Record &record = m_records.value(local);
    if (record.state != Synced && record.state != Outdated)
        return;
    const QByteArray etag = record.etag;
    m_client->propfind(m_account->server(), davPath(record.remote), m_account->authorization(), 0, EtagQuery,
                       [this, local, etag](const NextcloudReply &reply) { onChecked(local, etag, reply); });
}

void NextcloudSync::onChecked(const QString &local, const QByteArray &etag, const NextcloudReply &reply)
{
    if (!m_records.contains(local) || !reply.ok())
        return;
    Record &record = m_records[local];
    // Something happened meanwhile: that counts
    if (record.etag != etag || (record.state != Synced && record.state != Outdated))
        return;
    const QList<DavResource> resources = DavXml::resources(reply.body);
    if (resources.isEmpty())
        return;
    const QByteArray now = NextcloudClient::quotedEtag(resources.first().texts.value(QStringLiteral("getetag")).toUtf8());
    if (now.isEmpty())
        return;
    if (record.etag.isEmpty()) {
        // After an upload whose answer didn't name the version
        record.etag = now;
        save();
        return;
    }
    const State state = now == record.etag ? Synced : Outdated;
    if (state != record.state)
        setState(local, state);
}

QString NextcloudSync::conflictName(const QString &name, const QDateTime &time)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    const QString stamp = QStringLiteral(" (conflict %1)").arg(time.toString(QStringLiteral("yyyy-MM-dd hh.mm")));
    return dot > 0 ? name.left(dot) + stamp + name.mid(dot) : name + stamp;
}

QString NextcloudSync::conflictNameNow(const QString &name) const
{
    return conflictName(name, QDateTime::currentDateTime());
}

void NextcloudSync::keepBoth(const QString &local)
{
    if (!m_records.contains(local))
        return;
    Record &record = m_records[local];
    const QString folder = record.remote.section(QLatin1Char('/'), 0, -2);
    record.remote = folder + QLatin1Char('/') + conflictName(record.remote.section(QLatin1Char('/'), -1),
                                                              QDateTime::currentDateTime());
    record.etag.clear();
    record.state = Pending;
    save();
    start(local, NextcloudClient::IfNew);
}

void NextcloudSync::replace(const QString &local)
{
    if (!m_records.contains(local))
        return;
    m_records[local].state = Pending;
    start(local, NextcloudClient::Always);
}

void NextcloudSync::discard(const QString &local)
{
    if (!m_records.contains(local))
        return;
    m_uploadIds.remove(local);
    m_again.remove(local);
    if (QNetworkReply *reply = m_uploads.take(local))
        reply->abort();
    m_records.remove(local);
    removeCopy(local);
    save();
    bump();
}

void NextcloudSync::setState(const QString &local, State state, Problem problem, const QString &detail)
{
    if (!m_records.contains(local))
        return;
    Record &record = m_records[local];
    record.state = state;
    record.problem = problem;
    record.detail = detail;
    save();
    bump();
}

void NextcloudSync::bump()
{
    ++m_revision;
    bool retry = false;
    for (const Record &record : m_records)
        retry = retry || record.state == Pending;
    if (retry && !m_retry.isActive())
        m_retry.start();
    else if (!retry)
        m_retry.stop();
    emit changed();
}

void NextcloudSync::load()
{
    QFile file(m_recordsFile);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
        const QJsonObject object = it.value().toObject();
        Record record;
        record.remote = object.value(QStringLiteral("remote")).toString();
        record.etag = object.value(QStringLiteral("etag")).toString().toUtf8();
        record.account = object.value(QStringLiteral("account")).toString();
        record.writable = object.value(QStringLiteral("writable")).toBool(true);
        record.changedAt = qint64(object.value(QStringLiteral("changedAt")).toDouble());
        const int state = object.value(QStringLiteral("state")).toInt(Synced);
        record.state = state == Conflict ? Conflict : hasChanges(state) ? Pending : Synced;
        if (!record.remote.startsWith(QLatin1Char('/')))
            continue;
        m_records.insert(it.key(), record);
    }
}

void NextcloudSync::save() const
{
    QJsonObject all;
    for (auto it = m_records.constBegin(); it != m_records.constEnd(); ++it) {
        QJsonObject object;
        object.insert(QStringLiteral("remote"), it->remote);
        object.insert(QStringLiteral("etag"), QString::fromUtf8(it->etag));
        object.insert(QStringLiteral("account"), it->account);
        object.insert(QStringLiteral("writable"), it->writable);
        object.insert(QStringLiteral("changedAt"), double(it->changedAt));
        object.insert(QStringLiteral("state"), int(it->state));
        all.insert(it.key(), object);
    }
    QDir().mkpath(QFileInfo(m_recordsFile).absolutePath());
    QSaveFile file(m_recordsFile);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(all).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

// Copies without changes go; so do files nothing knows about
void NextcloudSync::cleanUp()
{
    bool dropped = false;
    for (const QString &local : m_records.keys()) {
        const Record record = m_records.value(local);
        const bool keep = hasChanges(record.state) || (m_keep && m_keep(local));
        if (!keep || !QFile::exists(local)) {
            if (QFile::exists(local))
                removeCopy(local);
            m_records.remove(local);
            dropped = true;
        }
    }
    QDirIterator files(m_folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString path = files.next();
        if (!m_records.contains(path) && !(m_keep && m_keep(path)))
            removeCopy(path);
    }
    if (dropped)
        save();
}
