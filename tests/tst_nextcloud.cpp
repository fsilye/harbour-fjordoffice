// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The Nextcloud login (Login Flow v2), the folder list and fetching a file, against a small HTTP
// server on 127.0.0.1 that answers as Nextcloud does.

#include "core/DavXml.h"
#include "core/ServerUrl.h"
#include "nextcloud/NextcloudAccount.h"
#include "nextcloud/NextcloudClient.h"
#include "nextcloud/NextcloudFiles.h"
#include "nextcloud/NextcloudSync.h"

#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include <functional>

namespace
{
    struct Request
    {
        QByteArray method;
        QByteArray path;
        QByteArray authorization;
        QByteArray body;
        QHash<QByteArray, QByteArray> headers; // names in lower case
    };

    struct Answer
    {
        int status = 200;
        QByteArray body;
        QByteArray type = "application/json";
        QByteArray extraHeaders; // whole lines, each ending with \r\n
    };

    // One request per connection, answered by handler
    class FakeServer : public QTcpServer
    {
    public:
        std::function<Answer(const Request &)> handler;
        QList<Request> requests;

        FakeServer()
        {
            listen(QHostAddress::LocalHost);
            connect(this, &QTcpServer::newConnection, this, [this]() {
                while (QTcpSocket *socket = nextPendingConnection()) {
                    connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() { read(socket); });
                    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                }
            });
        }

        QString address() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }

        int count(const QByteArray &method, const QByteArray &pathStart) const
        {
            int n = 0;
            for (const Request &request : requests)
                n += request.method == method && request.path.startsWith(pathStart);
            return n;
        }

    private:
        void read(QTcpSocket *socket)
        {
            QByteArray data = socket->property("data").toByteArray() + socket->readAll();
            socket->setProperty("data", data);
            const int end = data.indexOf("\r\n\r\n");
            if (end < 0)
                return;
            Request request;
            int length = 0;
            const QList<QByteArray> rows = data.left(end).split('\n');
            const QList<QByteArray> first = rows.first().trimmed().split(' ');
            request.method = first.value(0);
            request.path = first.value(1);
            for (const QByteArray &row : rows.mid(1)) {
                const int colon = row.indexOf(':');
                const QByteArray name = row.left(colon).trimmed().toLower();
                const QByteArray value = row.mid(colon + 1).trimmed();
                request.headers.insert(name, value);
                if (name == "content-length")
                    length = value.toInt();
                else if (name == "authorization")
                    request.authorization = value;
            }
            if (data.size() < end + 4 + length)
                return;
            request.body = data.mid(end + 4, length);
            requests.append(request);
            const Answer answer = handler ? handler(request) : Answer{404, QByteArray(), "text/plain"};
            QByteArray reply = "HTTP/1.1 " + QByteArray::number(answer.status) + " X\r\nContent-Type: " + answer.type
                               + "\r\nContent-Length: " + QByteArray::number(answer.body.size())
                               + "\r\n" + answer.extraHeaders + "Connection: close\r\n\r\n" + answer.body;
            socket->write(reply);
            socket->disconnectFromHost();
        }
    };

    const QByteArray Folder =
        "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\">"
        "<d:response><d:href>/remote.php/dav/files/alice/Work/</d:href><d:propstat><d:prop>"
        "<d:resourcetype><d:collection/></d:resourcetype></d:prop></d:propstat></d:response>"
        "<d:response><d:href>/remote.php/dav/files/alice/Work/Report%202026.docx</d:href><d:propstat><d:prop>"
        "<d:resourcetype/><d:getcontentlength>11</d:getcontentlength>"
        "<d:getlastmodified>Wed, 20 Jul 2022 05:12:23 GMT</d:getlastmodified></d:prop></d:propstat></d:response>"
        "<d:response><d:href>/remote.php/dav/files/alice/Work/Archive/</d:href><d:propstat><d:prop>"
        "<d:resourcetype><d:collection/></d:resourcetype><oc:size>4096</oc:size></d:prop></d:propstat></d:response>"
        "<d:response><d:href>/remote.php/dav/files/alice/Work/.hidden.txt</d:href><d:propstat><d:prop>"
        "<d:resourcetype/></d:prop></d:propstat></d:response>"
        "<d:response><d:href>/remote.php/dav/files/alice/Work/Photo.raw</d:href><d:propstat><d:prop>"
        "<d:resourcetype/></d:prop></d:propstat></d:response>"
        "</d:multistatus>";
}

