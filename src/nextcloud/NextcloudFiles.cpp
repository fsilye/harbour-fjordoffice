// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "NextcloudFiles.h"
#include "NextcloudAccount.h"
#include "NextcloudClient.h"
#include "NextcloudSync.h"
#include "core/DavXml.h"
#include "core/DocumentInfo.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QStorageInfo>

#include <algorithm>

namespace
{
    const QString Top = QStringLiteral("/");

    const QByteArray FolderQuery = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<d:propfind xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\">"
        "<d:prop><d:resourcetype/><d:getcontenttype/><d:getlastmodified/><d:getcontentlength/>"
        "<d:getetag/><oc:size/><oc:permissions/></d:prop></d:propfind>");

    // "Wed, 20 Jul 2022 05:12:23 GMT"
    QDateTime httpDate(const QString &text)
    {
        QDateTime date = QLocale::c().toDateTime(text, QStringLiteral("ddd, dd MMM yyyy hh:mm:ss 'GMT'"));
        date.setTimeSpec(Qt::UTC);
        return date;
    }

    QString decoded(const QString &href)
    {
        QString path = QUrl::fromPercentEncoding(href.toUtf8());
        while (path.endsWith(QLatin1Char('/')))
            path.chop(1);
        return path;
    }

    // No ".." or empty parts: a path below the top, as the user chose it
    bool isPlainPath(const QString &path)
    {
        if (!path.startsWith(QLatin1Char('/')))
            return false;
        if (path == Top)
            return true;
        for (const QString &part : path.mid(1).split(QLatin1Char('/')))
            if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String(".."))
                return false;
        return true;
    }
}

NextcloudFiles::NextcloudFiles(NextcloudClient *client, NextcloudAccount *account, const QString &folder,
                               NextcloudSync *sync, QObject *parent)
    : QAbstractListModel(parent)
    , m_client(client)
    , m_account(account)
    , m_sync(sync)
    , m_cacheFolder(folder)
    , m_path(Top)
{
    // Copies from before, nothing has them open now; with sync, it decides which may go
    if (!m_sync)
        QDir(m_cacheFolder).removeRecursively();
    connect(account, &NextcloudAccount::loggedOut, this, &NextcloudFiles::clear);
}

int NextcloudFiles::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant NextcloudFiles::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size())
        return QVariant();
    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case NameRole: return entry.name;
    case PathRole: return childPath(entry.name);
    case FolderRole: return entry.folder;
    case KindRole: return entry.kind;
    case SizeRole: return entry.size;
    case ModifiedRole: return entry.modified;
    default: return QVariant();
    }
}

QHash<int, QByteArray> NextcloudFiles::roleNames() const
{
    return {{NameRole, "name"}, {PathRole, "path"}, {FolderRole, "folder"},
            {KindRole, "kind"}, {SizeRole, "size"}, {ModifiedRole, "modified"}};
}

QString NextcloudFiles::kindOf(const QString &name)
{
    return DocumentInfo::kindName(name);
}

QString NextcloudFiles::davPath(const QString &path) const
{
    return m_account->filesPath() + QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
}

void NextcloudFiles::open(const QString &path)
{
    if (!m_account->loggedIn() || !isPlainPath(path))
        return;
    setBusy(true);
    setError(NoError);
    const int request = ++m_request;
    m_client->propfind(m_account->server(), davPath(path), m_account->authorization(), 1, FolderQuery,
                       [this, request, path](const NextcloudReply &reply) {
                           if (request == m_request)
                               onFolder(reply, path);
                       });
}

void NextcloudFiles::openParent()
{
    const QString parent = m_path.section(QLatin1Char('/'), 0, -2);
    open(parent.isEmpty() ? Top : parent);
}

void NextcloudFiles::reload()
{
    open(m_path);
}

void NextcloudFiles::clear()
{
    ++m_request;
    cancelFetch();
    setBusy(false);
    setError(NoError);
    show(Top, QVector<Entry>());
}

// The reply has the folder itself too
void NextcloudFiles::onFolder(const NextcloudReply &reply, const QString &path)
{
    setBusy(false);
    if (reply.status == 401) {
        m_account->reject(); // which tells the user
        return;
    }
    if (!reply.ok()) {
        setError(ReadFailed, reply.problem());
        return;
    }
    const QString self = decoded(davPath(path));
    QVector<Entry> entries;
    for (const DavResource &resource : DavXml::resources(reply.body)) {
        if (decoded(resource.href).endsWith(self))
            continue;
        const Entry entry = entryFrom(resource);
        if (!entry.name.isEmpty() && !entry.name.startsWith(QLatin1Char('.')))
            entries.append(entry);
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.folder != b.folder ? a.folder : a.name.localeAwareCompare(b.name) < 0;
    });
    show(path, entries);
}

