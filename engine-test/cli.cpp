// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only
//
// Runs the engine test from a terminal, for trying it on a computer and in CI.
// Usage: engine-test <install dir> <work dir> [--jitless]

#include "engine_test.h"

#include <cstdio>
#include <cstring>

int main(int argc, char *argv[])
{
    if (argc < 3)
        return 2;
    const bool jitless = argc > 3 && std::strcmp(argv[3], "--jitless") == 0;
    return engine_test_run(argv[1], argv[2], jitless, [](const char *line, void *) {
        std::puts(line);
        std::fflush(stdout);
    }, nullptr) == 0 ? 0 : 1;
}
