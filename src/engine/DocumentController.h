// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The open document, for QML (context property "openDocument"). The engine works on its own thread;
// this only asks and tells, so it never waits for it.

#pragma once

#include "EngineWorker.h"
#include "core/Commands.h"
#include "core/Recovery.h"

#include <QElapsedTimer>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QVariant>

class DocumentController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(Error error READ error NOTIFY changed)
    Q_PROPERTY(Kind kind READ kind NOTIFY changed)
    Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
    Q_PROPERTY(QSizeF pageSize READ pageSize NOTIFY changed)
    Q_PROPERTY(QStringList sheetNames READ sheetNames NOTIFY changed)
    Q_PROPERTY(int currentSheet READ currentSheet WRITE setCurrentSheet NOTIFY currentSheetChanged)
    Q_PROPERTY(QVariantList contents READ contents NOTIFY changed)
    Q_PROPERTY(bool layoutPending READ layoutPending NOTIFY changed)
    Q_PROPERTY(int encoding READ encoding NOTIFY changed)
    Q_PROPERTY(int delimiter READ delimiter NOTIFY changed)
    Q_PROPERTY(int openingTime READ openingTime NOTIFY changed)
    Q_PROPERTY(int layoutTime READ layoutTime NOTIFY changed)
    Q_PROPERTY(int drawingTime READ drawingTime NOTIFY tilesDrawn)
    Q_PROPERTY(int longestDrawingTime READ longestDrawingTime NOTIFY tilesDrawn)
    Q_PROPERTY(QString crashedFile READ crashedFile NOTIFY changed)
    Q_PROPERTY(QStringList namePatterns READ namePatterns CONSTANT)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY changed)
    // Opened to be looked at only (a copy from Nextcloud): it can't be edited, only selected and copied
    Q_PROPERTY(bool readOnly READ readOnly NOTIFY changed)
    Q_PROPERTY(bool canEditPdf READ canEditPdf NOTIFY changed)
    Q_PROPERTY(bool pdfEditor READ pdfEditor NOTIFY changed)
    // A PDF's form fields that must be filled in and are empty: how many, and each as {page, area
    // (as parts of the page), name}
    Q_PROPERTY(int emptyRequiredFields READ emptyRequiredFields NOTIFY changed)
    Q_PROPERTY(QVariantList requiredFields READ requiredFields NOTIFY changed)
    Q_PROPERTY(bool editing READ editing WRITE setEditing NOTIFY editingChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool hasCursor READ hasCursor NOTIFY selectionChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY selectionChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY selectionChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY selectionChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY changed)
    Q_PROPERTY(bool saving READ saving NOTIFY savingChanged)
    Q_PROPERTY(QStringList recoveredFiles READ recoveredFiles NOTIFY recoveryChanged)
    Q_PROPERTY(bool hasPassword READ hasPassword NOTIFY changed)
    Q_PROPERTY(bool canSetPassword READ canSetPassword NOTIFY changed)
    Q_PROPERTY(QVariantMap format READ format NOTIFY selectionChanged)
    Q_PROPERTY(QStringList fonts READ fonts NOTIFY fontsChanged)
    Q_PROPERTY(QStringList documentFonts READ documentFonts NOTIFY fontsChanged)
    Q_PROPERTY(QVariantMap commandState READ commandState NOTIFY selectionChanged)
    Q_PROPERTY(QStringList themeColors READ themeColors NOTIFY fontsChanged)
    Q_PROPERTY(QStringList styles READ styles NOTIFY fontsChanged)
    Q_PROPERTY(QStringList listKinds READ listKinds CONSTANT)
    Q_PROPERTY(QVariantMap previews READ previews NOTIFY previewsChanged)
    Q_PROPERTY(QVariantMap search READ search NOTIFY selectionChanged)
    Q_PROPERTY(bool mobileView READ mobileView NOTIFY mobileViewChanged)
    Q_PROPERTY(QVariantMap cells READ cells NOTIFY selectionChanged)
    Q_PROPERTY(QStringList functions READ functions NOTIFY functionsChanged)

