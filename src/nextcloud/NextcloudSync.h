// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Documents from Nextcloud that are edited on the phone, and saved back (stage 29). A fetched file
// is a copy in the app's data folder; each time the document is saved there, the copy is uploaded
// on top of the version that was fetched, and only that one (If-Match with its ETag). If someone
// changed the file in Nextcloud in the meantime, the server refuses, and the user chooses: their
// version as a new file beside it, replace the one in Nextcloud, or take that one. A file changed
// elsewhere is never overwritten without the user saying so.
//
// Copies with changes that aren't in Nextcloud yet (no network, a conflict) stay, also when the
// app is closed, and are uploaded again when the app starts, when the network comes back and every
// few minutes; the start page lists them. The others are removed when the app starts.
// QML: "nextcloudSync".

#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

#include <functional>

class NextcloudAccount;
class NextcloudClient;
class QNetworkConfigurationManager;
class QNetworkReply;
struct NextcloudReply;

class NextcloudSync : public QObject
{
    Q_OBJECT
    // Changes whenever a copy's state does: QML reads state() and the rest again
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // The copies with changes that aren't in Nextcloud yet, the oldest first
    Q_PROPERTY(QStringList waiting READ waiting NOTIFY changed)

public:
    enum State {
        NotNextcloud, // not a copy from Nextcloud
        Synced, // as in Nextcloud
        Uploading,
        Pending, // changes not uploaded; problem() says why
        Conflict, // changed in Nextcloud too: the user has to choose
        Outdated // unchanged here, but there is a newer version in Nextcloud
    };
    Q_ENUM(State)

    // The texts are QML's
    enum Problem {
        NoProblem,
        Offline, // or the server didn't answer; detail says why
        LoggedOut, // or logged in to another account
        NoSpaceOnServer, // 507
        Locked, // 423: someone has it open in an editor that locks it
        NotAllowed, // 403: no permission to write there
        Failed // detail: the status or the network's words
    };
    Q_ENUM(Problem)

    static constexpr int RetryMs = 3 * 60 * 1000;

    // folder: where the copies go; recordsFile: what is known about them (JSON). keep: whether a
    // copy has to stay for another reason (unsaved work kept by Recovery)
    NextcloudSync(NextcloudClient *client, NextcloudAccount *account, const QString &folder,
                  const QString &recordsFile, std::function<bool(const QString &)> keep,
                  QObject *parent = nullptr);

    int revision() const { return m_revision; }
    QStringList waiting() const;
    QString folder() const { return m_folder; }

    // A file has been fetched to local: the version etag of remote (a path from the top of the
    // user's files), which may be changed and saved back if writable
    void track(const QString &local, const QString &remote, const QByteArray &etag, bool writable);
    // The copy of remote that has changes not in Nextcloud yet; empty if there is none
    QString changedCopy(const QString &remote) const;

    Q_INVOKABLE int state(const QString &local) const;
    Q_INVOKABLE int problem(const QString &local) const;
    Q_INVOKABLE QString problemDetail(const QString &local) const;
    Q_INVOKABLE bool isCopy(const QString &local) const { return m_records.contains(local); }
    Q_INVOKABLE bool writable(const QString &local) const;
    // Where it is in Nextcloud, e.g. "/Work/Report.docx"
    Q_INVOKABLE QString remotePath(const QString &local) const;

    // The document was saved to path: uploaded, if it is a copy (or a new .docx beside one)
    Q_INVOKABLE void saved(const QString &path);
    // Again, now
    Q_INVOKABLE void upload(const QString &local);
    Q_INVOKABLE void uploadAll();
    // Asks Nextcloud whether it has a newer version than the one fetched: Outdated then
    Q_INVOKABLE void check(const QString &local);
    // A conflict, the user's choice: their version as a new file beside the other, named
    // "Name (conflict 2026-12-23 14.05).docx", which the copy is from then on
    Q_INVOKABLE void keepBoth(const QString &local);
    // Or: theirs replaces the one in Nextcloud
    Q_INVOKABLE void replace(const QString &local);
    // Or: the changes here are dropped (the copy is removed); the page fetches Nextcloud's again
    Q_INVOKABLE void discard(const QString &local);

    // The name keepBoth() gives, for that time; and for now
    static QString conflictName(const QString &name, const QDateTime &time);
    Q_INVOKABLE QString conflictNameNow(const QString &name) const;

signals:
    void changed();
    // Saved in Nextcloud, as name (another than before after keepBoth())
    void uploaded(const QString &local, const QString &name);
    // Changed in Nextcloud too: the page asks the user
    void conflict(const QString &local);

private:
    struct Record
    {
        QString remote;
        QByteArray etag; // empty: a new file, not in Nextcloud yet
        QString account; // server + user it came from
        State state = Synced;
        Problem problem = NoProblem;
        QString detail;
        bool writable = true;
        qint64 changedAt = 0; // ms since the epoch; the order of waiting()
    };

    void load();
    void save() const;
    void cleanUp();
    QString accountKey() const;
    QString davPath(const QString &remote) const;
    void start(const QString &local, int condition);
    void onUploaded(const QString &local, const QString &remote, const NextcloudReply &reply);
    void onChecked(const QString &local, const QByteArray &etag, const NextcloudReply &reply);
    void setState(const QString &local, State state, Problem problem = NoProblem, const QString &detail = QString());
    void bump();

    NextcloudClient *m_client;
    NextcloudAccount *m_account;
    const QString m_folder;
    const QString m_recordsFile;
    std::function<bool(const QString &)> m_keep;
    QHash<QString, Record> m_records; // by local path
    QHash<QString, QPointer<QNetworkReply>> m_uploads;
    QHash<QString, int> m_uploadIds; // answers to an upload given up are ignored
    QHash<QString, int> m_again; // saved again while uploading: the condition for the next one
    int m_uploadId = 0;
    QTimer m_retry;
    QNetworkConfigurationManager *m_network;
    int m_revision = 0;
};
