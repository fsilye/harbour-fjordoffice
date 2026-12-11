// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The engine's writable folder. The engine writes its code cache and slide designs beside its
// scripts, and /usr is read-only, so it runs from a folder of links to the installed files.

#pragma once

#include <filesystem>
#include <string>

namespace runtime_folder
{
    // Makes target a tree of links to source's files, unless it already is one for buildId.
    // Everything from another build goes, also the code cache. Returns whether it was renewed.
    // source must be absolute: the links keep it.
    bool prepare(const std::filesystem::path &source, const std::filesystem::path &target,
                 const std::string &buildId);

    // The index of the bundled and the system's fonts in folder/fonts. Made again only when the
    // fonts have changed. Returns false if there is none.
    bool indexFonts(const std::filesystem::path &folder);
}
