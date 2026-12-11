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

    // Damaged shapes have curves of many kilometres, or of no size at all (NaN). Core divides a curve
    // until the pieces are small, which then never ends and fills the memory. So such a curve
    // becomes a line. In mm; nothing on a page comes near the limit.
    const wchar_t LimitCurves[] = LR"((function () {
        var graphics = AscCommon.CNativeGraphics.prototype;
        ["_c", "_c2"].forEach(function (name) {
            var curve = graphics[name];
            graphics[name] = function () {
                var last = arguments.length - 1;
                for (var i = 0; i <= last; ++i) {
                    if (!isFinite(arguments[i]))
                        return;
                    if (Math.abs(arguments[i]) > 100000)
                        return this._l(arguments[last - 1], arguments[last]);
                }
                return curve.apply(this, arguments);
            };
        });
        return "";
    })())";

    // Before every letter of a sheet the engine sets the cell's font and then the one that stands in
    // for it, and core finds and loads each of them again: most of the time a sheet takes to draw.
    // So the font is set only when something is written, and only if it is another one. Each
    // tile has graphics, and a font, of its own. Not for pages: text in shapes moves a little there.
    const wchar_t KeepFonts[] = LR"((function () {
        if (!Asc.editor.wb)
            return "";
        var create = AscCommon.CNativeGraphics.prototype.create;
        AscCommon.CNativeGraphics.prototype.create = function () {
            create.apply(this, arguments);
            var native = this.Native, setFont = native["SetFont"];
            var wanted = null, wantedKey = "", key = "";
            native["SetFont"] = function (name, index, size, style) {
                wanted = [name, index, size, style];
                wantedKey = wanted.join("|");
            };
            ["FillText", "FillText2", "FillTextCode", "t", "t2", "tg",
             "DrawStringASCII", "DrawStringASCII2", "GetFont"].forEach(function (name) {
                var original = native[name];
                native[name] = function () {
                    if (wantedKey !== key) {
                        setFont.apply(native, wanted);
                        key = wantedKey;
                    }
                    return original.apply(native, arguments);
                };
            });
            var font = native["font"];
            native["font"] = function () {
                wantedKey = key = "";
                return font.apply(native, arguments);
            };
        };
        return "";
    })())";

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
        const int opened = g_document->Open(wide(path), wide(tempDir), wide(password), eo::TextOptions(), wide(language));
        if (opened == FO_OK) {
            g_document->Execute(LimitCurves);
            g_document->Execute(KeepFonts);
        }
        return opened;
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

int fo_draw(int page, int pageWidth, int pageHeight, int x, int y, int width, int height, unsigned char *pixels)
{
    return guarded(0, [&] {
        return g_document && g_document->RenderTile(page, pageWidth, pageHeight, x, y, width, height, pixels, false) ? 1 : 0;
    });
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
