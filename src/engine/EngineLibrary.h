// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The engine's library (engine/engine_api.h), loaded at run time. Use it on one thread.

#pragma once

#include "engine_api.h"

#include <QString>

class EngineLibrary
{
public:
    // Returns false and sets error if the library or one of its functions is missing
    bool load(const QString &installDir, QString *error);

    decltype(&fo_start) start = nullptr;
    decltype(&fo_open) open = nullptr;
    decltype(&fo_close) close = nullptr;
    decltype(&fo_page_count) pageCount = nullptr;
    decltype(&fo_page_size) pageSize = nullptr;
    decltype(&fo_draw) draw = nullptr;
    decltype(&fo_set_pdf_editing) setPdfEditing = nullptr;
    decltype(&fo_finished_pages) finishedPages = nullptr;
    decltype(&fo_contents) contents = nullptr;
    decltype(&fo_links) links = nullptr;
    decltype(&fo_execute) execute = nullptr;
    decltype(&fo_save) save = nullptr;
    decltype(&fo_set_password) setPassword = nullptr;
    decltype(&fo_last_error) lastError = nullptr;
    decltype(&fo_convert) convert = nullptr;
};