class TestNextcloud : public QObject
{
    Q_OBJECT

private slots:
    void serverUrl();
    void davXml();
    void badAddress();
    void login();
    void browse();
    void expired();
    void logout();
    void saveBack();
    void conflictName();

private:
    // Logged in as alice on server
    void logIn(FakeServer &server, NextcloudAccount &account);
    static Answer nextcloud(const Request &request, int &polls, const QByteArray &endpoint = QByteArray());
};

void TestNextcloud::serverUrl()
{
    QCOMPARE(ServerUrl::normalize(QStringLiteral(" Cloud.Example.com/ ")).toString(),
             QStringLiteral("https://cloud.example.com"));
    QCOMPARE(ServerUrl::normalize(QStringLiteral("https://u:p@cloud.example.com/nc/?a=b#c")).toString(),
             QStringLiteral("https://cloud.example.com/nc"));
    QVERIFY(!ServerUrl::normalize(QString()).isValid());
    QVERIFY(!ServerUrl::normalize(QStringLiteral("ftp://cloud.example.com")).isValid());
    QVERIFY(ServerUrl::isSafe(QUrl(QStringLiteral("https://cloud.example.com"))));
    QVERIFY(ServerUrl::isSafe(QUrl(QStringLiteral("http://127.0.0.1:8080"))));
    QVERIFY(!ServerUrl::isSafe(QUrl(QStringLiteral("http://cloud.example.com"))));
    QCOMPARE(ServerUrl::endpoint(QUrl(QStringLiteral("https://cloud.example.com/nc")), QStringLiteral("/remote.php/dav"))
                 .toString(),
             QStringLiteral("https://cloud.example.com/nc/remote.php/dav"));
}

void TestNextcloud::davXml()
{
    const QList<DavResource> list = DavXml::resources(Folder);
    QCOMPARE(list.size(), 5);
    QVERIFY(list.at(0).types.contains(QStringLiteral("collection")));
    QCOMPARE(list.at(1).href, QStringLiteral("/remote.php/dav/files/alice/Work/Report%202026.docx"));
    QCOMPARE(list.at(1).texts.value(QStringLiteral("getcontentlength")), QStringLiteral("11"));
    QCOMPARE(list.at(2).texts.value(QStringLiteral("size")), QStringLiteral("4096"));
    QVERIFY(DavXml::resources("not xml").isEmpty());
}

void TestNextcloud::badAddress()
{
    QTemporaryDir dir;
    NextcloudClient client;
    NextcloudAccount account(&client, dir.path() + QStringLiteral("/settings.conf"));
    account.login(QStringLiteral("http://cloud.example.com"));
    QCOMPARE(account.error(), NextcloudAccount::BadAddress);
    QVERIFY(!account.busy());
    account.login(QStringLiteral("http://127.0.0.1:1")); // nobody there
    QVERIFY(account.busy());
    QTRY_COMPARE_WITH_TIMEOUT(account.error(), NextcloudAccount::Unreachable, 10000);
    QVERIFY(!account.busy());
    QVERIFY(!account.errorDetail().isEmpty());
}

Answer TestNextcloud::nextcloud(const Request &request, int &polls, const QByteArray &endpoint)
{
    Answer answer;
    if (request.path == "/index.php/login/v2") {
        answer.body = "{\"login\":\"http://127.0.0.1/login/flow\",\"poll\":{\"endpoint\":\"" + endpoint
                      + "\",\"token\":\"t0k\"}}";
    } else if (request.path == "/login/v2/poll") {
        if (request.body != "token=t0k" || ++polls < 2)
            answer.status = 404;
        else
            answer.body = "{\"server\":\"x\",\"loginName\":\"alice@example\",\"appPassword\":\"secret+1\"}";
    } else if (request.path.startsWith("/ocs/v2.php/cloud/user")) {
        answer.body = "{\"ocs\":{\"data\":{\"id\":\"alice\",\"displayname\":\"Alice A\"}}}";
    } else if (request.path.startsWith("/ocs/v2.php/core/apppassword")) {
        answer.body = "{\"ocs\":{\"data\":[]}}";
    } else {
        answer.status = 404;
    }
    return answer;
}

