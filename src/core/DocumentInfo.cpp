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

    // At least one column or row, and none that ends before it starts; else nothing
    QVector<double> boundaries(const QJsonValue &json)
    {
        QVector<double> result;
        for (const QJsonValue &value : json.toArray()) {
            const double boundary = value.toDouble(-1);
            if (!(boundary >= (result.isEmpty() ? 0 : result.last())))
                return QVector<double>();
            result.append(boundary);
        }
        return result.size() > 1 && result.last() > 0 ? result : QVector<double>();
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
    const QJsonObject view = state.value(QStringLiteral("sheet")).toObject();
    if (view.value(QStringLiteral("sheets")).isArray()) {
        const QJsonArray all = view.value(QStringLiteral("sheets")).toArray();
        const int active = view.value(QStringLiteral("active")).toInt(-1);
        pages.clear();
        sheets.clear();
        sheet = -1;
        for (int index = 0; index < all.size(); ++index) {
            const QJsonObject one = all.at(index).toObject();
            if (one.value(QStringLiteral("hidden")).toBool())
                continue;
            if (index == active)
                sheet = sheets.size();
            sheets.append(Sheet{one.value(QStringLiteral("name")).toString(), index});
        }
        pageCount = sheets.size();
        const QJsonObject geometry = view.value(QStringLiteral("geometry")).toObject();
        columns = boundaries(geometry.value(QStringLiteral("cols")));
        rows = boundaries(geometry.value(QStringLiteral("rows")));
        frozenColumns = qMax(0, view.value(QStringLiteral("frozenCol")).toInt());
        frozenRows = qMax(0, view.value(QStringLiteral("frozenRow")).toInt());
    }
    if (changedPages) {
        for (const QString &page : state.value(QStringLiteral("dirtyPages")).toObject().keys())
            changedPages->append(page.toInt());
    }
    return true;
}
