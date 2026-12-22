// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "engine_api.h"

#include "Document.h"
#include "DrawingDocument.h"
#include "conversion.h"
#include "runtime_folder.h"

#include "DesktopEditor/graphics/pro/officedrawingfile.h"
#include "PdfFile/PdfFile.h"

#include <algorithm>
#include <cctype>
#include <codecvt>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    // A plain pointer: V8 must not be touched when the process ends and static objects go
    eo::Document *g_document = nullptr;
    // Instead of it, for a file of finished pages: PDF, XPS or DjVu. No JavaScript then
    eo::DrawingDocument *g_pages = nullptr;
    enum class PagesKind { None, Pdf, Xps, DjVu };
    PagesKind g_pagesKind = PagesKind::None;
    // PDFs go to sdkjs' PDF editor instead (fo_set_pdf_editing)
    bool g_editPdfs = false;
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

    // By the contents, but an XPS file is a ZIP archive like most documents
    PagesKind pagesKindOf(const char *path)
    {
        char bytes[1024];
        std::ifstream file(path, std::ios::binary);
        file.read(bytes, sizeof bytes);
        const std::string start(bytes, size_t(file.gcount()));
        if (start.compare(0, 8, "AT&TFORM") == 0)
            return PagesKind::DjVu;
        if (start.compare(0, 2, "PK") == 0) {
            std::string extension = fs::path(path).extension();
            for (char &c : extension)
                c = char(std::tolower(static_cast<unsigned char>(c)));
            return extension == ".xps" || extension == ".oxps" ? PagesKind::Xps : PagesKind::None;
        }
        return start.find("%PDF-") != std::string::npos ? PagesKind::Pdf : PagesKind::None;
    }

    // Write-protected spreadsheets and documents may be encrypted with this, which every program knows
    // and nobody is asked for
    const char CommonPassword[] = "VelvetSweatshop";

    int openDocument(const char *path, const char *tempDir, const char *password, const eo::TextOptions &text,
                     const char *language)
    {
        delete g_document;
        g_document = nullptr;
        g_document = new eo::Document;
        const int opened = g_document->Open(wide(path), wide(tempDir), wide(password), text, wide(language));
        // x2t converts a file with the common password, but the editor doesn't load what it gets
        if (opened == FO_OK && g_document->Execute(L"typeof eoEngine === \"object\" ? \"there\" : \"\"") != "there")
            return *password ? int(FO_ERROR) : openDocument(path, tempDir, CommonPassword, text, language);
        return opened;
    }

    int openPages(const char *path, const char *tempDir, const char *password)
    {
        g_pages = new eo::DrawingDocument;
        switch (g_pages->Open(wide(path), wide(password), wide(tempDir))) {
        case eo::DrawingDocument::Opened:
            return g_pages->GetPageCount() > 0 ? FO_OK : FO_ERROR;
        case eo::DrawingDocument::NeedsPassword:
            return *password ? FO_WRONG_PASSWORD : FO_NEEDS_PASSWORD;
        default:
            return FO_ERROR;
        }
    }

    // Core's own list of them (NSWasm::CPageLink): its length, then for each the address with its
    // length, where it goes (not used), and the area, in hundredths. In PDFs only web addresses in
    // the text
    std::vector<eo::PageLink> readLinks(int page)
    {
        std::vector<eo::PageLink> links;
        double width = 0, height = 0, dpi = 25.4, dpiY = 25.4;
        g_pages->File()->GetPageInfo(page, &width, &height, &dpi, &dpiY);
        double unit = 25.4 / dpi / 100; // points or, in DjVu, pixels
        unsigned char *data = g_pages->File()->GetLinks(page);
        if (g_pagesKind == PagesKind::Xps) {
            unit = 25.4 / 96 / 100;
            int length = 0;
            if (data)
                std::memcpy(&length, data, 4);
            if (length <= 4) {
                // It finds them when it draws the page
                std::free(data);
                std::vector<unsigned char> pixels(16 * 16 * 4);
                g_pages->RenderTile(page, 16, 16, 0, 0, 16, 16, pixels.data(), false);
                data = g_pages->File()->GetLinks(page);
            }
        }
        if (!data)
            return links;
        const auto number = [data](size_t at) { int value; std::memcpy(&value, data + at, 4); return value; };
        const size_t end = size_t(std::max(0, number(0)));
        for (size_t at = 4; at + 4 <= end;) {
            const size_t length = size_t(std::max(0, number(at)));
            at += 4;
            if (length > end - at || end - at - length < 20)
                break;
            eo::PageLink link;
            link.url.assign(reinterpret_cast<const char *>(data + at), length);
            at += length;
            link.x = float(number(at + 4) * unit);
            link.y = float(number(at + 8) * unit);
            link.width = float(number(at + 12) * unit);
            link.height = float(number(at + 16) * unit);
            at += 20;
            // "#3" is a page: the fourth in XPS, the third in DjVu, where "#+1" is the next one
            if (link.url.size() > 1 && link.url[0] == '#') {
                const bool relative = link.url[1] == '+' || link.url[1] == '-';
                char *rest = nullptr;
                const long target = std::strtol(link.url.c_str() + 1, &rest, 10);
                if (*rest)
                    continue; // a name
                link.destPage = int(relative ? page + target : g_pagesKind == PagesKind::DjVu ? target - 1 : target);
                link.url.clear();
            }
            links.push_back(link);
        }
        std::free(data);
        return links;
    }

    // How far a PDF's page is turned when it is drawn: 0, 90, 180 or 270 degrees clockwise
    int turn(int page)
    {
        if (g_pagesKind != PagesKind::Pdf || page < 0 || page >= g_pages->GetPageCount())
            return 0;
        return (static_cast<CPdfFile *>(g_pages->File())->GetRotate(page) % 360 + 360) % 360;
    }

    std::vector<eo::PageLink> linksOf(int page)
    {
        if (g_pagesKind != PagesKind::Pdf)
            return readLinks(page);
        std::vector<eo::PageLink> links = g_pages->GetLinks(page);
        const int turned = turn(page);
        // editors-engine has the areas on the page before it is turned, but those of addresses in
        // the text after
        const std::vector<eo::PageLink> inText = turned ? readLinks(page) : std::vector<eo::PageLink>();
        const eo::PageSize size = g_pages->GetPageSize(page);
        for (eo::PageLink &link : links) {
            const bool done = std::any_of(inText.begin(), inText.end(), [&link](const eo::PageLink &other) {
                return std::abs(link.x - other.x) < 0.1 && std::abs(link.y - other.y) < 0.1 && link.url.compare(0, 4, other.url, 0, 4) == 0;
            });
            if (!done) {
                const eo::PageLink was = link;
                if (turned == 90)
                    link.x = float(size.widthMm) - was.y - was.height, link.y = was.x;
                else if (turned == 180)
                    link.x = float(size.widthMm) - was.x - was.width, link.y = float(size.heightMm) - was.y - was.height;
                else if (turned == 270)
                    link.x = was.y, link.y = float(size.heightMm) - was.x - was.width;
                if (turned % 180)
                    std::swap(link.width, link.height);
            }
            if (turn(link.destPage))
                link.destY = 0;
        }
        return links;
    }

    // As one field of a line
    std::string field(std::string text)
    {
        for (char &c : text)
            if (static_cast<unsigned char>(c) < ' ')
                c = ' ';
        return text;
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
            int encoding, int delimiter, bool (*cancelled)(void *), void *context)
{
    fo_close();
    g_error.clear();
    conversion::prepare(fs::absolute(tempDir), cancelled, context);
    int result = guarded(int(FO_ERROR), [&]() -> int {
        fs::create_directories(tempDir);
        g_pagesKind = pagesKindOf(path);
        // editors-engine opens a PDF in sdkjs' PDF editor by its name (Document::OpenPdf)
        if (g_pagesKind == PagesKind::Pdf && g_editPdfs && fs::path(path).extension() == ".pdf")
            g_pagesKind = PagesKind::None;
        else if (g_pagesKind != PagesKind::None)
            return openPages(path, tempDir, password);
        if (!conversion::survives(path))
            return int(FO_ERROR);
        eo::TextOptions text;
        text.encoding = encoding;
        text.delimiter = delimiter;
        int opened = openDocument(path, tempDir, password, text, language);
        // x2t doesn't always tell these two apart
        if (opened == FO_NEEDS_PASSWORD || opened == FO_WRONG_PASSWORD)
            opened = *password ? FO_WRONG_PASSWORD : FO_NEEDS_PASSWORD;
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
    eo::DrawingDocument *pages = g_pages;
    g_pages = nullptr;
    g_pagesKind = PagesKind::None;
    guarded(0, [&] { delete pages; return 0; });
}

void fo_set_pdf_editing(int on)
{
    g_editPdfs = on != 0;
}

int fo_finished_pages()
{
    return g_pages ? 1 : 0;
}

int fo_page_count()
{
    return guarded(0, [] {
        return g_pages ? g_pages->GetPageCount() : g_document ? g_document->GetPageCount() : 0;
    });
}

void fo_page_size(int page, double *width, double *height)
{
    const eo::PageSize size = guarded(eo::PageSize(), [&] {
        if (g_pages)
            return page >= 0 && page < g_pages->GetPageCount() ? g_pages->GetPageSize(page) : eo::PageSize();
        return g_document ? g_document->GetPageSize(page) : eo::PageSize();
    });
    *width = size.widthMm;
    *height = size.heightMm;
}

int fo_draw(int page, int pageWidth, int pageHeight, int x, int y, int width, int height, unsigned char *pixels)
{
    return guarded(0, [&] {
        if (g_pages)
            return g_pages->RenderTile(page, pageWidth, pageHeight, x, y, width, height, pixels, false) ? 1 : 0;
        return g_document && g_document->RenderTile(page, pageWidth, pageHeight, x, y, width, height, pixels, false) ? 1 : 0;
    });
}

int fo_save(const char *path, const char *extension, const char *tempDir)
{
    g_error.clear();
    if (!g_document)
        return FO_ERROR;
    conversion::prepare(fs::absolute(tempDir), nullptr, nullptr);
    const int result = guarded(int(FO_ERROR), [&] {
        fs::create_directories(tempDir);
        return g_document->Save(wide(path), wide(extension));
    });
    switch (conversion::failure()) {
    case conversion::Failure::Crashed:
        return FO_CRASHED;
    case conversion::Failure::OutOfMemory:
        return FO_OUT_OF_MEMORY;
    default:
        return result;
    }
}

void fo_set_password(const char *password)
{
    if (g_document)
        guarded(0, [&] { g_document->SetPassword(wide(password)); return 0; });
}

const char *fo_execute(const char *script)
{
    g_result = guarded(std::string(), [&] { return g_document ? g_document->Execute(wide(script)) : std::string(); });
    return g_result.c_str();
}

const char *fo_contents()
{
    g_result = guarded(std::string(), [] {
        std::ostringstream lines;
        lines.imbue(std::locale::classic());
        if (g_pages)
            for (const eo::OutlineItem &item : g_pages->GetOutline())
                // How far down: in XPS known only after that page was drawn
                lines << item.level << '\t' << item.page << '\t'
                      << (g_pagesKind == PagesKind::Xps || turn(item.page) ? 0 : item.y)
                      << '\t' << field(item.title) << '\n';
        return lines.str();
    });
    return g_result.c_str();
}

const char *fo_links(int page)
{
    g_result = guarded(std::string(), [&] {
        std::ostringstream lines;
        lines.imbue(std::locale::classic());
        if (g_pages && page >= 0 && page < g_pages->GetPageCount())
            for (const eo::PageLink &link : linksOf(page))
                lines << link.x << '\t' << link.y << '\t' << link.width << '\t' << link.height << '\t'
                      << link.destPage << '\t' << link.destY << '\t' << field(link.url) << '\n';
        return lines.str();
    });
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
