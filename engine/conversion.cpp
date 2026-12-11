// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "conversion.h"

#include "Common/OfficeFileFormatChecker.h"
#include "X2tConverter/src/ASCConverters.h"
#include "X2tConverter/src/cextracttools.h"

#include <algorithm>
#include <cerrno>
#include <codecvt>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <locale>
#include <new>
#include <vector>

#include <spawn.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace
{
    const rlim_t MaxMemory = rlim_t(4) << 30;
    const int PollMicroseconds = 5000;

    // Exit codes beside x2t's (0, 1 and 80 to 96)
    const int ExitOutOfMemory = 70;
    const int ExitCannotRun = 127; // also the dynamic linker's, when it misses a library

    std::string g_program;
    std::string g_tempDir;
    bool (*g_cancelled)(void *) = nullptr;
    void *g_context = nullptr;
    conversion::Failure g_failure = conversion::Failure::None;

    rlim_t memoryLimit()
    {
        const rlim_t physical = rlim_t(sysconf(_SC_PHYS_PAGES)) * rlim_t(sysconf(_SC_PAGE_SIZE));
        return std::min(MaxMemory, physical / 2);
    }

    // As core's X2T_Convert for Android, which its Linux library doesn't have
    int convertHere(const char *taskFile)
    {
        const std::wstring params = std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(taskFile);
        NExtractTools::InputParams input;
        if (!input.FromXmlFile(params))
            return NExtractTools::getReturnErrorCode(AVS_FILEUTILS_ERROR_CONVERT_PARAMS);
        return NExtractTools::getReturnErrorCode(NExtractTools::fromInputParams(input));
    }

    int fail(conversion::Failure failure)
    {
        g_failure = failure;
        return NExtractTools::getReturnErrorCode(AVS_FILEUTILS_ERROR_CONVERT);
    }

    int runHere(const char *action, const char *file)
    {
        if (std::strcmp(action, conversion::Check) != 0)
            return convertHere(file);
        COfficeFileFormatChecker checker;
        checker.isOfficeFile(std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(file));
        return 0; // what it found doesn't matter here, only that it came back
    }

    // Returns false if the program can't be started
    bool start(const char *action, const char *file, pid_t *process)
    {
        std::string temporary = "TMPDIR=" + g_tempDir;
        std::vector<char *> environment;
        for (char **entry = environ; *entry; ++entry)
            if (std::strncmp(*entry, "TMPDIR=", 7) != 0)
                environment.push_back(*entry);
        environment.push_back(temporary.data());
        environment.push_back(nullptr);
        std::string arguments[] = { g_program, action, file };
        char *pointers[] = { arguments[0].data(), arguments[1].data(), arguments[2].data(), nullptr };
        const int error = posix_spawn(process, g_program.c_str(), nullptr, nullptr, pointers, environment.data());
        if (error)
            std::fprintf(stderr, "Can't start the converter: %s\n", std::strerror(error));
        return error == 0;
    }

    // In a process of its own, or in this one if that isn't possible
    int runApart(const char *action, const char *file)
    {
        pid_t process = 0;
        if (g_program.empty() || !start(action, file, &process))
            return runHere(action, file);
        int status = 0;
        rusage usage = {};
        while (true) {
            const pid_t ended = wait4(process, &status, WNOHANG, &usage);
            if (ended == process)
                break;
            if (ended < 0 && errno != EINTR)
                return fail(conversion::Failure::Crashed);
            if (g_cancelled && g_cancelled(g_context)) {
                kill(process, SIGKILL);
                while (waitpid(process, &status, 0) < 0 && errno == EINTR) {}
                return fail(conversion::Failure::Cancelled);
            }
            usleep(PollMicroseconds);
        }
        if (WIFSIGNALED(status)) {
            std::fprintf(stderr, "The converter ended with signal %d\n", WTERMSIG(status));
            // Killed, but not by us: the system ran out of memory. And core doesn't always check
            // whether it got the memory it asked for.
            const bool full = WTERMSIG(status) == SIGKILL || rlim_t(usage.ru_maxrss) * 1024 > memoryLimit() / 2;
            return fail(full ? conversion::Failure::OutOfMemory : conversion::Failure::Crashed);
        }
        const int code = WEXITSTATUS(status);
        if (code == ExitCannotRun) {
            std::fprintf(stderr, "The converter can't run; converting in the app\n");
            g_program.clear();
            return runHere(action, file);
        }
        return code == ExitOutOfMemory ? fail(conversion::Failure::OutOfMemory) : code;
    }

    bool isCompoundFile(const char *path)
    {
        const char signature[] = "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1";
        char start[8] = {};
        std::ifstream(path, std::ios::binary).read(start, sizeof start);
        return std::memcmp(start, signature, sizeof start) == 0;
    }
}

void conversion::setProgram(const std::string &path)
{
    g_program = path;
}

void conversion::prepare(const std::string &tempDir, bool (*cancelled)(void *), void *context)
{
    g_tempDir = tempDir;
    g_cancelled = cancelled;
    g_context = context;
    g_failure = Failure::None;
}

conversion::Failure conversion::failure()
{
    return g_failure;
}

bool conversion::survives(const char *path)
{
    if (isCompoundFile(path))
        runApart(Check, path);
    return g_failure == Failure::None;
}

int conversion::run(const char *action, const char *file)
{
    prctl(PR_SET_PDEATHSIG, SIGKILL); // goes when the app goes
    const rlimit noCore = { 0, 0 };
    setrlimit(RLIMIT_CORE, &noCore);
    const rlimit memory = { memoryLimit(), memoryLimit() };
    setrlimit(RLIMIT_DATA, &memory);
    std::ofstream("/proc/self/oom_score_adj") << 1000; // before the app, if the system runs out
    std::set_new_handler([] { _exit(ExitOutOfMemory); });
    return runHere(action, file);
}

// Called by editors-engine and by core's docbuilder
extern "C" int X2T_Convert(int argc, char *argv[])
{
    return argc < 2 ? -1 : runApart(conversion::Convert, argv[1]);
}
