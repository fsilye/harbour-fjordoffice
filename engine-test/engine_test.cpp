// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "engine_test.h"

#include "Document.h"

#include "DesktopEditor/fontengine/ApplicationFontsWorker.h"
#include "DesktopEditor/raster/BgraFrame.h"

#include <algorithm>
#include <chrono>
#include <codecvt>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <gnu/libc-version.h>
#include <locale>
#include <string>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <vector>

// Exported by core's libdoctrenderer; core ships no V8 headers with its package
namespace v8
{
    class V8
    {
    public:
        static void SetFlagsFromString(const char *flags);
    };
}

namespace fs = std::filesystem;

namespace
{
    typedef std::chrono::steady_clock Clock;

    const int PageWidth = 1080; // the phone's screen
    const int SliceMs = 30;     // as the Android app runs sdkjs' timers
    const int Letters = 20;

    engine_test_log g_log = nullptr;
    void *g_user = nullptr;
    int g_logFile = -1;
    int g_failed = 0;
    char g_step[200] = "";

    void line(const char *format, ...) __attribute__((format(printf, 1, 2)));
    void line(const char *format, ...)
    {
        char text[1000];
        va_list args;
        va_start(args, format);
        vsnprintf(text, sizeof text, format, args);
        va_end(args);
        // Straight to the file: a crash in the next step must not lose it
        const std::string withEnd = std::string(text) + "\n";
        if (write(g_logFile, withEnd.data(), withEnd.size()) < 0) {}
        if (g_log)
            g_log(text, g_user);
    }

    void step(const std::string &name)
    {
        snprintf(g_step, sizeof g_step, "%s", name.c_str());
        line("> %s", g_step);
    }

    void check(bool ok, const char *what)
    {
        if (!ok)
            ++g_failed;
        line("  %s: %s", ok ? "OK" : "FAILED", what);
    }

    // Only async-signal-safe calls
    void crashed(int signal)
    {
        const char start[] = "CRASH, signal ";
        const char digits[] = {char('0' + signal / 10), char('0' + signal % 10)};
        const char during[] = ", during: ";
        if (write(g_logFile, start, sizeof start - 1) < 0 || write(g_logFile, digits, 2) < 0
            || write(g_logFile, during, sizeof during - 1) < 0
            || write(g_logFile, g_step, strlen(g_step)) < 0 || write(g_logFile, "\n", 1) < 0) {}
        raise(signal); // SA_RESETHAND: the default action now
    }

    std::wstring wide(const std::string &text)
    {
        return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(text);
    }

    double msSince(Clock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }

    // A value in kB from a /proc file, as MB
    long procMb(const char *file, const std::string &key)
    {
        std::ifstream in(file);
        for (std::string row; std::getline(in, row);)
            if (row.compare(0, key.size(), key) == 0)
                return std::atol(row.c_str() + key.size()) / 1024;
        return -1;
    }

    void memory()
    {
        line("  memory: %ld MB now, %ld MB at most", procMb("/proc/self/status", "VmRSS:"),
             procMb("/proc/self/status", "VmHWM:"));
    }

