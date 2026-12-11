// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentInfo.h"

#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

DocumentInfo::Kind DocumentInfo::kindOf(const QString &fileName)
{
    static const QHash<QString, Kind> kinds = [] {
        QHash<QString, Kind> result;
        const auto add = [&result](Kind kind, const char *extensions) {
            for (const QString &extension : QString::fromLatin1(extensions).split(QLatin1Char(' ')))
                result.insert(extension, kind);
        };
        add(Text, "doc docx docm dotx odt ott rtf txt");
        add(Spreadsheet, "xls xlsx xlsm xltx ods ots csv");
        add(Presentation, "ppt pptx pptm ppsx odp otp");
        add(Pdf, "pdf");
        return result;
    }();
    return kinds.value(QFileInfo(fileName).suffix().toLower(), Unknown);
}

bool DocumentInfo::readState(const QByteArray &json)
{
    const QJsonObject state = QJsonDocument::fromJson(json).object();
    if (!state.contains(QStringLiteral("layoutPending")))
        return false;
    layoutPending = state.value(QStringLiteral("layoutPending")).toBool();
    const QJsonValue sheets = state.value(QStringLiteral("sheet")).toObject().value(QStringLiteral("sheets"));
    if (sheets.isArray()) {
        pageCount = 0;
        for (const QJsonValue &sheet : sheets.toArray())
            pageCount += sheet.toObject().value(QStringLiteral("hidden")).toBool() ? 0 : 1;
    }
    return true;
}
