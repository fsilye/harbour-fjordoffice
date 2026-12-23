// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "Recovery.h"

#include "DocumentInfo.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <algorithm>

Recovery::Recovery(const QString &folder)
    : m_folder(folder)
{
}

// Named by the document's path, which may have any letters
QString Recovery::baseFor(const QString &path) const
{
    const QByteArray hash = QCryptographicHash::hash(QFileInfo(path).absoluteFilePath().toUtf8(), QCryptographicHash::Sha1);
    return m_folder + QLatin1Char('/') + QString::fromLatin1(hash.toHex());
}

QString Recovery::formatFor(const QString &path)
{
    // A PDF's work is a PDF, a presentation's a pptx, a spreadsheet's an xlsx
    if (QFileInfo(path).suffix() == QLatin1String("pdf"))
        return QStringLiteral("pdf");
    switch (DocumentInfo::kindOf(path)) {
    case DocumentInfo::Presentation:
        return QStringLiteral("pptx");
    case DocumentInfo::Spreadsheet:
        return QStringLiteral("xlsx");
    default:
        return QStringLiteral("docx");
    }
}

QString Recovery::copyFor(const QString &path) const
{
    QDir().mkpath(m_folder);
    return baseFor(path) + QLatin1Char('.') + formatFor(path);
}

bool Recovery::remember(const QString &path) const
{
    QSaveFile file(baseFor(path) + QStringLiteral(".path"));
    return file.open(QIODevice::WriteOnly) && file.write(QFileInfo(path).absoluteFilePath().toUtf8()) >= 0 && file.commit();
}

Recovery::Copy Recovery::find(const QString &path) const
{
    const QString base = baseFor(path);
    QFile named(base + QStringLiteral(".path"));
    const QFileInfo copy(base + QLatin1Char('.') + formatFor(path));
    Copy result;
    if (!copy.exists() || copy.size() == 0 || !named.open(QIODevice::ReadOnly))
        return result;
    result.path = QString::fromUtf8(named.readAll());
    result.copy = copy.absoluteFilePath();
    result.time = copy.lastModified();
    return result;
}

QVector<Recovery::Copy> Recovery::all() const
{
    QVector<Copy> copies;
    const QStringList names = QDir(m_folder).entryList({QStringLiteral("*.path")}, QDir::Files);
    for (const QString &name : names) {
        QFile file(m_folder + QLatin1Char('/') + name);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const Copy copy = find(QString::fromUtf8(file.readAll()));
        if (copy.isValid())
            copies.append(copy);
    }
    std::sort(copies.begin(), copies.end(), [](const Copy &a, const Copy &b) { return a.time > b.time; });
    return copies;
}

void Recovery::forget(const QString &path) const
{
    const QString base = baseFor(path);
    QFile::remove(base + QLatin1Char('.') + formatFor(path));
    QFile::remove(base + QStringLiteral(".path"));
}
