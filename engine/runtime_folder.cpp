// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "runtime_folder.h"

#include "DesktopEditor/fontengine/ApplicationFontsWorker.h"

#include <codecvt>
#include <fstream>
#include <iterator>
#include <locale>

namespace fs = std::filesystem;

namespace
{
    const char Marker[] = "build-id";

    std::string readAll(const fs::path &file)
    {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }

    std::wstring wide(const fs::path &path)
    {
        return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(path.string());
    }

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
}

bool runtime_folder::prepare(const fs::path &source, const fs::path &target, const std::string &buildId)
{
    const std::string wanted = source.string() + "\n" + buildId + "\n";
    if (readAll(target / Marker) == wanted)
        return false;
    fs::remove_all(target);
    linkTree(source, target);
    // Last: an interrupted folder has no marker and is made again
    std::ofstream(target / Marker, std::ios::binary) << wanted;
    return true;
}

bool runtime_folder::indexFonts(const fs::path &folder)
{
    // A folder of its own: making the index removes the folder's other files
    const fs::path fonts = folder / "fonts";
    fs::create_directories(fonts);
    CApplicationFontsWorker worker;
    worker.m_bIsUseOpenType = true;
    worker.m_bIsUseSystemFonts = true;
    worker.m_arAdditionalFolders.push_back(wide(folder / "bundled-fonts"));
    worker.m_sDirectory = wide(fonts);
    worker.m_bIsNeedThumbnails = false;
    if (NSFonts::IApplicationFonts *list = worker.Check())
        list->Release();
    return fs::exists(fonts / "AllFonts.js");
}
