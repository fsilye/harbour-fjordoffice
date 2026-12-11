// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "Converter.h"
#include "EngineLibrary.h"

#include <cstring>

bool Converter::requested(int argc, char *argv[])
{
    return argc == 3 && (std::strcmp(argv[1], "--convert") == 0 || std::strcmp(argv[1], "--check") == 0);
}

int Converter::run(const char *installDir, char *argv[])
{
    EngineLibrary engine;
    QString error;
    if (!engine.load(QString::fromUtf8(installDir), &error)) {
        qWarning("%s", qPrintable(error));
        return 127; // as a program that can't be started: the app then converts by itself
    }
    return engine.convert(argv[1], argv[2]);
}
