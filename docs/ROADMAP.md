# FjordOffice roadmap: 51 stages to a full port

Target: Jolla Phone (2026), Sailfish OS, aarch64 only. See [OUTLINE.md](OUTLINE.md) for the architecture, licence and risks.

## What "full port" means

Everything the Euro-Office Android app does in `MobileEditors` commit `a635d1b` (8 December 2026), with a Sailfish interface.

Left out, because the Android app hides it or it belongs to ONLYOFFICE's own servers: Dropbox, OneDrive, Google Drive, kDrive, other WebDAV servers, portals, rooms and form-filling roles.

## How to read it

- **Version:** stage 4 is the first app, version 0.4. After that stage N gives version 0.N, and fixes give 0.N.1, 0.N.2. Stage 51 is 1.0.
- **Size** compares stages with each other: S, M or L. It is not a time estimate.
- A stage is done when its test passes **on the phone**, inside the sandbox, with English and Norwegian texts in place.

## A. Foundation

Details: [STAGES-1-6.md](STAGES-1-6.md).

| # | Stage | Done when | Size |
|---|---|---|---|
| 1 | Engine on the phone | `eo-render` turns a docx into a picture from the terminal | M |
| 2 | Engine in the sandbox: JIT, conversion inside the process, speed, memory. **Go or no-go** | The same works under Sailjail, with measurements for a 1-page and a 95-page file | M |
| 3 | Build pipeline: pinned commits, checked `core` package, `sdkjs` built in CI | One CI run makes an aarch64 RPM and the matching source archive | L |
| 4 | App skeleton: start page, cover, About page with AGPL and ONLYOFFICE notices | The RPM installs and starts from the app grid | S |
| 5 | Engine inside the app: engine thread, writable runtime folder, font index | The app opens a sample and shows its page count without freezing | L |
| 6 | Errors and robustness: messages, crash handling, cancelling, clean-up | Damaged and unsupported files give a message, not a crash | M |

## B. Viewer

| # | Stage | Done when | Size |
|---|---|---|---|
| 7 | Page view: tiles, cache, scrolling | A 95-page document scrolls smoothly | L |
| 8 | Zoom: pinch, double tap, sharp redraw | Text is sharp at every zoom level | M |
| 9 | Local files: picker, recent files, opening from other apps | A document tapped in the file manager opens in the app | M |
| 10 | Spreadsheet view: grid, headings, sheet tabs | A large xlsx scrolls both ways with headings in place | L |
| 11 | Presentation view: slides and slide strip | A pptx can be browsed slide by slide | S |
| 12 | PDF, XPS and DjVu: pages, contents, links, go to page | The contents list and links lead to the right page | M |
| 13 | Protected files and plain text: password, encoding, delimiter | An encrypted docx and a semicolon csv open correctly | S |

**Usable from here:** an office viewer. First public test release.

## C. Text documents

| # | Stage | Done when | Size |
|---|---|---|---|
| 14 | Cursor and selection: handles, copy, cut, paste | Text can be copied to and from another app | L |
| 15 | Typing with the Sailfish keyboard, including suggestions | Norwegian and Finnish text comes out right, with no doubled words | L |
| 16 | Saving: undo, redo, safe replace, recovery after a crash | A killed app offers the unsaved work again | M |
| 17 | File menu: new from template, save a copy, export as PDF, share, set a password | Each works, and the copy opens in desktop Euro-Office | M |
| 18 | Text format: font, size, styles of letters, colours, highlight | The toolbar always shows the format at the cursor | M |
| 19 | Paragraphs: alignment, spacing, indents, lists, styles, text direction | A document with headings and multilevel lists can be written | L |
| 20 | Ribbon: one list of commands, a row above the keyboard, the ribbon in the keyboard's place with the tab Home, landscape | All of stages 18 and 19 works from the ribbon, with the document in sight | L |
| 21 | Tables: insert, rows, columns, merge, split, styles; the tabs Insert and Table; find a command | A table can be built and changed | M |
| 22 | Pictures: from the gallery and the camera; move, resize | A photo lands in the document and survives saving | M |
| 23 | Page layout: size, margins, breaks, headers, footers, page numbers | A report with a different first page can be set up | M |
| 24 | Find and replace, navigation, word count, mobile view | Replace all works, and mobile view fits text to the screen | M |
| 25 | Footnotes, endnotes, table of contents, links | Notes renumber and the contents list updates | M |

**Usable from here:** a word processor. Compare with upstream and update the pinned commit.

## D. PDF

See [PDF-EDITING.md](PDF-EDITING.md) for how. PDFs open in the viewer as before; Edit opens them again in sdkjs' PDF editor.

| # | Stage | Done when | Size |
|---|---|---|---|
| 26 | Annotate: edit mode for PDFs; highlight, underline, strike out, pen, eraser, text boxes; delete; save and recovery | Another PDF reader shows the annotations | M |
| 27 | Forms and signature: text fields, check boxes, radio buttons, lists, required fields, drawn signature | A form can be filled in, signed and shared | M |
| 34 | Edit: page text, pictures, shapes; add, delete and turn pages (after section E) | The changed PDF opens correctly elsewhere | M |