public:
    enum State {
        Closed,
        Starting, // the engine, for the first document
        Opening,
        Ready,
        Failed
    };
    Q_ENUM(State)

    enum Error {
        NoError = int(OpenError::None),
        EngineFailed = int(OpenError::EngineFailed),
        NotFound = int(OpenError::NotFound),
        NoAccess = int(OpenError::NoAccess),
        Empty = int(OpenError::Empty),
        NoSpace = int(OpenError::NoSpace),
        NeedsPassword = int(OpenError::NeedsPassword),
        WrongPassword = int(OpenError::WrongPassword),
        Protected = int(OpenError::Protected),
        Unsupported = int(OpenError::Unsupported),
        TooLarge = int(OpenError::TooLarge),
        Damaged = int(OpenError::Damaged)
    };
    Q_ENUM(Error)

    enum Kind {
        Unknown = DocumentInfo::Unknown,
        Text = DocumentInfo::Text,
        Spreadsheet = DocumentInfo::Spreadsheet,
        Presentation = DocumentInfo::Presentation,
        Pdf = DocumentInfo::Pdf
    };
    Q_ENUM(Kind)

    enum SaveResult {
        Saved = int(SaveError::None),
        SaveFailed = int(SaveError::Failed),
        SaveNoSpace = int(SaveError::NoSpace),
        SaveNoAccess = int(SaveError::NoAccess)
    };
    Q_ENUM(SaveResult)

    enum Baseline {
        Normal = TextFormat::Normal,
        Subscript = TextFormat::Subscript,
        Superscript = TextFormat::Superscript
    };
    Q_ENUM(Baseline)

    enum Align {
        AlignUnknown = TextFormat::AlignUnknown,
        AlignRight = TextFormat::AlignRight,
        AlignLeft = TextFormat::AlignLeft,
        AlignCenter = TextFormat::AlignCenter,
        AlignJustify = TextFormat::AlignJustify
    };
    Q_ENUM(Align)

    enum List {
        NoList = TextFormat::NoList,
        Bullets = TextFormat::Bullets,
        Numbers = TextFormat::Numbers
    };
    Q_ENUM(List)

    enum CommandType {
        Action = Command::Action,
        Toggle = Command::Toggle,
        Choice = Command::Choice,
        Stepper = Command::Stepper,
        Color = Command::Color,
        Page = Command::Page
    };
    Q_ENUM(CommandType)

    explicit DocumentController(const EnginePaths &paths, QObject *parent = nullptr);
    ~DocumentController() override;

    State state() const { return m_state; }
    // The file that is open, or being opened; the one it is saved to
    QString filePath() const { return m_path; }
    Error error() const { return m_error; }
    Kind kind() const { return m_kind; }
    QString fileName() const { return m_fileName; }
    int pageCount() const { return m_info.pageCount; }
    QSizeF pageSize() const { return m_info.pages.value(0); }
    const QVector<QSizeF> &pages() const { return m_info.pages; }
    const DocumentInfo &info() const { return m_info; }
    // Of the sheets that aren't hidden
    QStringList sheetNames() const;
    // The one asked for, a place in that list; info().sheet is the one that is there. -1: none
    int currentSheet() const { return m_sheet; }
    void setCurrentSheet(int sheet);
    // The contents list, for a PDF, XPS or DjVu file: title, level (from 1), page (from 1) and place, as
    // in DocumentView.placeAt().y. For a text document its headings, as askHeadings() read them
    QVariantList contents() const;
    // The headings of a text document again, for contents(); changed() follows
    Q_INVOKABLE void askHeadings();
    bool layoutPending() const { return m_info.layoutPending; }
    // How a text file was read (core/TextOptions.h); -1 for everything else
    int encoding() const { return m_info.text.encoding; }
    int delimiter() const { return m_info.text.delimiter; }
    // In ms: until the first pages were there, and until all were; 0 before that
    int openingTime() const { return m_openingTime; }
    int layoutTime() const { return m_layoutTime; }
    // Of a tile, in ms: the mean, and the longest
    int drawingTime() const { return m_tilesReceived ? m_drawingTime / m_tilesReceived : 0; }
    int longestDrawingTime() const { return m_longestDrawingTime; }
    // The most memory the app has used, in MB. The converter's isn't in it
    Q_INVOKABLE static int peakMemory();
    // The file that was being opened when the app ended the last time, until another is opened
    QString crashedFile() const { return m_crashedFile; }
    // What a file picker should show
    QStringList namePatterns() const { return DocumentInfo::namePatterns(); }

    // Opens a file instead of the one that is open. Returns a number for close(). password is kept
    // only in memory, while the file is open, for editPdf(); encoding and delimiter are for text
    // files, -1 to guess
    Q_INVOKABLE int open(const QString &path, const QString &password = QString(), int encoding = -1, int delimiter = -1,
                         bool readOnly = false);
    // Closes that document, nothing if another is open by now. One that is being opened is
    // cancelled: its conversion stops at once, what comes after that runs on and is dropped
    Q_INVOKABLE void close(int id);
    // Closes it, saving the changes first. A copy of them is kept until they are saved: if saving
    // doesn't work, they are offered the next time
    Q_INVOKABLE void leave(int id);
    // The PDF that is open, again in sdkjs' PDF editor, where it can be annotated: with canEditPdf.
    // Returns a number for close(), 0 if it can't
    Q_INVOKABLE int editPdf();

    // The tiles to draw next for one view, the most urgent first. Replaces what that view asked for
    // before and isn't drawn yet; each comes with tileDrawn(). Views with a lower priority number
    // get theirs first
    void draw(QObject *view, int priority, const QVector<TileKey> &tiles);

    // Looks for a link there; linkFound() follows if there is one. x and y: parts of the page's
    // width and height; reach: how far beside a link still counts, a part of the width
    // In a text document: the link at that place, the cursor going there, and to where a link to a
    // place in the document leads (a table of contents' entry)
    Q_INVOKABLE void findLink(int page, qreal x, qreal y, qreal reach);
    // The link at the cursor, while editing; linkFound() follows
    Q_INVOKABLE void openLinkAtCursor();

    // Finding text, while viewing too: the next match (or the one before) is selected, and search
    // tells which of how many it is. matchCase, wholeWords: as the words are written, whole words only
    Q_INVOKABLE void find(const QString &text, bool matchCase, bool wholeWords, bool forward = true);
    // While editing: the selected match by replacement, then the next one is selected; all: every
    // match, and search's replaced tells how many
    Q_INVOKABLE void replace(const QString &text, const QString &replacement, bool matchCase, bool wholeWords, bool all);
    Q_INVOKABLE void endFind();
    // count: how many there are, -1 while not finding; current: which is selected, from 0 (-1 for
    // none); replaced: by the last replace(all), -1 before that
    QVariantMap search() const;
    // The text laid out on pages of the screen's width and height (mm), as large as scale; off: the
    // document's own pages. keep: the place, as DocumentView.placeAt(), that navigated() tells of
    // again once the pages are laid out; -1 for none
    Q_INVOKABLE void setMobileView(bool on, qreal widthMm, qreal heightMm, qreal scale, qreal keep);
    bool mobileView() const { return m_mobileView; }
    // wordsCounted() follows
    Q_INVOKABLE void countWords();

    // A text document's, a presentation's, a spreadsheet's, or a PDF's in the PDF editor
    bool canEdit() const
    {
        return m_state == Ready && (m_kind == Text || m_kind == Presentation || m_kind == Spreadsheet || pdfEditor());
    }
    // A PDF that is only viewed, which editPdf() opens in the PDF editor
    bool canEditPdf() const;
    // A PDF in the PDF editor: the ribbon has its own tabs, and pen() draws
    bool pdfEditor() const { return m_kind == Pdf && m_info.pdfEditor; }
    bool readOnly() const { return m_readOnly; }
    int emptyRequiredFields() const;
    QVariantList requiredFields() const;
    // Taps put the cursor, and the text can be cut and pasted. Not: it can only be selected and copied
    bool editing() const { return m_editing; }
    void setEditing(bool editing);
    const TextSelection &selection() const { return m_selection; }
    bool hasSelection() const { return !m_selection.isEmpty(); }
    bool hasCursor() const { return m_selection.cursor.isValid(); }
    // Since it was opened or saved
    bool modified() const { return m_selection.modified; }
    bool canUndo() const { return m_editing && m_selection.canUndo; }
    bool canRedo() const { return m_editing && m_selection.canRedo; }
    bool saving() const { return m_saving; }

    // Places as DocumentView.placeAt(). A finger held down and moved selects words, a handle
    // characters; selectionChanged() follows each, and they don't wait for each other: only the
    // last one of those that came quickly is done
    Q_INVOKABLE void selectWords(const QPointF &from, const QPointF &to);
    Q_INVOKABLE void select(const QPointF &from, const QPointF &to);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void putCursor(const QPointF &place);
    // copied() follows, with the text for the clipboard
    Q_INVOKABLE void copy();
    Q_INVOKABLE void cut();
    // The text from the clipboard; if it was copied here, the formatting and pictures come with it
    Q_INVOKABLE void paste(const QString &text);
    // From the keyboard, while editing: TextEdit::Type, Key, Undo or Redo
    void type(const TextEdit &edit);
    // TextEdit::KeyCode
    Q_INVOKABLE void pressKey(int key, bool shift = false);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    // A picture file at the cursor, while editing: a copy of it, at most 2560 pixels wide or high.
    // photo: the camera's, in the app's cache, which goes once it is copied
    Q_INVOKABLE void insertPicture(const QString &path, bool photo = false);
    // The selected picture: pressed at from and let go at to, as DocumentView.placeAt(). From its
    // frame it moves, from its corner it gets larger or smaller
    Q_INVOKABLE void dragDrawing(const QPointF &from, const QPointF &to);
    // PDFs, with the pen or the eraser on: a finger along those places, as DocumentView.placeAt()
    Q_INVOKABLE void drawInk(const QVariantList &places);
    // PDFs: a text box centred there, with the cursor in it
    Q_INVOKABLE void addTextBox(const QPointF &place);
    // Presentations, while editing: the slide the commands of the tab Slides change
    Q_INVOKABLE void goToSlide(int slide);
    // PDFs: the option chosen, from 0, in the combo box or list box tapped (format's fieldOptions)
    Q_INVOKABLE void chooseFieldOption(int index);
    // Spreadsheets, while editing: the cells from column c1, row r1 to column c2, row r2 (from 0)
    // selected, the first the active one; its new content, as typed (text, a number, or a formula
    // starting with =); what the selected cells hold emptied
    Q_INVOKABLE void selectCells(int c1, int r1, int c2, int r2);
    Q_INVOKABLE void setCellText(const QString &text);
    Q_INVOKABLE void clearCells();
    // The selected cells, while editing: {col, row, c1, r1, c2, r2, name, text}, as
    // TextSelection::Cells; empty for none
    QVariantMap cells() const;
    // The names of a spreadsheet's functions, for formulas, sorted; once editing has started
    QStringList functions() const { return m_functions; }
    // PDFs: a drawn signature, a PNG file which then is the document's; drawn: the part drawn on,
    // in its pixels. It goes on the page width mm wide, centred on place. False if it can't
    // Where the signature page saves what was drawn, for addSignature()
    Q_INVOKABLE QString signatureFile() const;
    Q_INVOKABLE bool addSignature(const QString &path, const QRectF &drawn, const QPointF &place, qreal width);
    // Where the next empty required field is after place (as DocumentPlace's): its top, or the
    // first one's after the last. -1: there is none
    Q_INVOKABLE double nextRequiredField(double place) const;

    // Into the file, after what was asked before; saved() follows. A file the engine can't write
    // (.doc) gets a .docx beside it instead, which is the document's file from then on
    Q_INVOKABLE void save();
    // Unsaved work is kept: a copy, written a while after a change and when the app goes to the
    // background. It goes when the document is saved, or closed unchanged
    // When there is a copy of that document's unsaved work; invalid if there is none
    Q_INVOKABLE QDateTime recoveryTime(const QString &path) const;
    Q_INVOKABLE void discardRecovery(const QString &path);
    // Opens the copy of the unsaved work in place of the file, as changed
    Q_INVOKABLE int restore(const QString &path, const QString &password = QString());
    // The documents with unsaved work, the newest first
    QStringList recoveredFiles() const;
    // Now, if there are changes since the last copy
    Q_INVOKABLE void keepWork();

    // A copy in folder, in that format ("docx", "odt", "rtf", "txt", "pdf"); the document stays
    // as it is. name.format, or name (2).format, ... copySaved() follows
    Q_INVOKABLE void saveCopy(const QString &folder, const QString &name, const QString &format);
    // A PDF beside the file
    Q_INVOKABLE void exportPdf();
    // Whether it was opened with one, or was given one
    bool hasPassword() const { return m_hasPassword; }
    // Office Open XML: the format that keeps one
    bool canSetPassword() const;
    // From the next saving on; "" for none. The document counts as changed
    Q_INVOKABLE void setPassword(const QString &password);
    // An empty text document, name.docx or name.odt (format) in folder (name (2).docx, ...).
    // Returns its path, or ""
    Q_INVOKABLE QString newDocument(const QString &folder, const QString &name, const QString &format = QStringLiteral("docx")) const;

    // The format of the text at the cursor, or of the selected text, while editing: known (bool:
    // there is one), bold, italic, underline, strikeout, caps, smallCaps (bool), baseline (Baseline), font
    // (string), size (points), color ("RRGGBB", "" for automatic) and highlight ("RRGGBB", ""
    // for none). A selected text with more than one font has "" for it, and 0 for more than one size.
    // Of the paragraph: style (its name), align (Align), list (List), lineSpacing (a multiple of the
    // line's height; 0 for another kind of spacing), spaceBefore and spaceAfter (points), firstLine
    // (mm; less than 0: hanging), rtl (bool) and shading ("RRGGBB", "" for none)
    QVariantMap format() const;
    // The commands of a tab ("home"), in their order: name, group, type (CommandType), text, icon
    // (a file in qml/icons, or "") and columns (of the ribbon's eight). Texts in the app's language
    Q_INVOKABLE QVariantList commands(const QString &tab) const;
    // For each command, by its name: on (bool), value (what format has) and enabled
    QVariantMap commandState() const;
    // Does one, while editing. value: a bool for a toggle; a string or a number for a choice, as
    // format has it; "RRGGBB", "theme:N" or "" for a colour. Returns false if that isn't possible
    Q_INVOKABLE bool run(const QString &command, const QVariant &value = QVariant());
    // The document's own colours, "RRGGBB": ten in each row, the first ones as they are and then
    // lighter and darker. "theme:N" is the Nth
    QStringList themeColors() const { return m_themeColors; }
    // The document's paragraph styles, when editing starts
    QStringList styles() const { return m_styles; }
    // TextEdit::listKinds()
    QStringList listKinds() const { return TextEdit::listKinds(); }
    // Pictures of choices, such as "tableStyles", while editing: previews() has them by kind, a
    // list of {id, name, source (an image's address, "" until it is drawn)}. Asked for again,
    // they are drawn again, the old ones shown in the meantime. width: in pixels
    Q_INVOKABLE void askPreviews(const QString &kind, int width);
    QVariantMap previews() const { return m_previews; }
    // The fonts the engine has, and those the document uses; sorted. They come when editing starts
    QStringList fonts() const { return m_fonts; }
    QStringList documentFonts() const { return m_documentFonts; }

    // Stops the engine's thread. Returns false if it is still busy after timeoutMs: the
    // engine can't be interrupted after the conversion. The process must then end with _exit().
    bool stop(int timeoutMs);