    void system()
    {
        step("system");
        utsname name = {};
        uname(&name);
        line("  %s %s, glibc %s, %ld MB memory, %ld processors", name.release, name.machine,
             gnu_get_libc_version(), procMb("/proc/meminfo", "MemTotal:"), sysconf(_SC_NPROCESSORS_ONLN));
        line("  sandbox (seccomp %s)", [] {
            std::ifstream in("/proc/self/status");
            for (std::string row; std::getline(in, row);)
                if (row.compare(0, 8, "Seccomp:") == 0)
                    return row.substr(8) == "\t0" ? "off" : "on";
            return "unknown";
        }());
        line("  x2t-style shell: %s", access("/bin/sh", X_OK) == 0 ? "/bin/sh is there" : "no /bin/sh");

        void *both = mmap(nullptr, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        line("  writable and executable memory: %s", both == MAP_FAILED ? strerror(errno) : "allowed");
        if (both != MAP_FAILED)
            munmap(both, 4096);
        void *later = mmap(nullptr, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        const bool turned = later != MAP_FAILED && mprotect(later, 4096, PROT_READ | PROT_EXEC) == 0;
        line("  memory made executable later: %s", turned ? "allowed" : strerror(errno));
        if (later != MAP_FAILED)
            munmap(later, 4096);
    }

    // The engine writes its code cache beside the scripts, and /usr is read-only: a folder of
    // our own with links to the installed files
    void linkTree(const fs::path &from, const fs::path &to)
    {
        fs::create_directories(to);
        for (const fs::directory_entry &entry : fs::directory_iterator(from)) {
            const fs::path target = to / entry.path().filename();
            if (entry.is_directory())
                linkTree(entry.path(), target);
            else
                fs::create_symlink(entry.path(), target);
        }
    }

    void makeFontIndex(const fs::path &runtime)
    {
        // A folder of its own: making the index removes the folder's other files
        fs::create_directories(runtime / "fonts");
        CApplicationFontsWorker worker;
        worker.m_bIsUseOpenType = true;
        worker.m_bIsUseSystemFonts = true;
        worker.m_arAdditionalFolders.push_back(wide((runtime / "bundled-fonts").string()));
        worker.m_sDirectory = wide((runtime / "fonts").string());
        worker.m_bIsNeedThumbnails = false;
        NSFonts::IApplicationFonts *fonts = worker.Check();
        if (fonts)
            fonts->Release();
    }

    bool draw(eo::Document &document, int page, const std::string &png)
    {
        const eo::PageSize size = document.GetPageSize(page);
        if (size.widthMm <= 0 || size.heightMm <= 0)
            return false;
        const int full = int(PageWidth * size.heightMm / size.widthMm + 0.5);
        // A sheet can be very long; the screen never shows more than this
        const int height = std::min(full, 2400);
        std::vector<unsigned char> pixels(size_t(4) * PageWidth * height);
        if (!document.RenderTile(page, PageWidth, full, 0, 0, PageWidth, height, pixels.data(), false))
            return false;
        if (png.empty())
            return true;
        // An empty page would mean that drawing or the fonts don't work
        size_t inked = 0;
        for (size_t i = 0; i < pixels.size(); i += 4)
            inked += pixels[i] < 128 || pixels[i + 1] < 128 || pixels[i + 2] < 128;
        line("  dark pixels: %zu", inked);
        CBgraFrame frame;
        frame.put_Data(pixels.data());
        frame.put_Width(PageWidth);
        frame.put_Height(height);
        frame.put_Stride(4 * PageWidth);
        frame.SaveFile(wide(png), 4 /* PNG */);
        frame.put_Data(nullptr); // the vector's
        return inked > 0;
    }

    bool layoutPending(eo::Document &document)
    {
        return document.Execute(L"String(JSON.parse(eoEngine.getState()).layoutPending)") == "true";
    }

    // Lays out the remaining pages as the app will: slices of sdkjs' timers, with a short rest
    // when none is due. Returns the longest slice, in ms.
    double layOut(eo::Document &document)
    {
        double longest = 0;
        const Clock::time_point start = Clock::now();
        while (layoutPending(document) && msSince(start) < 120000) {
            const Clock::time_point slice = Clock::now();
            document.Execute(L"eoEngine.tick(" + std::to_wstring(SliceMs) + L"); \"\"");
            const double ms = msSince(slice);
            longest = std::max(longest, ms);
            if (ms < 2)
                usleep(2000);
        }
        return longest;
    }

    struct Paths
    {
        fs::path samples, results, temp;
    };

    void openAndDraw(const Paths &paths, const std::string &file, const std::string &label)
    {
        step("open " + label);
        fs::remove_all(paths.temp);
        fs::create_directories(paths.temp);
        eo::Document document;
        Clock::time_point start = Clock::now();
        const int result = document.Open(wide((paths.samples / file).string()), wide(paths.temp.string()));
        line("  open: %.0f ms (result %d)", msSince(start), result);
        check(result == 0, "opens");
        if (result != 0)
            return;
        line("  pages: %d", document.GetPageCount());
        start = Clock::now();
        const bool drawn = draw(document, 0, (paths.results / (label + ".png")).string());
        line("  draw the first page and save it: %.0f ms", msSince(start));
        check(drawn, "draws");
        start = Clock::now();
        draw(document, 0, "");
        line("  draw it again: %.0f ms", msSince(start));
        memory();
    }

    void editLong(const Paths &paths)
    {
        step("long document: layout");
        fs::remove_all(paths.temp);
        fs::create_directories(paths.temp);
        eo::Document document;
        Clock::time_point start = Clock::now();
        const int result = document.Open(wide((paths.samples / "long.docx").string()), wide(paths.temp.string()));
        check(result == 0, "opens");
        if (result != 0)
            return;
        draw(document, 0, "");
        line("  first page on screen: %.0f ms", msSince(start));

        const double longest = layOut(document);
        line("  all %d pages laid out: %.0f ms, longest pause %.0f ms", document.GetPageCount(),
             msSince(start), longest);
        check(document.GetPageCount() > 90, "more than 90 pages");
        memory();

        step("long document: typing");
        std::vector<double> times;
        bool typed = true;
        for (int i = 0; i < Letters; ++i) {
            const Clock::time_point key = Clock::now();
            const std::string state = document.Execute(L"eoEngine.commitText(\"x\")");
            typed = typed && state.find("\"error\"") == std::string::npos && draw(document, 0, "");
            times.push_back(msSince(key));
            layOut(document);
        }
        line("  first letter: %.0f ms", times.front());
        std::sort(times.begin(), times.end());
        line("  a letter until drawn: %.0f ms typically, %.0f ms at worst", times[times.size() / 2], times.back());
        const std::string text = document.Execute(L"String(JSON.parse(eoEngine.getState()).interface.CanUndo)");
        line("  can undo: %s", text.c_str());
        check(typed && text == "true", "letters arrive in the document");

        step("long document: save as docx");
        const fs::path saved = paths.results / "long-edited.docx";
        start = Clock::now();
        const int written = document.Save(wide(saved.string()), L"docx");
        line("  save: %.0f ms (result %d)", msSince(start), written);
        check(written == 0 && fs::exists(saved) && fs::file_size(saved) > 10000, "saves");
        memory();
    }
}

extern "C" int engine_test_run(const char *installDir, const char *workDir, int jitless,
                               engine_test_log log, void *user)
{
    g_log = log;
    g_user = user;
    g_failed = 0;
    // Absolute: the links and the font index keep these paths
    const fs::path install = fs::absolute(installDir);
    const fs::path work = fs::absolute(workDir);
    const fs::path runtime = work / "runtime";
    const Paths paths = {install / "samples", work / "results", work / "temp"};

    try {
        fs::create_directories(work);
        g_logFile = open((work / "test.log").c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0644);
        if (g_logFile < 0)
            return 1;
        // V8 writes why it gives up to stderr; the engine writes its own times there
        if (!freopen((work / "engine-output.log").c_str(), "w", stderr)) {}
        setvbuf(stderr, nullptr, _IONBF, 0);

        struct sigaction action = {};
        action.sa_handler = crashed;
        action.sa_flags = SA_RESETHAND | SA_NODEFER;
        for (int signal : {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGSYS})
            sigaction(signal, &action, nullptr);

        line("Engine test %s, %s", ENGINE_TEST_VERSION, jitless ? "without JIT" : "with JIT");
        system();

        step("prepare the runtime folder");
        Clock::time_point start = Clock::now();
        fs::remove_all(runtime);
        fs::remove_all(paths.results);
        fs::create_directories(paths.results);
        linkTree(install / "runtime", runtime);
        line("  links: %.0f ms", msSince(start));

        step("make the font index");
        start = Clock::now();
        makeFontIndex(runtime);
        line("  fonts: %.0f ms", msSince(start));
        check(fs::exists(runtime / "fonts" / "AllFonts.js"), "font index");

        step("start the engine");
        if (jitless)
            v8::V8::SetFlagsFromString("--jitless");
        start = Clock::now();
        const bool started = eo::Document::Initialize(wide(runtime.string()));
        line("  start: %.0f ms", msSince(start));
        check(started, "starts");
        memory();

        if (started) {
            openAndDraw(paths, "sample.docx", "docx, first time");
            openAndDraw(paths, "sample.docx", "docx, second time");
            openAndDraw(paths, "sample.xlsx", "xlsx");
            openAndDraw(paths, "sample.pptx", "pptx");
            openAndDraw(paths, "sample.pdf", "pdf");
            editLong(paths);
        }
        fs::remove_all(paths.temp);
    } catch (const std::exception &error) {
        ++g_failed;
        line("  FAILED: %s", error.what());
    }
    step("finished");
    line("Result: %s (%d failed)", g_failed == 0 ? "everything works" : "NOT everything works", g_failed);
    return g_failed;
}
