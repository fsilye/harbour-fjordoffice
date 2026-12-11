// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "OpenError.h"
#include "CompoundFile.h"

#include "engine_api.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>

OpenError openErrorOf(int code, DocumentInfo::Kind kind)
{
    switch (code) {
    case FO_OK:
        return OpenError::None;
    case FO_NEEDS_PASSWORD:
    case FO_WRONG_PASSWORD:
        return OpenError::NeedsPassword;
    case FO_DRM:
        return OpenError::Protected;
    case FO_OUT_OF_MEMORY:
        return OpenError::TooLarge;
    case FO_UNKNOWN_FORMAT:
        return OpenError::Unsupported;
    default:
        // A name that promises nothing isn't a damaged document
        return kind == DocumentInfo::Unknown ? OpenError::Unsupported : OpenError::Damaged;
    }
}

bool isFull(const QString &cacheDir, qint64 neededBytes)
{
    const QStorageInfo storage(cacheDir);
    return storage.isValid() && storage.bytesAvailable() < neededBytes;
}

OpenError checkFile(const QString &path, const QString &cacheDir, qint64 spareBytes)
{
    const QFileInfo info(path);
    if (!info.exists())
        return OpenError::NotFound;
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly))
        return OpenError::NoAccess;
    if (file.size() == 0)
        return OpenError::Empty;
    if (!CompoundFile::isIntact(file))
        return OpenError::Damaged;
    QDir().mkpath(cacheDir);
    return isFull(cacheDir, spareBytes + 2 * file.size()) ? OpenError::NoSpace : OpenError::None;
}
