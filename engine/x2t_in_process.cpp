// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only
//
// Runs x2t, core's converter, inside the process, as the Android app does with core's
// X2T_Convert. Core's Linux library has no X2T_Convert, so this does the same with the
// functions it does export. Unlike the x2t program it sets no memory limit: that would
// apply to the whole app.

#include "X2tConverter/src/ASCConverters.h"
#include "X2tConverter/src/cextracttools.h"

#include <codecvt>
#include <locale>
#include <string>

extern "C" int X2T_Convert(int argc, char *argv[])
{
    if (argc < 2)
        return -1;
    const std::wstring params = std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(argv[1]);
    NExtractTools::InputParams input;
    if (!input.FromXmlFile(params))
        return NExtractTools::getReturnErrorCode(AVS_FILEUTILS_ERROR_CONVERT_PARAMS);
    return NExtractTools::getReturnErrorCode(NExtractTools::fromInputParams(input));
}