signals:
    void changed();
    void currentSheetChanged();
    void tilesDrawn();
    // pageNumber: from 0. area: on that page, parts of its width and height. The link leads to an
    // address or, if that is empty, to a place in the document
    void linkFound(int pageNumber, const QRectF &area, const QString &address, qreal goal);
    // The place to show after the pages changed, as DocumentView.placeAt().y
    void navigated(qreal at);
    void mobileViewChanged();
    // pages (-1 in mobile view), words, paragraphs, symbols, symbolsWithSpaces
    void wordsCounted(const QVariantMap &counts);
    // For DocumentView and SheetView
    void pagesChanged(const QVector<int> &pages);
    void tileDrawn(const TileKey &tile, const QImage &image);
    void editingChanged();
    void selectionChanged();
    void fontsChanged();
    void functionsChanged();
    void previewsChanged();
    void copied(const QString &text);
    void savingChanged();
    // result: SaveResult. fileName: the file's, another one if it couldn't be written as it was
    void saved(int result, const QString &fileName, bool otherFile);
    // Each time the document was saved to its file (not a copy), with the whole path
    void fileSaved(const QString &path);
    void recoveryChanged();
    // result: SaveResult
    void copySaved(int result, const QString &fileName);

private slots:
    void onOpening(int id);
    void onOpened(int id, const DocumentInfo &info);
    void onChanged(int id, const DocumentInfo &info);
    void onSheetShown(int id, const DocumentInfo &info);
    void onPagesChanged(int id, const QVector<int> &pages);
    void onTileDrawn(int id, const TileKey &tile, const QImage &image, int ms);
    void onLinkFound(int id, int page, const PageLink &link);
    void onWordsCounted(int id, const QVariantMap &counts);
    void onHeadingsRead(int id, const QVariantList &headings);
    void onFailed(int id, OpenError error, const QString &details);
    void onEdited(int id, const TextSelection &selection, bool answer);
    void onCopied(int id, const QString &text, const QString &internal);
    void onFunctionsRead(int id, const QStringList &names);
    void onFontsRead(int id, const QStringList &fonts, const QStringList &documentFonts, const QStringList &styles,
                     const QStringList &themeColors);
    void onSaved(int id, const QString &path, SaveError error, bool copy, bool recovery);
    void onPreviewsListed(int id, const QString &kind, int round, const QVariantList &items);
    void onPreviewDrawn(int id, const QString &kind, int round, int number, const QImage &image);
    void onCopyTimer();
    void sendRequests();

