// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentInfo.h"

#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace
{
    const QHash<QString, DocumentInfo::Kind> &kinds()
    {
        static const QHash<QString, DocumentInfo::Kind> kinds = [] {
            QHash<QString, DocumentInfo::Kind> result;
            const auto add = [&result](DocumentInfo::Kind kind, const char *extensions) {
                for (const QString &extension : QString::fromLatin1(extensions).split(QLatin1Char(' ')))
                    result.insert(extension, kind);
            };
            add(DocumentInfo::Text, "doc docx docm dotx odt ott rtf txt");
            add(DocumentInfo::Spreadsheet, "xls xlsx xlsm xltx ods ots csv");
            add(DocumentInfo::Presentation, "ppt pptx pptm ppsx odp otp");
            add(DocumentInfo::Pdf, "pdf");
            return result;
        }();
        return kinds;
    }
}

DocumentInfo::Kind DocumentInfo::kindOf(const QString &fileName)
{
    return kinds().value(QFileInfo(fileName).suffix().toLower(), Unknown);
}

QStringList DocumentInfo::namePatterns()
{
    QStringList patterns;
    for (const QString &extension : kinds().keys())
        patterns.append(QStringLiteral("*.") + extension);
    patterns.sort();
    return patterns;
}

void DocumentInfo::readPages(const QByteArray &json)
{
    const QJsonArray numbers = QJsonDocument::fromJson(json).array();
    pages.clear();
    pages.reserve(numbers.size() / 2);
    for (int i = 0; i + 1 < numbers.size(); i += 2)
        pages.append(QSizeF(numbers.at(i).toDouble(), numbers.at(i + 1).toDouble()));
    pageCount = pages.size();
}

bool DocumentInfo::readState(const QByteArray &json, QVector<int> *changedPages)
{
    const QJsonObject state = QJsonDocument::fromJson(json).object();
    if (!state.contains(QStringLiteral("layoutPending")))
        return false;
    layoutPending = state.value(QStringLiteral("layoutPending")).toBool();
    const QJsonValue sheets = state.value(QStringLiteral("sheet")).toObject().value(QStringLiteral("sheets"));
    if (sheets.isArray()) {
        pageCount = 0;
        pages.clear();
        for (const QJsonValue &sheet : sheets.toArray())
            pageCount += sheet.toObject().value(QStringLiteral("hidden")).toBool() ? 0 : 1;
    }
    if (changedPages) {
        for (const QString &page : state.value(QStringLiteral("dirtyPages")).toObject().keys())
            changedPages->append(page.toInt());
    }
    return true;
}
