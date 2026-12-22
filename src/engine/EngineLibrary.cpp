// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "EngineLibrary.h"

#include <QFile>

#include <dlfcn.h>

namespace
{
    template <typename Function>
    bool resolve(void *library, const char *name, Function *function)
    {
        *function = reinterpret_cast<Function>(dlsym(library, name));
        return *function != nullptr;
    }
}

bool EngineLibrary::load(const QString &installDir, QString *error)
{
    // Never unloaded: V8 doesn't survive that
    void *library = dlopen(QFile::encodeName(installDir + QStringLiteral("/lib/libfjordengine.so")).constData(),
                           RTLD_NOW | RTLD_LOCAL);
    const bool ok = library && resolve(library, "fo_start", &start) && resolve(library, "fo_open", &open)
            && resolve(library, "fo_close", &close) && resolve(library, "fo_page_count", &pageCount)
            && resolve(library, "fo_page_size", &pageSize) && resolve(library, "fo_draw", &draw)
            && resolve(library, "fo_finished_pages", &finishedPages)
            && resolve(library, "fo_set_pdf_editing", &setPdfEditing) && resolve(library, "fo_contents", &contents)
            && resolve(library, "fo_links", &links) && resolve(library, "fo_execute", &execute)
            && resolve(library, "fo_last_error", &lastError)
            && resolve(library, "fo_convert", &convert) && resolve(library, "fo_save", &save)
            && resolve(library, "fo_set_password", &setPassword);
    if (!ok)
        *error = QString::fromLocal8Bit(dlerror());
    return ok;
}
