// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only
//
// The engine test of stages 1 and 2. A C interface, so that the app can load the library at
// run time and show the loader's message when a library or symbol is missing on the phone.

#pragma once

extern "C"
{
    // A line of the log, as it is written. Called on the thread of engine_test_run.
    typedef void (*engine_test_log)(const char *line, void *user);

    // Runs every step; returns the number of failed steps. installDir has runtime/ and samples/
    // (read-only), workDir gets runtime/, results/ and test.log. With jitless set, V8 makes no
    // machine code. Call it once per process.
    int engine_test_run(const char *installDir, const char *workDir, int jitless,
                        engine_test_log log, void *user);
}
