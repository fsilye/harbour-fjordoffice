// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Stands in for the app's program when the engine starts it to convert a document.

#include "engine/Converter.h"

#include <unistd.h>

int main(int argc, char *argv[])
{
    _exit(Converter::requested(argc, argv) ? Converter::run(PAYLOAD_DIR, argv) : 2);
}
