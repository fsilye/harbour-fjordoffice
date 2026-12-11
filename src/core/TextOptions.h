// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// How to read a plain text file (txt, csv, tsv), which doesn't say it itself.

#pragma once

#include <QMetaType>

struct TextOptions
{
    // The engine's own numbers: encoding is a place in core's UnicodeConverter_Encodings.h
    // (46: UTF-8), delimiter one of x2t's TCsvDelimiter (1 tab, 2 semicolon, 3 colon, 4 comma,
    // 5 space). -1: to guess; of an open document: it has none
    int encoding = -1;
    int delimiter = -1;

    bool isValid() const { return encoding >= -1 && encoding < 54 && delimiter >= -1 && delimiter <= 5; }
};

inline bool operator==(const TextOptions &a, const TextOptions &b)
{
    return a.encoding == b.encoding && a.delimiter == b.delimiter;
}

Q_DECLARE_METATYPE(TextOptions)