void TestNextcloud::logIn(FakeServer &server, NextcloudAccount &account)
{
    int polls = 0;
    const QByteArray endpoint = server.address().toUtf8() + "/login/v2/poll";
    server.handler = [&polls, endpoint](const Request &request) { return nextcloud(request, polls, endpoint); };
    QSignalSpy browser(&account, &NextcloudAccount::browserRequested);
    QSignalSpy finished(&account, &NextcloudAccount::loginFinished);
    account.login(server.address());
    QVERIFY(account.busy());
    QVERIFY(browser.wait(5000));
    QCOMPARE(browser.first().first().toString(), QStringLiteral("http://127.0.0.1/login/flow"));
    QVERIFY(finished.wait(10000));
    server.handler = nullptr;
}

void TestNextcloud::login()
{
    QTemporaryDir dir;
    const QString settings = dir.path() + QStringLiteral("/config/settings.conf");
    FakeServer server;
    NextcloudClient client;
    {
        NextcloudAccount account(&client, settings);
        QVERIFY(!account.loggedIn());
        logIn(server, account);
        QVERIFY(account.loggedIn());
        QVERIFY(!account.busy());
        QCOMPARE(account.error(), NextcloudAccount::NoError);
        QCOMPARE(account.userId(), QStringLiteral("alice"));
        QCOMPARE(account.displayName(), QStringLiteral("Alice A"));
        QCOMPARE(account.host(), QStringLiteral("127.0.0.1"));
        QCOMPARE(account.filesPath(), QStringLiteral("/remote.php/dav/files/alice"));
        QCOMPARE(server.count("POST", "/login/v2/poll"), 2);
        // The user request came with the app password
        for (const Request &request : server.requests)
            if (request.path.startsWith("/ocs/v2.php/cloud/user"))
                QCOMPARE(request.authorization, "Basic " + QByteArray("alice@example:secret+1").toBase64());
    }
    // Only the user may read the file with the app password
    QCOMPARE(QFileInfo(settings).permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
    // Kept for the next start
    NextcloudAccount again(&client, settings);
    QVERIFY(again.loggedIn());
    QCOMPARE(again.displayName(), QStringLiteral("Alice A"));
    QCOMPARE(again.authorization(), "Basic " + QByteArray("alice@example:secret+1").toBase64());
}

void TestNextcloud::browse()
{
    QTemporaryDir dir;
    FakeServer server;
    NextcloudClient client;
    NextcloudAccount account(&client, dir.path() + QStringLiteral("/settings.conf"));
    logIn(server, account);

    // An old copy is removed when the app starts
    const QString cache = dir.path() + QStringLiteral("/cache");
    QDir().mkpath(cache + QStringLiteral("/Old"));
    QFile old(cache + QStringLiteral("/Old/a.docx"));
    QVERIFY(old.open(QIODevice::WriteOnly));
    old.close();
    NextcloudFiles files(&client, &account, cache);
    QVERIFY(!QFile::exists(old.fileName()));
    QCOMPARE(files.path(), QStringLiteral("/"));

    server.handler = [](const Request &request) {
        if (request.method == "PROPFIND" && request.path == "/remote.php/dav/files/alice/Work")
            return Answer{207, Folder, "application/xml"};
        if (request.method == "GET" && request.path == "/remote.php/dav/files/alice/Work/Report%202026.docx")
            return Answer{200, "hello world", "application/octet-stream"};
        return Answer{404, "<error/>", "application/xml"};
    };

    files.open(QStringLiteral("/Work"));
    QVERIFY(files.busy());
    QTRY_VERIFY_WITH_TIMEOUT(!files.busy(), 5000);
    QCOMPARE(files.error(), NextcloudFiles::NoError);
    QCOMPARE(files.path(), QStringLiteral("/Work"));
    // Folders first, without the folder itself and hidden files
    QCOMPARE(files.rowCount(), 3);
    auto value = [&files](int row, int role) { return files.data(files.index(row), role); };
    QCOMPARE(value(0, NextcloudFiles::NameRole).toString(), QStringLiteral("Archive"));
    QCOMPARE(value(0, NextcloudFiles::KindRole).toString(), QStringLiteral("folder"));
    QCOMPARE(value(0, NextcloudFiles::SizeRole).toDouble(), 4096.0);
    QCOMPARE(value(1, NextcloudFiles::NameRole).toString(), QStringLiteral("Photo.raw"));
    QCOMPARE(value(1, NextcloudFiles::KindRole).toString(), QString());
    QCOMPARE(value(2, NextcloudFiles::NameRole).toString(), QStringLiteral("Report 2026.docx"));
    QCOMPARE(value(2, NextcloudFiles::PathRole).toString(), QStringLiteral("/Work/Report 2026.docx"));
    QCOMPARE(value(2, NextcloudFiles::KindRole).toString(), QStringLiteral("text"));
    QCOMPARE(value(2, NextcloudFiles::SizeRole).toDouble(), 11.0);
    QCOMPARE(value(2, NextcloudFiles::ModifiedRole).toDateTime(),
             QDateTime(QDate(2022, 7, 20), QTime(5, 12, 23), Qt::UTC));

    // A folder that can't be read leaves the list as it was
    files.open(QStringLiteral("/Missing"));
    QTRY_VERIFY_WITH_TIMEOUT(!files.busy(), 5000);
    QCOMPARE(files.error(), NextcloudFiles::ReadFailed);
    QCOMPARE(files.path(), QStringLiteral("/Work"));
    QCOMPARE(files.rowCount(), 3);

    // Paths that leave the user's files are refused
    const int asked = server.requests.size();
    files.open(QStringLiteral("/Work/../.."));
    files.fetch(QStringLiteral("/../secret.docx"));
    files.fetch(QStringLiteral("/Work/Photo.raw")); // FjordOffice can't open it
    QVERIFY(!files.busy());
    QVERIFY(files.fetching().isEmpty());
    QCOMPARE(server.requests.size(), asked);

    // A file: a read-only copy in the cache
    QSignalSpy fetched(&files, &NextcloudFiles::fetched);
    files.fetch(QStringLiteral("/Work/Report 2026.docx"));
    QCOMPARE(files.fetching(), QStringLiteral("Report 2026.docx"));
    QVERIFY(fetched.wait(5000));
    const QString copy = fetched.first().at(0).toString();
    QCOMPARE(copy, cache + QStringLiteral("/Work/Report 2026.docx"));
    QCOMPARE(fetched.first().at(1).toString(), QStringLiteral("Report 2026.docx"));
    QVERIFY(files.fetching().isEmpty());
    QFile file(copy);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("hello world"));
    QCOMPARE(QFileInfo(copy).permissions() & (QFileDevice::WriteOwner | QFileDevice::ReadOther),
             QFileDevice::Permissions());

    // Again, over the old copy
    fetched.clear();
    files.fetch(QStringLiteral("/Work/Report 2026.docx"));
    QVERIFY(fetched.wait(5000));

    // A file that isn't there leaves no copy
    files.fetch(QStringLiteral("/Work/Gone.odt"));
    QTRY_VERIFY_WITH_TIMEOUT(files.fetching().isEmpty(), 5000);
    QCOMPARE(files.error(), NextcloudFiles::FetchFailed);
    QVERIFY(!QFile::exists(cache + QStringLiteral("/Work/Gone.odt")));

    files.openParent();
    QTRY_VERIFY_WITH_TIMEOUT(!files.busy(), 5000);
    QCOMPARE(server.requests.last().path, QByteArray("/remote.php/dav/files/alice/"));
}

