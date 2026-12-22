// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// One folder of the user's files in Nextcloud (WebDAV), folders first, and a file of it fetched
// to open. The list stays until the next folder has been read, so a failure leaves the user where
// they were. Hidden files are left out. Fetched files are copies in the cache, opened read-only,
// and removed when the app starts again. Partly from FjordTalk (the same author), where it is
// Apache-2.0. QML: "nextcloudFiles".

#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QPointer>
#include <QVector>

class NextcloudAccount;
class NextcloudClient;
class QNetworkReply;
struct DavResource;
struct NextcloudReply;

class NextcloudFiles : public QAbstractListModel
{
    Q_OBJECT
    // The folder shown, e.g. "/Projects/2026"; "/" is the top
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // A file being fetched: its name, and how much of it is there (0 to 1; -1 not known)
    Q_PROPERTY(QString fetching READ fetching NOTIFY fetchingChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)

public:
    // The texts are QML's
    enum Error {
        NoError,
        ReadFailed, // a folder; errorDetail says why
        FetchFailed, // a file
        NoSpace // for the copy
    };
    Q_ENUM(Error)

    enum Roles {
        NameRole = Qt::UserRole + 1,
        PathRole,
        FolderRole,
        KindRole, // as DocumentIcon's: text, spreadsheet, presentation, pdf, pages; folder; "" for others
        SizeRole,
        ModifiedRole
    };

    NextcloudFiles(NextcloudClient *client, NextcloudAccount *account, const QString &cacheFolder,
                   QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString path() const { return m_path; }
    bool busy() const { return m_busy; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    QString fetching() const { return m_fetching; }
    qreal progress() const { return m_progress; }

    Q_INVOKABLE void open(const QString &path);
    Q_INVOKABLE void openParent();
    Q_INVOKABLE void reload();
    // A file of the server (path from the top), into the cache; fetched() follows
    Q_INVOKABLE void fetch(const QString &path);
    Q_INVOKABLE void cancelFetch();
    // Back to an empty list at the top (another login, or none)
    Q_INVOKABLE void clear();

    // Where a copy of that file goes: below the cache folder, as on the server
    QString copyPath(const QString &path) const;
    // The kind of a file by its name, as KindRole
    static QString kindOf(const QString &name);

signals:
    void pathChanged();
    void busyChanged();
    void errorChanged();
    void countChanged();
    void fetchingChanged();
    void progressChanged();
    void fetched(const QString &file, const QString &name);

private:
    struct Entry
    {
        QString name;
        QString kind;
        double size = 0;
        QDateTime modified;
        bool folder = false;
    };

    static Entry entryFrom(const DavResource &resource);
    QString childPath(const QString &name) const;
    QString davPath(const QString &path) const;
    void onFolder(const NextcloudReply &reply, const QString &path);
    void onFetched(const NextcloudReply &reply, const QString &file, const QString &name);
    void show(const QString &path, const QVector<Entry> &entries);
    void setBusy(bool busy);
    void setError(Error error, const QString &detail = QString());
    void setFetching(const QString &name);

    NextcloudClient *m_client;
    NextcloudAccount *m_account;
    const QString m_cacheFolder;
    QVector<Entry> m_entries;
    QString m_path;
    Error m_error = NoError;
    QString m_errorDetail;
    QString m_fetching;
    qreal m_progress = -1;
    QPointer<QNetworkReply> m_download;
    int m_request = 0; // replies for an earlier folder are ignored
    int m_fetch = 0; // and for an earlier file
    bool m_busy = false;
};
