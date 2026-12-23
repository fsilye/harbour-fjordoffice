// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Owns the engine, on EngineThread's thread: opens one document at a time and lays out its pages.

#pragma once

#include "EngineLibrary.h"
#include "core/DocumentInfo.h"
#include "core/OpenError.h"
#include "core/PageLinks.h"
#include "core/PageLayout.h"
#include "core/TextSelection.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <atomic>

// Why a document wasn't saved
enum class SaveError {
    None,
    Failed, // the engine or the converter
    NoSpace,
    NoAccess // to the folder
};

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
    // password: empty for none. text: only for text files. editPdf: a PDF in sdkjs' PDF editor
    void open(int id, const QString &path, const QString &password, const TextOptions &text, bool editPdf);
    void close();
    // sheet: a place in DocumentInfo::sheets. sheetShown() follows, if that document is open
    void showSheet(int id, int sheet);
    // The tiles to draw now, the most urgent first, instead of those asked for before. received:
    // how many tileDrawn() of this document had arrived when this was asked
    void draw(int id, const QVector<TileKey> &tiles, int received);
    // linkFound() follows, if there is one. point and reach: as PageLinks::at()
    void findLink(int id, int page, const QPointF &point, double reach);
    // Text documents: the link at that place (DocumentView.placeAt()), or at the cursor if y is
    // below 0. linkFound() follows if there is one: its address, or for a place in the document
    // where it leads (the cursor goes there)
    void followLink(int id, const QPointF &place);
    // Text documents only, one after the other; edited() follows once, and copied() before it for
    // each that copied something, saved() for each TextEdit::Save
    void edit(int id, const QVector<TextEdit> &edits);
    // Pictures of choices (eoEngine.previews(kind), as "tableStyles"), width pixels wide, instead
    // of those asked for before: previewsListed() follows, then previewDrawn() for each, between
    // the other work
    void drawPreviews(int id, const QString &kind, int width);
    // Text documents: wordsCounted() follows, headingsRead()
    void countWords(int id);
    void readHeadings(int id);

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
    void linkFound(int id, int page, const PageLink &link);
    // pages (-1 in mobile view), words, paragraphs, symbols, symbolsWithSpaces
    void wordsCounted(int id, const QVariantMap &counts);
    // As DocumentController::contents(): title, level, page, place
    void headingsRead(int id, const QVariantList &headings);
    // answer: to edit(); else the selection moved with the pages
    void edited(int id, const TextSelection &selection, bool answer);
    // text for other apps, internal for this one: it keeps more
    void copied(int id, const QString &text, const QString &internal);
    // A spreadsheet's, sorted, once editing starts
    void functionsRead(int id, const QStringList &names);
    // When editing starts: the fonts the engine has, those the document uses, and its paragraph styles
    void fontsRead(int id, const QStringList &fonts, const QStringList &documentFonts, const QStringList &styles,
                   const QStringList &themeColors);
    // items: {id, name, width, height (mm)}
    void previewsListed(int id, const QString &kind, int round, const QVariantList &items);
    void previewDrawn(int id, const QString &kind, int round, int number, const QImage &image);
    // To path; copy: not the document's file, which stays as it was; recovery: a copy of the
    // unsaved work
    void saved(int id, const QString &path, SaveError error, bool copy, bool recovery);
    // details are for the log. Not sent for a request that isn't wanted any more
    void failed(int id, OpenError error, const QString &details);

private slots:
    void work();

private:
    bool start(QString *error);
    DocumentInfo readInfo(QVector<int> *changedPages, QByteArray *state = nullptr);
    void takeInfo(const DocumentInfo &info, const QVector<int> &changedPages);
    void readSelection(const QByteArray &state);
    void readFonts();
    void readFunctions();
    void emitCopied(const QByteArray &result);
    void switchTo(int sheet);
    bool canDraw(const TileKey &tile) const;
    bool measureRows(const TileKey &tile);
    void drawTile();
    void drawPreview();
    TextEdit takePicture(const TextEdit &edit);
    void layOut();
    void workOn();
    void setMarker(const QString &path);
    SaveError saveTo(const QString &path, const QString &format, bool copy);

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
    QHash<int, QVector<PageLink>> m_links; // of the pages that were asked for
    bool m_editing = false;
    TextSelection m_selection;
    QString m_composed; // by the keyboard, in the document but not done
    // The previews still to draw
    QString m_previewKind;
    int m_previewRound = 0;
    int m_previewWidth = 0;
    QVariantList m_previews;
    int m_nextPreview = 0;

    QTimer m_workTimer;
};

Q_DECLARE_METATYPE(SaveError)
