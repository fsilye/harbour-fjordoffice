// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Owns the engine, on EngineThread's thread: opens one document at a time and lays out its pages.

#pragma once

#include "EngineLibrary.h"
#include "core/DocumentInfo.h"
#include "core/OpenError.h"
#include "core/PageLayout.h"

#include <QImage>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <atomic>

struct EnginePaths
{
    QString install; // has lib/ and runtime/
    QString data;    // the app's own, for the runtime folder
    QString cache;   // for the open document's temporary files
    QString buildId; // another one renews the runtime folder
    QString converter; // the program that can be the Converter; empty: none
    qint64 spareBytes = 50 * 1024 * 1024; // to leave free on the disk

    // Names the document while it is being opened: still there at the next start if the app
    // didn't survive that
    QString marker() const { return data + QStringLiteral("/opening"); }
};

class EngineWorker : public QObject
{
    Q_OBJECT

public:
    explicit EngineWorker(const EnginePaths &paths);
    ~EngineWorker() override; // closes the document; on the thread, too

    // The request that still matters, or 0. From any thread: stops the conversion for another one
    void setWanted(int id) { m_wanted = id; }

public slots:
    void removeTemporaryFiles(); // after a crash, too
    // id names the request in the signals
    void open(int id, const QString &path);
    void close();
    // sheet: a place in DocumentInfo::sheets. sheetShown() follows, if that document is open
    void showSheet(int id, int sheet);
    // The tiles to draw now, the most urgent first, instead of those asked for before. received:
    // how many tileDrawn() of this document had arrived when this was asked
    void draw(int id, const QVector<TileKey> &tiles, int received);

signals:
    void opening(int id);   // the engine has started
    void opened(int id, const DocumentInfo &info);
    void changed(int id, const DocumentInfo &info);
    // The answer to showSheet(), with the sheet that is there now
    void sheetShown(int id, const DocumentInfo &info);
    // Those pages look different now; tiles drawn before this are old
    void pagesChanged(int id, const QVector<int> &pages);
    // A null image: the engine can't draw it
    void tileDrawn(int id, const TileKey &tile, const QImage &image, int ms);
    // details are for the log. Not sent for a request that isn't wanted any more
    void failed(int id, OpenError error, const QString &details);

private slots:
    void work();

private:
    bool start(QString *error);
    DocumentInfo readInfo(QVector<int> *changedPages);
    void switchTo(int sheet);
    bool canDraw(const TileKey &tile) const;
    bool measureRows(const TileKey &tile);
    void drawTile();
    void layOut();
    void workOn();
    void setMarker(const QString &path);

    const EnginePaths m_paths;
    EngineLibrary m_engine;
    bool m_started = false;
    int m_id = 0;
    std::atomic<int> m_wanted{0};
    const QString m_tempDir;
    QString m_path;
    DocumentInfo m_info;
    QVector<TileKey> m_tiles; // to draw
    QVector<TileKey> m_sent; // drawn, but the one who asks may not know yet
    int m_sentCount = 0;
    QSet<int> m_drawnPages;
    QTimer m_workTimer;
};