void TestNextcloud::expired()
{
    QTemporaryDir dir;
    FakeServer server;
    NextcloudClient client;
    NextcloudAccount account(&client, dir.path() + QStringLiteral("/settings.conf"));
    logIn(server, account);
    NextcloudFiles files(&client, &account, dir.path() + QStringLiteral("/cache"));
    server.handler = [](const Request &) { return Answer{401, "<error/>", "application/xml"}; };
    files.open(QStringLiteral("/"));
    QTRY_VERIFY_WITH_TIMEOUT(!files.busy(), 5000);
    QVERIFY(!account.loggedIn());
    QCOMPARE(account.error(), NextcloudAccount::Expired);
    QCOMPARE(account.host(), QStringLiteral("127.0.0.1")); // to log in again
}

void TestNextcloud::logout()
{
    QTemporaryDir dir;
    const QString settings = dir.path() + QStringLiteral("/settings.conf");
    FakeServer server;
    NextcloudClient client;
    NextcloudAccount account(&client, settings);
    logIn(server, account);
    int polls = 0;
    server.handler = [&polls](const Request &request) { return nextcloud(request, polls); };
    QSignalSpy out(&account, &NextcloudAccount::loggedOut);
    account.logout();
    QCOMPARE(out.size(), 1);
    QVERIFY(!account.loggedIn());
    // The app password is deleted on the server and in the file
    QTRY_COMPARE_WITH_TIMEOUT(server.count("DELETE", "/ocs/v2.php/core/apppassword"), 1, 5000);
    QCOMPARE(server.requests.last().authorization, "Basic " + QByteArray("alice@example:secret+1").toBase64());
    QSettings file(settings, QSettings::IniFormat);
    QCOMPARE(file.value(QStringLiteral("nextcloud/appPassword")).toString(), QString());
    QCOMPARE(file.value(QStringLiteral("nextcloud/server")).toString(), server.address());

    // A login cancelled in the browser asks no more
    int asked = 0;
    const QByteArray endpoint = server.address().toUtf8() + "/login/v2/poll";
    server.handler = [&asked, endpoint](const Request &) {
        ++asked;
        Answer answer;
        answer.body = "{\"login\":\"http://127.0.0.1/l\",\"poll\":{\"endpoint\":\"" + endpoint + "\",\"token\":\"t\"}}";
        return answer;
    };
    QSignalSpy browser(&account, &NextcloudAccount::browserRequested);
    account.login(server.address());
    QVERIFY(browser.wait(5000));
    account.cancelLogin();
    QVERIFY(!account.busy());
    QTest::qWait(NextcloudAccount::PollMs + 500);
    QCOMPARE(asked, 1);

    // A poll address on another server is refused
    server.handler = [](const Request &) {
        Answer answer;
        answer.body = "{\"login\":\"https://example.com/l\",\"poll\":{\"endpoint\":\"https://evil.example/p\",\"token\":\"t\"}}";
        return answer;
    };
    account.login(server.address());
    QTRY_COMPARE_WITH_TIMEOUT(account.error(), NextcloudAccount::NotNextcloud, 5000);
    QVERIFY(!account.busy());
}

