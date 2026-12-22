// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The engine as the app sees it. A C interface in a library of its own (libfjordengine.so), which
// the app loads when the first document is opened: the app starts quickly, and can say so when
// the engine doesn't load.
//
// One document at a time. Every call must come from the same thread.

#pragma once

extern "C"
{
    enum
    {
        FO_OK = 0,
        FO_ERROR = -1,
        FO_CANCELLED = -2,
        FO_CRASHED = -3,       // the converter did, on this document
        FO_OUT_OF_MEMORY = -4, // the converter needed more than it may use
        FO_UNKNOWN_FORMAT = 82, // x2t's codes
        FO_DRM = 85,            // protected in a way x2t doesn't know
        FO_NEEDS_PARAMETERS = 89, // not a document: x2t takes it for plain text
        FO_NEEDS_PASSWORD = 90, // encrypted, and no password
        FO_WRONG_PASSWORD = 91
    };

    // Prepares dataDir (see runtime_folder.h) and starts the engine; once per process. installDir
    // has the installed runtime/. buildId changes with every build of the app. converter: the program
    // that calls fo_convert(), or "" to convert in this process.
    int fo_start(const char *installDir, const char *dataDir, const char *buildId, const char *converter);

    // Opens a document, after closing the one before. tempDir is for this document only.
    // password: "" for none. language: the user's ("nb-NO"), for guessing a text file's encoding.
    // encoding and delimiter, only for text files: numbers of x2t's (src/core/TextOptions.h), or -1
    // to guess. cancelled is asked while the document is converted, which stops when it returns
    // true. Returns FO_OK or why not.
    int fo_open(const char *path, const char *tempDir, const char *password, const char *language,
                int encoding, int delimiter, bool (*cancelled)(void *context), void *context);
    void fo_close();

    // Whether PDFs opened from now on can be edited: in sdkjs' PDF editor (editors-engine's pdf.js),
    // which needs the name to end in ".pdf". Otherwise, as at the start, they are finished pages
    void fo_set_pdf_editing(int on);

    // Whether the file has finished pages: PDF, XPS or DjVu. There is no JavaScript then, and nothing
    // is laid out; only these have fo_contents() and fo_links()
    int fo_finished_pages();

    int fo_page_count();
    // In millimetres; 0 x 0 for a page that isn't there
    void fo_page_size(int page, double *width, double *height);

    // Draws a part (x, y, width, height) of a page that is pageWidth x pageHeight pixels as a whole.
    // pixels: 4 bytes each, blue first, no padding between rows. Returns 1, or 0 if it can't
    int fo_draw(int page, int pageWidth, int pageHeight, int x, int y, int width, int height, unsigned char *pixels);

    // The file's contents list (bookmarks), a line for each entry, with tabs between: its level from 1,
    // the page from 0, how far down the page in mm, and the title. Until the next call, as the next two
    const char *fo_contents();

    // The links on a page: left, top, width and height of its area in mm, the page it leads to from 0
    // (-1: none) and how far down that one, and the address if it leads out of the file
    const char *fo_links(int page);

    // Writes the document with its edits to path, in the format of extension ("docx", "odt", "rtf",
    // "txt", ...), converted in the converter's process; tempDir is for that. An encrypted document
    // keeps its password. Returns FO_OK, x2t's code, FO_CRASHED, FO_OUT_OF_MEMORY, or FO_ERROR for
    // a format the engine can't write ("doc") and for PDF, XPS and DjVu files opened as finished pages.
    int fo_save(const char *path, const char *extension, const char *tempDir);

    // The password the document is saved with from now on; "" for none. It counts as changed then
    void fo_set_password(const char *password);

    // Runs JavaScript in the document; returns its result if that is a string, until the next call
    const char *fo_execute(const char *script);

    // What went wrong in the last call that failed by an exception, for the log
    const char *fo_last_error();

    // In a process of its own, started with these two arguments ("--convert" or "--check", and a
    // file): does that and returns the process' exit code. Needs no fo_start().
    int fo_convert(const char *action, const char *file);
}
