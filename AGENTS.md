# Rules for this project

## Facts

- **What:** FjordOffice (`harbour-fjordoffice`), a port of the Euro-Office mobile editors to Sailfish OS, aarch64 only. Plan: `docs/OUTLINE.md`, `docs/ROADMAP.md`, `docs/STAGES-1-6.md`.
- **Licence:** AGPL-3.0-only. Every source file starts with the copyright line and the SPDX line. Keep `NOTICE`, the About page and the licence texts (`tools/make-payload.sh`) complete: ONLYOFFICE's additional terms ask for the origin, a notice of modification with its date, and the licence to be easy to find in the app.
- **Names:** "Euro-Office" and "ONLYOFFICE" only to say what the app is based on. ONLYOFFICE's artwork isn't used.
- **Look:** as native as possible, Euro-Office meets Sailfish OS: Silica components and patterns and the system's icons; Euro-Office's icon (`tools/render-icon.py`; its symbol is Google's, Apache-2.0) and document colors (`DocumentIcon`). No look of our own and no fjord theme.
- **Toolchain:** Qt 5.6, C++17, Silica, CMake. No `QStringView`, `QRandomGenerator` or `QOverload`.
- **Versions:** roadmap stage N is version 0.N, fixes are 0.N.1, 0.N.2. Each updates `Version:` in `rpm/harbour-fjordoffice.spec` and adds an entry at the top of `rpm/harbour-fjordoffice.changes`.
- **Texts:** English with `qsTr()`, and Norwegian Bokmål, Danish, Swedish, Finnish, German, French and Hungarian; all files in `translations/`, one per language, and a `Comment[xx]` line for each in the `.desktop` file.
- **Sailjail:** ask only for permissions that are used. The app writes only to its own folders (`io.github.fsilye/harbour-fjordoffice`) and the ones it has permission for. Harbour accepts only unversioned `Requires:`.

## Layout

| Path | Contents |
|---|---|
| `src/` | The app's C++; `src/engine/` is what touches the engine |
| `src/view/` | `DocumentView`, the item that shows the pages, and `SheetView` with `SheetHeadings`, which show a spreadsheet's sheet; `src/core/PageLayout` and `SheetLayout` are where pages and cells are |
| `src/platform/` | `FileOpener`, which receives documents from other apps |
| `qml/` | `pages/`, `components/`, `cover/` |
| `engine/` | `libfjordengine.so`: the engine behind a C interface (`engine_api.h`), its runtime folder, and the converter's process (`conversion.h`). Built on Linux, not in the Sailfish SDK |
| `engine-test/` | Opens, draws, edits and saves the samples with the engine, and measures it; in the pipeline |
| `tests/` | Tests of `src/` with the real engine, on Linux with Qt 5; `files/contents.djvu` was made with `engine-test/make-contents.py --djvu`; `make-bad-files.py` makes the damaged files for `tst_badfiles` (or give it a directory in `$BAD_FILES`) |
| `patches/` | Our changes to Euro-Office's code, as few as possible |
| `tools/` | Fetching, packing and testing; `render-icon.py` draws the icons |
| `tools/third-party-sources.txt` | The libraries inside core's prebuilt package and V8, for the source archive. `make-source-archive.sh` compares it with core's scripts and fails if they differ: correct it after changing `CORE`, and `tools/licenses/v8-parts.txt` after a new V8 |
| `versions.env` | The upstream commits and checksums. Change them together |
| `payload/` | The ready-made engine, put here by the build; not in git |

## The engine in the app

- `DocumentController` (QML: `openDocument`) asks, `EngineWorker` on its own thread does the work. Nothing else may call the engine, and nothing may wait for it.
- One document at a time. `open()` returns a number, and `close(number)` does nothing once another document is open: a page that goes away may say so late.
- x2t converts in a process of its own: the app's program started with `--convert <task file>` (`Converter`), with a memory limit. Damaged files make x2t crash, run forever or fill the memory. If that process can't be started, x2t runs in the app.
- The engine looks into old Office containers (`.doc`, encrypted files) inside the app before that, and bad ones crash it or fill the memory there too. `CompoundFile` refuses damaged ones, and the other process tries the rest first (`--check`).
- Passwords: `open()` takes one, and nothing keeps it. x2t gets it in a file in the cache folder that is deleted at once, and so is the decrypted copy after opening. `CommonPassword` in `engine_api.cpp` is for files that only are write-protected; without it the editor doesn't load them, and they look empty. The samples' password is "fjord". Core can't open encrypted `ott`, `ots` and `otp`, nor some old or unusual kinds of encryption.
- Text files: the engine guesses encoding and delimiter (editors-engine's `TextFile`), `TextOptions` has its numbers, and `TextOptionsDialog` lets the user choose others; the document is opened again then. `RecentFiles` keeps the choice.
- Cancelling kills the converter. What comes after it, loading the document in JavaScript, can't be interrupted; its result is dropped. If that still runs when the app is closed, the process ends with `_exit()`.
- `opening` in the app's data folder names the document until it is laid out; if it is there at the start, the app crashed.
- Drawing: `DocumentView` asks for the tiles near the screen, the most urgent first, and each new list replaces the one before. With several views, `DocumentController` puts their lists together by `priority`. The worker draws one at a time and looks for a new list in between. Drawing a small part of a page takes the engine nearly as long as all of it, so tiles are large (`TileKey::Edge`) and previews in low resolution gain nothing.
- Zoom: `DocumentZoom` (no Silica, so that the tests load it) changes the `zoom` of a `DocumentView` or `SheetView` and keeps the place under the fingers. While `zooming` only a page's tiles of zoom 1 are drawn, and none of a sheet. Those stay under the sharp ones; tiles of other sizes are stretched, and go when the screen is sharp. `PinchArea`'s `pinch.active` works only with a target.
- Spreadsheets: the engine shows one sheet at a time, as page 0, and a `TileKey` has the sheet's place in `DocumentInfo::sheets` as its page. `setCurrentSheet()` asks for another, `info().sheet` is the one that is there. Boundaries of columns and rows are in mm; everything uses the scale of the rounded width (`SheetLayout`), as the engine does, so that cells, headings and tiles meet.
- A sheet's drawing time follows the number of cells, so its tiles are small (`TileKey::SheetEdge`). `KeepFonts` in `engine_api.cpp` makes it three times as fast; compare pictures before and after changing it. Text is measured the first time a row is drawn, 64 rows at a time, and rows without a height in the file may grow then: `EngineWorker::measureRows` does it before drawing and sends the new boundaries, and `SheetView` keeps the row at the top in place (`shifted`).
- Presentations: `Slides` is a ListView with a `DocumentView` for each slide (`page`), and `SlideStrip` one of small ones, drawn last; neither has Silica. A ListView moves where its contents start (`originX`) when the slides get another width. Silica hides its own way back where `backNavigation` is false, so `Presentation` has a button in the header.
- PDF, XPS and DjVu files don't go through `sdkjs` but through editors-engine's `DrawingDocument` (`fo_finished_pages()`, `DocumentInfo::finished`): no JavaScript, no layout, no converter. Editing PDFs will need `sdkjs`; opened that way, only a PDF's first page was there. `fo_contents()` and `fo_links()` are for these files alone. `EngineWorker::findLink` reads a page's links when it is first tapped, and `PageLinks` decides which one was meant and which addresses may leave the app: web and mail only, and `LinkDialog` shows them first.
- Links, what core leaves to us: areas in points (PDF), pixels (DjVu) or 96ths of an inch (XPS); XPS links are there only after the page was drawn; areas on turned PDF pages have to be turned too. Core drops XPS links to a place that the contents list has as well, and the DjVu entries that name a page by its file.
- Going somewhere: `DocumentPlace.go()` and `back()`; `ContentsPage` chooses, `PageNumber` opens it.
- `SheetView` is as large as the screen and lies under a transparent Flickable (`Spreadsheet.qml`), which only says how far the sheet is scrolled: positions far down a sheet are too large for the graphics chip's numbers, and Silica's menu and scroll bars have to be above the cells.
- Drawing can't be interrupted either. `LimitCurves` in `engine_api.cpp` stops the one case known to run forever.
- `engine/drawing_limits.cpp` replaces two functions inside core's `libgraphics.so`, through the symbol table: coordinates far outside the page overflowed there and crashed, on arm64 only. It needs the app to load `libfjordengine.so` first and core to keep exporting `add_vertex`; `tst_badfiles` on arm64 shows if that stops working. So a green amd64 build doesn't say the phone is fine.
- Selection and editing, text documents only: `TextEdit` makes the JavaScript of one step (`eoEngine.mouse`, `select`, `copy`, `cut`, `paste`), `TextSelection` reads the areas, ends and cursor from `getState()` and `GetSelectionBounds()`. `DocumentController` sends one step at a time and lets a newer drag replace one that waits. While not editing, the document has the View restriction, so the engine itself refuses cut and paste. `select` throws for places outside a page, so places are kept inside one.
- On screen: `SelectionView` paints the areas, `TextSelection.qml` the cursor and handles (no Silica, for the tests), `EditBar` the buttons. Holding a finger in `DocumentZoom` (`holdable`) starts a selection; the handles and the hold keep the Flickable from taking the finger (`preventStealing`), and scroll at the edges.
- Typing: `DocumentInput` (in `TextSelection.qml`) takes the keyboard's `QInputMethodEvent`s and keys and makes `TextEdit::Type` and `Key` of them; the engine composes the word as sdkjs' composite input (`eoEngine.setComposingText`, `commitText`), so suggestions replace it instead of adding to it. Replacing text before the cursor is done with arrow keys and Backspace. The keyboard sees the cursor's paragraph (`ImSurroundingText`, read by `TextSelection::boundsScript()`) without the word it composes. Before a tap moves the cursor, `finishWord()` tells the keyboard its word is done. `DocumentController` sends all edits that came while the engine was busy at once. `tst_document` types as the keyboard does; what the real keyboard sends can only be tried on the phone.
- Saving: `fo_save` (editors-engine's `Document::Save`, x2t in the converter's process) writes `.<name>.saving` beside the file, which then takes its place by `rename()` after `fsync()` (`EngineWorker::saveTo`); permissions are kept. Saving is a `TextEdit::Save` in the queue of edits, so it comes after what was typed. Formats the engine can't write (`.doc`) get `<name>.docx` beside them, which becomes the document's file. The engine counts a document as unchanged after saving, and after `asc_setRestriction` and opening: what must stay changed is set again (`SetDocumentModified(true)`).
- Unsaved work: `Recovery` keeps a `.docx` copy for each document in the app's data folder, written 30 s after a change once typing pauses (`keepWork()`), when the app goes to the background, and before saving on leaving (`leave()`). Saving deletes it; `restore()` opens the copy as the document, changed. `DocumentPage` asks before opening a document that has one, `StartPage` names them.
- File menu (`FilePage`): copies are a `TextEdit::Save` with `on` (a copy): `EngineWorker::saveTo` puts back the engine's modified and password flags afterwards, since the engine counts the document as saved after writing any file. A PDF goes through the same (`Document::Save` with "pdf"). `fo_set_password` sets the password for the next saving (Office Open XML only; `canSetPassword`). New documents are copies of the engine's `runtime/empty/new.docx`. Sharing uses `Sailfish.Share`'s `ShareAction`, after saving.
- Text format: `TextEdit::Format` runs the engine's toolbar commands (`eoEngine.setBold`, `setFontName`, `setTextColor`, `setHighlight`, ...), after finishing the word the keyboard composed. `TextFormat` reads the format at the cursor from the engine's state: bold, italic and underline from `interface` (sdkjs' `asc_on*` callbacks), the rest from `format`; `DocumentController.format` has it for QML, only while editing. The engine's highlighter marks only selected text, so `TextFormatPage` offers it only then. The fonts are those of the engine's font index (`eoEngine.getFonts()`), read when editing starts.
- The engine runs from a folder of links under `~/.local/share` (`engine/runtime_folder.h`), renewed when the build changes.

## Files

- `RecentFiles` (QML: `recentFiles`) keeps the list in `recent.json` in the app's data folder, with the place in each document: the page and the part down it (`DocumentView.placeAt().y`), or for a spreadsheet the sheet and the part down that. Only documents that did open get in, and the samples don't. `DocumentPlace` and, for sheets, `SheetPlace` go to the place and tell where it is; they have no Silica either.
- Other apps: `MimeType` in the `.desktop` file, and `X-Maemo-Service`, `-Object-Path` and `-Method` name a D-Bus method that gets a list of addresses. Sailfish OS calls it for a tap on the icon too, with an empty list, and `ExecDBus` starts the app for it. The service has to be `<OrganizationName>.<ApplicationName>`: Sailjail allows no other. `tst_fileopener` calls it with the names in the `.desktop` file. A new kind of file belongs both there and in `DocumentInfo`.
- Sailjail hides what is outside `Permissions`, so such a file seems not to exist. `checkFile()` says `NoAccess` for it; change the folders there together with `Permissions`.

## Building

- Let GitHub Actions build. Upstream's parallel `sdkjs` build needs more memory than a 16 GB laptop has to spare.
- The engine must not need a newer glibc or libstdc++ than the phone has; `tools/make-payload.sh` checks it.
- Give the engine absolute paths: it keeps them in links and the font index.
- `LC_NUMERIC` must be `C` in the app: the engine reads numbers with a decimal point.