namespace
{
    // Files on the server, each with its version; the ETag is "v<version>"
    struct Store
    {
        struct File
        {
            QByteArray content;
            int version = 1;
            QByteArray permissions = "RGDNVW";
        };
        QHash<QByteArray, File> files; // by WebDAV path
        bool locked = false;

        static QByteArray etag(const File &file) { return "\"v" + QByteArray::number(file.version) + "\""; }

        Answer answer(const Request &request)
        {
            const QByteArray folder = "/remote.php/dav/files/alice/Work";
            if (request.method == "PROPFIND" && request.path == folder) {
                QByteArray xml = "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\">"
                                 "<d:response><d:href>" + folder + "/</d:href><d:propstat><d:prop>"
                                 "<d:resourcetype><d:collection/></d:resourcetype></d:prop></d:propstat></d:response>";
                for (auto it = files.constBegin(); it != files.constEnd(); ++it)
                    xml += "<d:response><d:href>" + it.key() + "</d:href><d:propstat><d:prop><d:resourcetype/>"
                           "<d:getetag>" + etag(it.value()) + "</d:getetag><oc:permissions>" + it->permissions
                           + "</oc:permissions></d:prop></d:propstat></d:response>";
                return Answer{207, xml + "</d:multistatus>", "application/xml", QByteArray()};
            }
            if (!files.contains(request.path) && request.method != "PUT")
                return Answer{404, "<error/>", "application/xml", QByteArray()};
            if (request.method == "PROPFIND") {
                const QByteArray xml = "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\"><d:response><d:href>"
                                       + request.path + "</d:href><d:propstat><d:prop><d:getetag>"
                                       + etag(files.value(request.path)) + "</d:getetag></d:prop></d:propstat></d:response></d:multistatus>";
                return Answer{207, xml, "application/xml", QByteArray()};
            }
            if (request.method == "GET") {
                const File &file = files[request.path];
                return Answer{200, file.content, "application/octet-stream", "OC-ETag: " + etag(file) + "\r\n"};
            }
            if (request.method == "PUT") {
                if (locked)
                    return Answer{423, "<error/>", "application/xml", QByteArray()};
                const bool exists = files.contains(request.path);
                const QByteArray match = request.headers.value("if-match");
                if ((!match.isEmpty() && (!exists || match != etag(files.value(request.path))))
                        || (request.headers.value("if-none-match") == "*" && exists))
                    return Answer{412, "<error/>", "application/xml", QByteArray()};
                File &file = files[request.path];
                if (exists)
                    ++file.version;
                file.content = request.body;
                return Answer{exists ? 204 : 201, QByteArray(), "text/plain", "OC-ETag: " + etag(file) + "\r\nETag: " + etag(file) + "\r\n"};
            }
            return Answer{405, QByteArray(), "text/plain", QByteArray()};
        }
    };

