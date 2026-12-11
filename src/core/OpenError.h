// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Why a document didn't open, as far as it matters to the user.

#pragma once

#include "DocumentInfo.h"

#include <QMetaType>

enum class OpenError {
    None,
    EngineFailed, // it doesn't start
    NotFound,
    NoAccess, // also if it isn't there, in a folder the app can't see
    Empty,
    NoSpace, // for the temporary files
    NeedsPassword,
    WrongPassword,
    Protected, // in a way the engine doesn't know
    Unsupported,
    TooLarge, // for the memory
    Damaged
};

// From a code of fo_open(), for a file that could be read
OpenError openErrorOf(int code, DocumentInfo::Kind kind);

// What can be found out without the engine. spareBytes: to keep free in cacheDir, beside room
// for the unpacked document
OpenError checkFile(const QString &path, const QString &cacheDir, qint64 spareBytes);

// True if too little space is left there
bool isFull(const QString &cacheDir, qint64 neededBytes);

Q_DECLARE_METATYPE(OpenError)
