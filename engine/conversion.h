// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Converting documents with x2t, core's converter. A damaged file can make it crash, run forever or
// fill the memory, so it runs in a process of its own that can be stopped: the app's program,
// started with other arguments (fo_convert in engine_api.h).

#pragma once

#include <string>

namespace conversion
{
    enum class Failure {
        None,
        Cancelled,
        Crashed,
        OutOfMemory
    };

    // What the program can be asked to do, with the file as its second argument
    constexpr char Convert[] = "--convert"; // an x2t task
    constexpr char Check[] = "--check";

    // The program that calls run(). Without one x2t runs in this process.
    __attribute__((visibility("default"))) void setProgram(const std::string &path);

    // Before opening a document. cancelled is asked again and again while a conversion runs.
    // tempDir: for the converter's own temporary files.
    __attribute__((visibility("default")))
    void prepare(const std::string &tempDir, bool (*cancelled)(void *context), void *context);

    // Why the conversions since prepare() gave no result, if not by a code of x2t
    __attribute__((visibility("default"))) Failure failure();

    // Before it converts, core looks in this process what kind of file it has. For old Office
    // containers (.doc, encrypted files) that can crash or fill the memory like a conversion, so
    // this tries it in the other process first. If it returns false, failure() says why.
    __attribute__((visibility("default"))) bool survives(const char *path);

    // In the process for it: limits its memory, and does the action. Returns its exit code.
    __attribute__((visibility("default"))) int run(const char *action, const char *file);
}
