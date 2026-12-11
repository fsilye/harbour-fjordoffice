// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "TextSelection.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>

namespace
{
    const double Near = 0.05; // mm: areas closer than this on a line meet

    bool fits(int page, const DocumentInfo &info)
    {
        return page >= 0 && page < info.pages.size() && !info.pages.at(page).isEmpty();
    }

    QPointF part(double x, double y, const QSizeF &size)
    {
        return QPointF(x / size.width(), y / size.height());
    }

    // A line from (x1, y1) to (x2, y2) on a page, in mm: the cursor, or where a selection starts or ends
    TextSelection::Line lineOf(const QJsonObject &json, const DocumentInfo &info)
    {
        TextSelection::Line line;
        const int page = json.value(QStringLiteral("page")).toInt(-1);
        double values[4];
        const char *names[] = {"x1", "y1", "x2", "y2"};
        for (int i = 0; i < 4; ++i) {
            values[i] = json.value(QString::fromLatin1(names[i])).toDouble(NAN);
            if (!std::isfinite(values[i]))
                return line;
        }
        if (!fits(page, info))
            return line;
        line.page = page;
        line.top = part(values[0], values[1], info.pages.at(page));
        line.bottom = part(values[2], values[3], info.pages.at(page));
        return line;
    }

    QString number(double value)
    {
        return QString::number(value, 'f', 3);
    }

    QString quoted(const QString &text)
    {
        // A JSON string is a JavaScript string, but for these two
        QString json = QString::fromUtf8(QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact));
        json = json.mid(1, json.size() - 2);
        json.replace(QChar(0x2028), QStringLiteral("\\u2028"));
        json.replace(QChar(0x2029), QStringLiteral("\\u2029"));
        return json;
    }
}

void TextSelection::read(const QByteArray &state, const QByteArray &bounds, const DocumentInfo &info, bool editing)
{
    *this = TextSelection();
    const QJsonObject engine = QJsonDocument::fromJson(state).object();
    modified = engine.value(QStringLiteral("modified")).toBool();
    for (const QJsonValue &value : engine.value(QStringLiteral("selection")).toArray()) {
        const QJsonObject one = value.toObject();
        const int page = one.value(QStringLiteral("page")).toInt(-1);
        const QJsonArray points = one.value(QStringLiteral("points")).toArray();
        if (!fits(page, info) || points.size() != 8)
            continue;
        // Turned text has four corners; around them, then
        double left = HUGE_VAL, top = HUGE_VAL, right = -HUGE_VAL, bottom = -HUGE_VAL;
        for (int i = 0; i < 8; i += 2) {
            const double x = points.at(i).toDouble(), y = points.at(i + 1).toDouble();
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
        }
        // Pictures may reach beyond the page
        const QSizeF size = info.pages.at(page);
        left = std::max(left, 0.0);
        top = std::max(top, 0.0);
        right = std::min(right, size.width());
        bottom = std::min(bottom, size.height());
        if (!(right > left && bottom > top))
            continue;
        if (!areas.isEmpty()) {
            Area &last = areas.last();
            const QRectF was(last.rect.left() * size.width(), last.rect.top() * size.height(),
                             last.rect.width() * size.width(), last.rect.height() * size.height());
            if (last.page == page && std::abs(was.top() - top) < Near && std::abs(was.bottom() - bottom) < Near
                    && left <= was.right() + Near && right >= was.left() - Near) {
                left = std::min(left, was.left());
                right = std::max(right, was.right());
                last.rect = QRectF(part(left, top, size), part(right, bottom, size));
                continue;
            }
        }
        areas.append(Area{page, QRectF(part(left, top, size), part(right, bottom, size))});
    }
    const QJsonObject edges = QJsonDocument::fromJson(bounds).object();
    if (!areas.isEmpty()) {
        start = lineOf(edges.value(QStringLiteral("start")).toObject(), info);
        end = lineOf(edges.value(QStringLiteral("end")).toObject(), info);
    } else if (editing) {
        cursor = lineOf(engine.value(QStringLiteral("cursor")).toObject(), info);
    }
}

// sdkjs' own, which its mobile editors put their handles on; turned with text in a shape
const char *TextSelection::boundsScript()
{
    return "(function () { try {"
           " var bounds = Asc.editor.WordControl.m_oLogicDocument.GetSelectionBounds();"
           " if (!bounds || !bounds.Start || !bounds.End) return \"\";"
           " var matrix = Asc.editor.WordControl.m_oDrawingDocument.SelectionMatrix;"
           " function point(x, y) { return matrix ? [matrix.TransformPointX(x, y), matrix.TransformPointY(x, y)] : [x, y]; }"
           " function line(edge) { var top = point(edge.X, edge.Y), bottom = point(edge.X, edge.Y + edge.H);"
           " return { page: edge.Page, x1: top[0], y1: top[1], x2: bottom[0], y2: bottom[1] }; }"
           " return JSON.stringify({ start: line(bounds.Start), end: line(bounds.End) });"
           " } catch (e) { return \"\"; } })()";
}

QByteArray TextEdit::script(const QVector<QSizeF> &pages) const
{
    if (pages.isEmpty())
        return QByteArray();
    // The engine throws for places beside the pages
    const auto place = [&pages](const QPointF &at) {
        const int page = qBound(0, int(std::floor(at.y())), pages.size() - 1);
        const QSizeF size = pages.at(page);
        const double x = qBound(0.0, at.x(), 1.0) * size.width();
        const double y = qBound(0.0, at.y() - page, 1.0) * size.height();
        return QStringLiteral("%1, %2, %3").arg(page).arg(number(x), number(y));
    };
    QString script;
    switch (action) {
    case Edit:
        // Viewing: a press can't change anything, a content control's box for one
        script = QStringLiteral("Asc.editor.asc_setRestriction(Asc.c_oAscRestrictionType.%1); clear();")
                .arg(on ? QStringLiteral("None") : QStringLiteral("View"));
        break;
    case Clear:
        script = QStringLiteral("clear();");
        break;
    case SelectWords:
        // As a double click there, with the button held down and moved
        script = QStringLiteral("logic.RemoveSelection(); eoEngine.mouse(0, %1, 2); eoEngine.mouse(1, %2, 2);"
                                " eoEngine.mouse(2, %2, 2);").arg(place(from), place(to));
        break;
    case Select:
        script = QStringLiteral("eoEngine.select(%1, %2);").arg(place(from), place(to));
        break;
    case SelectAll:
        script = QStringLiteral("eoEngine.selectAll();");
        break;
    case PutCursor:
        script = QStringLiteral("logic.RemoveSelection(); eoEngine.mouse(0, %1, 1); eoEngine.mouse(2, %1, 1);").arg(place(from));
        break;
    case Copy:
        return "eoEngine.copy()";
    case Cut:
        // What it takes is copied first
        return "(function () { try { var copied = eoEngine.copy(); eoEngine.cut(); return copied; }"
               " catch (e) { eoEngine.reportError(e); return \"\"; } })()";
    case Paste:
        script = QStringLiteral("eoEngine.paste(%1, %2);").arg(quoted(text), quoted(internal));
        break;
    }
    // Without a selection the engine's cursor stays where it was; at the start of the page, if there was none
    return QStringLiteral("(function () { var logic = Asc.editor.WordControl.m_oLogicDocument;"
                          " function clear() { logic.RemoveSelection(); logic.UpdateSelection(); }"
                          " try { %1 } catch (e) { eoEngine.reportError(e); } return \"\"; })()").arg(script).toUtf8();
}