private:
    void reset(State state);
    // Asked for after the edits before them
    void sendQuestions();
    void setInfo(const DocumentInfo &info);
    void askForSheet();
    void sendSoon();
    int openFile(const QString &file, const QString &path, const QString &password, const TextOptions &text, bool editPdf = false);
    void ask(const TextEdit &edit);
    void sendEdit();
    void markRestored();
    bool isPossible(const Command &command) const;

    struct Request
    {
        QObject *view;
        int priority;
        QVector<TileKey> tiles;
    };

    const QString m_marker;
    QThread m_thread;
    EngineWorker *m_worker;
    bool m_engineStarted = false;
    int m_lastId = 0;
    int m_id = 0; // 0: none
    State m_state = Closed;
    Error m_error = NoError;
    Kind m_kind = Unknown;
    QString m_fileName;
    QString m_crashedFile;
    DocumentInfo m_info;
    int m_sheet = -1;
    int m_askedSheet = -1; // the worker is switching to it
    QElapsedTimer m_time;
    QVector<Request> m_requests; // one for each view
    bool m_sending = false;
    int m_tilesReceived = 0;
    int m_drawingTime = 0; // of all
    int m_longestDrawingTime = 0;
    int m_openingTime = 0;
    int m_layoutTime = 0;
    bool m_editing = false;
    TextSelection m_selection;
    QStringList m_fonts;
    QStringList m_functions;
    QStringList m_documentFonts;
    QStringList m_styles;
    QStringList m_themeColors;
    QVariantMap m_previews;
    QVariantList m_headings;
    bool m_headingsWanted = false;
    bool m_wordsWanted = false;
    bool m_mobileView = false;
    QHash<QString, int> m_previewRounds; // the last one listed of each kind
    QVector<TextEdit> m_edits; // to send
    bool m_editSent = false; // and not answered yet
    bool m_slideFollowed = false; // a slide command was sent: its answer goes to the current slide
    QString m_copiedText;
    QString m_copiedInternal;
    QString m_path;
    const QString m_templates; // runtime/empty/: new.docx and new.odt
    bool m_hasPassword = false;
    bool m_readOnly = false;
    QString m_password; // of the open file, for editPdf()
    // The pen of PDFs, for the next time it is on
    QString m_penColor = QStringLiteral("2962FF");
    double m_penWidth = 1; // mm
    Recovery m_recovery;
    bool m_restoring = false; // until the engine counts it as changed
    bool m_restoreMarked = false; // asked for that
    bool m_saving = false;
    QString m_savingFrom; // the file before saving: another one, perhaps
    QString m_copyingFor; // the document whose copy is being written
    bool m_changed = false; // since the last copy of the work
    QElapsedTimer m_lastChange;
    QTimer m_copyTimer;
};
