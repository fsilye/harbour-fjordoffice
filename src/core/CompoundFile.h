// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The container of .doc, .xls and .ppt files and of encrypted ones (Microsoft's MS-CFB format).
// The engine looks into it inside the app, before the converter's process, and its reader takes
// all the memory there is when the container is damaged. So this is checked first.

#pragma once

class QIODevice;

namespace CompoundFile
{
    // True for a container whose parts are all inside the file, and for every other kind of file
    bool isIntact(QIODevice &file);
}
