// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The converter: this program again, started by the engine for one document (engine/conversion.h).

#pragma once

namespace Converter
{
    // True if the program was started as the converter
    bool requested(int argc, char *argv[]);

    // Converts. Returns the exit code; leave with _exit()
    int run(const char *installDir, char *argv[]);
}