NextcloudFiles::Entry NextcloudFiles::entryFrom(const DavResource &resource)
{
    Entry entry;
    entry.name = decoded(resource.href).section(QLatin1Char('/'), -1);
    entry.folder = resource.types.contains(QStringLiteral("collection"));
    entry.kind = entry.folder ? QStringLiteral("folder") : kindOf(entry.name);
    const QString length = resource.texts.value(QStringLiteral("getcontentlength"));
    entry.size = (length.isEmpty() ? resource.texts.value(QStringLiteral("size")) : length).toDouble();
    entry.modified = httpDate(resource.texts.value(QStringLiteral("getlastmodified")));
    entry.etag = NextcloudClient::quotedEtag(resource.texts.value(QStringLiteral("getetag")).toUtf8());
    entry.permissions = resource.texts.value(QStringLiteral("permissions"));
    return entry;
}

NextcloudFiles::Entry NextcloudFiles::entryAt(const QString &path) const
{
    const QString name = path.section(QLatin1Char('/'), -1);
    for (const Entry &entry : m_entries)
        if (entry.name == name && childPath(name) == path)
            return entry;
    return Entry();
}

QString NextcloudFiles::childPath(const QString &name) const
{
    return (m_path == Top ? QString() : m_path) + QLatin1Char('/') + name;
}

QString NextcloudFiles::copyPath(const QString &path) const
{
    return m_cacheFolder + path;
}

void NextcloudFiles::fetch(const QString &path)
{
    cancelFetch();
    const QString name = path.section(QLatin1Char('/'), -1);
    if (!m_account->loggedIn() || !isPlainPath(path) || path == Top || kindOf(name).isEmpty())
        return;
    // Changes not in Nextcloud yet are never replaced by a download
    if (m_sync) {
        const QString changed = m_sync->changedCopy(path);
        if (!changed.isEmpty()) {
            setError(NoError);
            emit fetched(changed, name);
            return;
        }
    }
    const QString file = copyPath(path);
    const Entry entry = entryAt(path);
    QDir().mkpath(QFileInfo(file).absolutePath());
    // An earlier copy is read-only, which the new one could not replace
    if (QFile::exists(file))
        QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    setError(NoError);
    setFetching(name);
    const int fetch = ++m_fetch;
    m_download = m_client->download(m_account->server(), davPath(path), m_account->authorization(), file,
        [this, fetch](qint64 received, qint64 total) {
            if (fetch != m_fetch)
                return;
            m_progress = total > 0 ? qreal(received) / total : -1;
            emit progressChanged();
        },
        [this, fetch, file, path, entry](const NextcloudReply &reply) {
            if (fetch == m_fetch)
                onFetched(reply, file, path, entry);
        });
}

void NextcloudFiles::cancelFetch()
{
    ++m_fetch;
    if (m_download)
        m_download->abort();
    m_download = nullptr;
    setFetching(QString());
}

void NextcloudFiles::onFetched(const NextcloudReply &reply, const QString &file, const QString &path, const Entry &entry)
{
    const QString name = path.section(QLatin1Char('/'), -1);
    m_download = nullptr;
    setFetching(QString());
    if (reply.status == 401) {
        m_account->reject();
        return;
    }
    if (!reply.ok()) {
        const QStorageInfo storage(QFileInfo(file).absolutePath());
        if (reply.status == 0 && storage.isValid() && storage.bytesAvailable() < 1024 * 1024)
            setError(NoSpace);
        else
            setError(FetchFailed, reply.problem());
        return;
    }
    // Without sync it is only read; with it, changed where the server allows that. Nextcloud
    // says so with a W among the permissions; a server that gives none is taken at its word
    // A file fetched again from elsewhere than its folder's list keeps what was known of it
    bool writable = m_sync && (entry.permissions.isEmpty() || entry.permissions.contains(QLatin1Char('W')));
    if (m_sync && entry.name.isEmpty() && m_sync->isCopy(file))
        writable = m_sync->writable(file);
    QFile::setPermissions(file, writable ? QFileDevice::ReadOwner | QFileDevice::WriteOwner : QFileDevice::ReadOwner);
    if (m_sync)
        m_sync->track(file, path, reply.etag.isEmpty() ? entry.etag : reply.etag, writable);
    emit fetched(file, name);
}

void NextcloudFiles::show(const QString &path, const QVector<Entry> &entries)
{
    beginResetModel();
    m_path = path;
    m_entries = entries;
    endResetModel();
    emit pathChanged();
    emit countChanged();
}

void NextcloudFiles::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void NextcloudFiles::setError(Error error, const QString &detail)
{
    if (m_error == error && m_errorDetail == detail)
        return;
    m_error = error;
    m_errorDetail = detail;
    emit errorChanged();
}

void NextcloudFiles::setFetching(const QString &name)
{
    m_progress = -1;
    emit progressChanged();
    if (m_fetching == name)
        return;
    m_fetching = name;
    emit fetchingChanged();
}