## E. Nextcloud

Moved ahead of the last PDF stage (now 34). The login is Nextcloud's own Login Flow v2 in the web browser, so single sign-on works; FjordOffice gets an app password and never sees the user's own one. Only Nextcloud's public APIs are used (WebDAV and OCS).

| # | Stage | Done when | Size |
|---|---|---|---|
| 28 | Log in from Settings, browse folders, open documents read-only | The user's files are listed after a browser login, and a document opens | M |
| 29 | Edit and save back; detect conflicts | A file changed elsewhere is never overwritten silently | M |
| 32 | File management: create, upload, rename, move, copy, delete; search and sorting | Each change shows on the server | M |
| 33 | Several accounts, and app lock with a PIN | Two servers can be used side by side | S |

## F. Spreadsheets

Stage 31 was moved ahead of the rest of Nextcloud in December 2026, at the user's wish, as presentations were: cells can be edited right after presentations. Stages 31 to 33 moved one down; 35 to 41 stayed.

| # | Stage | Done when | Size |
|---|---|---|---|
| 31 | Cell editing: values, formulas, function list, ranges; new spreadsheets; copies as ods and csv (moved ahead) | A budget with SUM and IF can be made and recalculates | L |
| 35 | Cell format: number formats, cell styles, fill, borders, alignment, wrap | Dates, currency and percent show correctly | M |
| 36 | Rows and columns: insert, delete, hide, size, merge, freeze, fill | Headings stay in place while scrolling | M |
| 37 | Sheets: add, rename, move, hide; page setup | A workbook with several sheets survives saving | S |

**Usable from here:** a spreadsheet editor.

## G. Shapes and charts (all editors)

| # | Stage | Done when | Size |
|---|---|---|---|
| 38 | Shapes and text boxes: insert, move, resize, rotate, group, arrange | A simple diagram can be drawn | L |
| 39 | Fill, outline, shadow, opacity, colour picker, theme colours | Gradient, pattern, texture and picture fills work | M |
| 40 | Charts: insert, type, data, data range | A chart follows its cells | M |
| 41 | Chart details and SmartArt: titles, axes, legend, styles | Every chart setting in the Android app is there | L |

Compare with upstream and update the pinned commit.

## H. Presentations

Stage 30 was moved ahead of the rest of Nextcloud in December 2026, at the user's wish: presentations can be edited right after text documents and PDFs. Stages 31 to 41 moved one down then (and 31 to 33 once more for spreadsheets, see section F).

| # | Stage | Done when | Size |
|---|---|---|---|
| 30 | Slides: add, duplicate, move, hide, delete, layouts, text (moved ahead, see below) | A short presentation can be made from nothing | M |
| 42 | Design: themes, backgrounds, colour schemes, slide size, speaker notes | Changing the theme updates all slides | M |
| 43 | Transitions and timing: effects, duration, advance | Settings are kept and shown in desktop Euro-Office | S |
| 44 | Slideshow and presenter view | A presentation plays with its transitions and notes | L |

**Usable from here:** all three editors.

## I. Review and language

| # | Stage | Done when | Size |
|---|---|---|---|
| 45 | Comments: add, reply, resolve, delete, mentions | Comments from desktop can be answered | M |
| 46 | Track changes: record, step through, accept, reject, views | A document with changes from Word can be reviewed | M |
| 47 | Spelling: dictionaries, suggestions, own words, document language | Mistakes are marked in English and Norwegian | M |

## J. Co-editing

| # | Stage | Done when | Size |
|---|---|---|---|
| 48 | Join a session: socket.io client, sign-in, version check, receiving changes | Changes made in a browser show on the phone | L |
| 49 | Edit together: locks, cursors, participants, pictures, reconnecting | Phone and browser edit for an hour, and the saved file has both sides' work | L |

## K. Finish

| # | Stage | Done when | Size |
|---|---|---|---|
| 50 | Polish: settings for fonts and dictionaries, accessibility, physical keyboard, landscape, battery, speed | Works on phones with 8 and 12 GB of memory | L |
| 51 | Version 1.0: compare every feature with Android, Harbour validator, source archive, README | The list of missing features is empty or explained | M |

## Checkpoints

| After | Question |
|---|---|
| 2 | Does the engine run well enough to go on? |
| 15 | Is typing good enough? This is the hardest part of the interface |
| 34 | Is it worth going on with the rest of the spreadsheet and presentation stages, or should text documents get more polish first? |
| 47 | Is co-editing realistic with the servers people use? |

## Still open

- **Printing:** the Android app prints. I have not found a printing service for Sailfish apps, so the plan is to export a PDF and share it.
- **Moving target:** Euro-Office adds features all the time. New ones go on a list and are decided at stages 25, 41 and 51.
- **Co-editing** needs a Nextcloud with the Euro-Office connector and a Document Server to test against.
