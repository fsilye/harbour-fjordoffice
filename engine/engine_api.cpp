// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "engine_api.h"

#include "Document.h"
#include "conversion.h"
#include "runtime_folder.h"

#include <codecvt>
#include <filesystem>
#include <locale>
#include <string>

namespace fs = std::filesystem;

namespace
{
    // A plain pointer: V8 must not be touched when the process ends and static objects go
    eo::Document *g_document = nullptr;
    std::string g_result;
    std::string g_error;

    std::wstring wide(const char *text)
    {
        return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(text);
    }

    // No exception may leave the C interface
    template <typename Result, typename Function>
    Result guarded(Result onError, Function function)
    {
        try {
            return function();
        } catch (const std::exception &error) {
            g_error = error.what();
        } catch (...) {
            g_error = "unknown exception";
        }
        return onError;
    }
}

int fo_start(const char *installDir, const char *dataDir, const char *buildId, const char *converter)
{
    return guarded(int(FO_ERROR), [&]() -> int {
        conversion::setProgram(converter);
        const fs::path runtime = fs::absolute(dataDir) / "runtime";
        runtime_folder::prepare(fs::absolute(installDir) / "runtime", runtime, buildId);
        if (!runtime_folder::indexFonts(runtime)) {
            g_error = "no font index";
            return FO_ERROR;
        }
        return eo::Document::Initialize(wide(runtime.c_str())) ? FO_OK : FO_ERROR;
    });
}

int fo_open(const char *path, const char *tempDir, const char *password, const char *language,
            bool (*cancelled)(void *), void *context)
{
    fo_close();
    g_error.clear();
    conversion::prepare(fs::absolute(tempDir), cancelled, context);
    int result = guarded(int(FO_ERROR), [&]() -> int {
        fs::create_directories(tempDir);
        if (!conversion::survives(path))
            return int(FO_ERROR);
        g_document = new eo::Document;
        return g_document->Open(wide(path), wide(tempDir), wide(password), eo::TextOptions(), wide(language));
    });
    if (cancelled && cancelled(context))
        result = FO_CANCELLED;
    if (result == FO_OK)
        return FO_OK;
    fo_close();
    switch (conversion::failure()) {
    case conversion::Failure::None:
        return result;
    case conversion::Failure::Cancelled:
        return FO_CANCELLED;
    case conversion::Failure::Crashed:
        return FO_CRASHED;
    case conversion::Failure::OutOfMemory:
        return FO_OUT_OF_MEMORY;
    }
    return result;
}

void fo_close()
{
    eo::Document *document = g_document;
    g_document = nullptr;
    guarded(0, [&] { delete document; return 0; });
}

int fo_page_count()
{
    return guarded(0, [] { return g_document ? g_document->GetPageCount() : 0; });
}

void fo_page_size(int page, double *width, double *height)
{
    const eo::PageSize size = guarded(eo::PageSize(), [&] {
        return g_document ? g_document->GetPageSize(page) : eo::PageSize();
    });
    *width = size.widthMm;
    *height = size.heightMm;
}

const char *fo_execute(const char *script)
{
    g_result = guarded(std::string(), [&] { return g_document ? g_document->Execute(wide(script)) : std::string(); });
    return g_result.c_str();
}

const char *fo_last_error()
{
    return g_error.c_str();
}

int fo_convert(const char *action, const char *file)
{
    return guarded(1, [&] { return conversion::run(action, file); });
}
