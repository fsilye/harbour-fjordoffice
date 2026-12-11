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
        FO_NEEDS_PASSWORD = 90, // x2t's codes: encrypted, and no password
        FO_WRONG_PASSWORD = 91
    };

    // Prepares dataDir (see runtime_folder.h) and starts the engine; once per process. installDir
    // has the installed runtime/. buildId changes with every build of the app.
    int fo_start(const char *installDir, const char *dataDir, const char *buildId);

    // Opens a document, after closing the one before. tempDir is for this document only.
    // language: the user's ("nb-NO"), for guessing a text file's encoding. Returns FO_OK or why not.
    int fo_open(const char *path, const char *tempDir, const char *password, const char *language);
    void fo_close();

    int fo_page_count();
    // In millimetres; 0 x 0 for a page that isn't there
    void fo_page_size(int page, double *width, double *height);

    // Runs JavaScript in the document; returns its result if that is a string, until the next call
    const char *fo_execute(const char *script);

    // What went wrong in the last call that failed by an exception, for the log
    const char *fo_last_error();
}