    void write(const QString &path, const QByteArray &content)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(content);
    }

    int count(const FakeServer &server, const QByteArray &method, const QByteArray &path)
    {
        int n = 0;
        for (const Request &request : server.requests)
            n += request.method == method && request.path == path;
        return n;
    }
}

void TestNextcloud::conflictName()
{
    const QDateTime time(QDate(2026, 12, 23), QTime(14, 5));
    QCOMPARE(NextcloudSync::conflictName(QStringLiteral("Report 2026.docx"), time),
             QStringLiteral("Report 2026 (conflict 2026-12-23 14.05).docx"));
    QCOMPARE(NextcloudSync::conflictName(QStringLiteral("README"), time), QStringLiteral("README (conflict 2026-12-23 14.05)"));
    QCOMPARE(NextcloudClient::quotedEtag("abc"), QByteArray("\"abc\""));
    QCOMPARE(NextcloudClient::quotedEtag("W/\"abc\""), QByteArray("\"abc\""));
    QCOMPARE(NextcloudClient::quotedEtag(""), QByteArray());
}

// Stage 29: a document from Nextcloud changed on the phone goes back, and a file changed in
// Nextcloud meanwhile is never overwritten unless the user says so
void TestNextcloud::saveBack()
{
    QTemporaryDir dir;
    FakeServer server;
    const quint16 port = server.serverPort();
    NextcloudClient client;
    NextcloudAccount account(&client, dir.path() + QStringLiteral("/settings.conf"));
    logIn(server, account);

    Store store;
    const QByteArray report = "/remote.php/dav/files/alice/Work/Report.docx";
    store.files[report].content = "first";
    store.files["/remote.php/dav/files/alice/Work/Fixed.docx"].content = "read me";
    store.files["/remote.php/dav/files/alice/Work/Fixed.docx"].permissions = "RGD";
    store.files["/remote.php/dav/files/alice/Work/Old.doc"].content = "old";
    server.handler = [&store](const Request &request) { return store.answer(request); };

    const QString folder = dir.path() + QStringLiteral("/data/nextcloud");
    const QString records = dir.path() + QStringLiteral("/data/nextcloud.json");
    QStringList kept; // as Recovery would
    auto keep = [&kept](const QString &path) { return kept.contains(path); };
    auto sync = new NextcloudSync(&client, &account, folder, records, keep);
    NextcloudFiles files(&client, &account, folder, sync);
    QSignalSpy fetched(&files, &NextcloudFiles::fetched);
    QSignalSpy uploaded(sync, &NextcloudSync::uploaded);
    QSignalSpy conflict(sync, &NextcloudSync::conflict);

    files.open(QStringLiteral("/Work"));
    QTRY_VERIFY_WITH_TIMEOUT(!files.busy(), 5000);
    QCOMPARE(files.rowCount(), 3);

    // Fetched: a copy that may be changed, as the server allows
    files.fetch(QStringLiteral("/Work/Report.docx"));
    QVERIFY(fetched.wait(5000));
    const QString copy = fetched.last().at(0).toString();
    QCOMPARE(copy, folder + QStringLiteral("/Work/Report.docx"));
    QCOMPARE(sync->state(copy), int(NextcloudSync::Synced));
    QVERIFY(sync->writable(copy));
    QVERIFY(QFileInfo(copy).permissions() & QFileDevice::WriteOwner);
    QCOMPARE(sync->remotePath(copy), QStringLiteral("/Work/Report.docx"));

    // One the server doesn't let the user change is only read
    files.fetch(QStringLiteral("/Work/Fixed.docx"));
    QVERIFY(fetched.wait(5000));
    const QString fixed = fetched.last().at(0).toString();
    QVERIFY(!sync->writable(fixed));
    QCOMPARE(QFileInfo(fixed).permissions() & QFileDevice::WriteOwner, QFileDevice::Permissions());

    // Saved: uploaded on top of the version fetched, and only that one
    write(copy, "mine 1");
    sync->saved(copy);
    QCOMPARE(sync->state(copy), int(NextcloudSync::Uploading));
    QVERIFY(uploaded.wait(5000));
    QCOMPARE(uploaded.last().at(1).toString(), QStringLiteral("Report.docx"));
    QCOMPARE(store.files.value(report).content, QByteArray("mine 1"));
    QCOMPARE(server.requests.last().headers.value("if-match"), QByteArray("\"v1\""));
    QCOMPARE(sync->state(copy), int(NextcloudSync::Synced));
    QVERIFY(sync->waiting().isEmpty());

    // Someone else changes it: a newer version is found when asked
    store.files[report].content = "theirs";
    ++store.files[report].version;
    sync->check(copy);
    QTRY_COMPARE_WITH_TIMEOUT(sync->state(copy), int(NextcloudSync::Outdated), 5000);

    // Saving now is refused by the server: a conflict, and theirs stays as it was
    write(copy, "mine 2");
    sync->saved(copy);
    QVERIFY(conflict.wait(5000));
    QCOMPARE(sync->state(copy), int(NextcloudSync::Conflict));
    QCOMPARE(store.files.value(report).content, QByteArray("theirs"));
    QCOMPARE(sync->waiting(), QStringList() << copy);
    // Nor do retries or another saving overwrite it
    sync->uploadAll();
    sync->saved(copy);
    QTest::qWait(300);
    QCOMPARE(sync->state(copy), int(NextcloudSync::Conflict));
    QCOMPARE(store.files.value(report).content, QByteArray("theirs"));
    // Opening it from Nextcloud again gives the copy with the changes, not a download
    const int gets = count(server, "GET", report);
    fetched.clear();
    files.fetch(QStringLiteral("/Work/Report.docx"));
    QCOMPARE(fetched.size(), 1);
    QCOMPARE(fetched.first().at(0).toString(), copy);
    QCOMPARE(count(server, "GET", report), gets);

    // Keep both: the user's version beside the other one, which stays
    sync->keepBoth(copy);
    QVERIFY(uploaded.wait(5000));
    const QString newName = uploaded.last().at(1).toString();
    QVERIFY(newName.startsWith(QStringLiteral("Report (conflict ")));
    QVERIFY(newName.endsWith(QStringLiteral(").docx")));
    const QByteArray beside = "/remote.php/dav/files/alice/Work/" + QUrl::toPercentEncoding(newName);
    QCOMPARE(server.requests.last().headers.value("if-none-match"), QByteArray("*"));
    QCOMPARE(store.files.value(beside).content, QByteArray("mine 2"));
    QCOMPARE(store.files.value(report).content, QByteArray("theirs"));
    QCOMPARE(sync->remotePath(copy), QStringLiteral("/Work/") + newName);
    QCOMPARE(sync->state(copy), int(NextcloudSync::Synced));

    // Replace, when the user chooses it
    store.files[beside].content = "theirs again";
    ++store.files[beside].version;
    write(copy, "mine 3");
    sync->saved(copy);
    QVERIFY(conflict.wait(5000));
    sync->replace(copy);
    QVERIFY(uploaded.wait(5000));
    QVERIFY(!server.requests.last().headers.contains("if-match"));
    QCOMPARE(store.files.value(beside).content, QByteArray("mine 3"));

    // Locked in Nextcloud: waits
    store.locked = true;
    write(copy, "mine 4");
    sync->saved(copy);
    QTRY_COMPARE_WITH_TIMEOUT(sync->state(copy), int(NextcloudSync::Pending), 5000);
    QCOMPARE(sync->problem(copy), int(NextcloudSync::Locked));
    store.locked = false;

    // No network: waits too, also over a restart of the app
    server.close();
    sync->upload(copy);
    QTRY_COMPARE_WITH_TIMEOUT(sync->problem(copy), int(NextcloudSync::Offline), 10000);
    QCOMPARE(sync->state(copy), int(NextcloudSync::Pending));
    // The copy without changes goes when the app starts again, unless Recovery keeps work of it
    QDir().mkpath(folder + QStringLiteral("/Work"));
    const QString keptCopy = folder + QStringLiteral("/Work/Kept.docx");
    write(keptCopy, "unsaved work");
    sync->track(keptCopy, QStringLiteral("/Work/Kept.docx"), "\"v1\"", true);
    kept << keptCopy;
    delete sync;
    QVERIFY(server.listen(QHostAddress::LocalHost, port));
    sync = new NextcloudSync(&client, &account, folder, records, keep);
    QVERIFY(QFile::exists(copy));
    QVERIFY(!QFile::exists(fixed));
    QVERIFY(!sync->isCopy(fixed));
    QVERIFY(QFile::exists(keptCopy));
    QVERIFY(sync->isCopy(keptCopy));
    QCOMPARE(sync->state(copy), int(NextcloudSync::Pending));
    QVERIFY(sync->waiting().contains(copy));
    QVERIFY(sync->waiting().contains(keptCopy));
    // ... and is uploaded once the app runs
    QTRY_COMPARE_WITH_TIMEOUT(sync->state(copy), int(NextcloudSync::Synced), 10000);
    QCOMPARE(store.files.value(beside).content, QByteArray("mine 4"));

    // A .doc the engine can't write is saved as a .docx beside it: a new file in Nextcloud
    NextcloudFiles files2(&client, &account, folder, sync);
    QSignalSpy fetched2(&files2, &NextcloudFiles::fetched);
    QSignalSpy uploaded2(sync, &NextcloudSync::uploaded);
    files2.open(QStringLiteral("/Work"));
    QTRY_VERIFY_WITH_TIMEOUT(!files2.busy(), 5000);
    files2.fetch(QStringLiteral("/Work/Old.doc"));
    QVERIFY(fetched2.wait(5000));
    const QString docx = folder + QStringLiteral("/Work/Old.docx");
    write(docx, "converted");
    sync->saved(docx);
    QVERIFY(uploaded2.wait(5000));
    QCOMPARE(uploaded2.last().at(1).toString(), QStringLiteral("Old.docx"));
    QCOMPARE(store.files.value("/remote.php/dav/files/alice/Work/Old.docx").content, QByteArray("converted"));
    QCOMPARE(store.files.value("/remote.php/dav/files/alice/Work/Old.doc").content, QByteArray("old"));

    // Use the one in Nextcloud: the copy and its record go
    sync->discard(copy);
    QVERIFY(!QFile::exists(copy));
    QVERIFY(!sync->isCopy(copy));

    // Logged out: changes wait for the same account
    write(docx, "later");
    int polls = 0;
    server.handler = [&polls](const Request &request) { return nextcloud(request, polls); };
    account.logout();
    server.handler = [&store](const Request &request) { return store.answer(request); };
    sync->saved(docx);
    QCOMPARE(sync->state(docx), int(NextcloudSync::Pending));
    QCOMPARE(sync->problem(docx), int(NextcloudSync::LoggedOut));
    delete sync;
}

QTEST_GUILESS_MAIN(TestNextcloud)
#include "tst_nextcloud.moc"
