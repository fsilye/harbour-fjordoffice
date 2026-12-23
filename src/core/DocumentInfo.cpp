// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentInfo.h"

#include <algorithm>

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
            add(DocumentInfo::Spreadsheet, "xls xlsx xlsm xltx ods ots csv tsv");
            add(DocumentInfo::Presentation, "ppt pptx pptm ppsx odp otp");
            add(DocumentInfo::Pdf, "pdf xps oxps djvu djv");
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

QString DocumentInfo::kindName(const QString &fileName)
{
    switch (kindOf(fileName)) {
    case Text: return QStringLiteral("text");
    case Spreadsheet: return QStringLiteral("spreadsheet");
    case Presentation: return QStringLiteral("presentation");
    case Pdf: return fileName.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive) ? QStringLiteral("pdf") : QStringLiteral("pages");
    case Unknown: break;
    }
    return QString();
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
    pdfEditor = state.value(QStringLiteral("pdf")).isObject();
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
        const QStringList dirty = state.value(QStringLiteral("dirtyPages")).toObject().keys();
        // A spreadsheet's engine has only the sheet it shows, which it calls page 0
        if (view.value(QStringLiteral("sheets")).isArray()) {
            if (!dirty.isEmpty() && sheet >= 0)
                changedPages->append(sheet);
        } else {
            for (const QString &page : dirty)
                changedPages->append(page.toInt());
        }
    }
    return true;
}

double DocumentInfo::partOf(int page, double mm) const
{
    const double height = pages.value(page).height();
    return height > 0 && mm > 0 ? qMin(mm / height, 0.999) : 0;
}

void DocumentInfo::readContents(const QByteArray &lines)
{
    contents.clear();
    for (const QByteArray &line : lines.split('\n')) {
        const QList<QByteArray> fields = line.split('\t');
        if (fields.size() < 4)
            continue;
        Entry entry;
        entry.title = QString::fromUtf8(fields.at(3)).simplified();
        entry.level = qBound(1, fields.at(0).toInt(), 100);
        const int page = fields.at(1).toInt();
        if (entry.title.isEmpty() || page < 0 || page >= pages.size())
            continue;
        entry.place = page + partOf(page, fields.at(2).toDouble());
        contents.append(entry);
    }
}

void DocumentInfo::readTextOptions(const QByteArray &json)
{
    const QJsonObject options = QJsonDocument::fromJson(json).object();
    text.encoding = options.value(QStringLiteral("encoding")).toInt(-1);
    text.delimiter = options.value(QStringLiteral("delimiter")).toInt(-1);
    if (!text.isValid())
        text = TextOptions();
}

namespace
{
    // Runs body in the PDF editor, with doc, viewer and area(page, rect): an area of sdkjs, in points
    // from the page's top left before it is turned, as [x, y, width, height] in mm on the page as
    // it is shown. Gives what body returns, or empty on an error
    QByteArray pdfScript(const char *body)
    {
        return QByteArrayLiteral("(function () { try {"
            " var doc = Asc.editor.getPDFDoc(), viewer = Asc.editor.getDocumentRenderer();"
            " if (!doc) return '';"
            " var area = function (page, rect) {"
            "  var info = viewer.file.pages[page], k = 25.4 / 72;"
            "  if (!info || !rect) return null;"
            "  var w = info.W * 25.4 / info.Dpi, h = info.H * 25.4 / info.Dpi;"
            "  var x = rect[0] * k, y = rect[1] * k, width = (rect[2] - rect[0]) * k, height = (rect[3] - rect[1]) * k;"
            "  var turned = ((viewer.getPageRotate(page) || 0) % 360 + 360) % 360;"
            "  if (turned === 90) return [h - y - height, x, height, width];"
            "  if (turned === 180) return [w - x - width, h - y - height, width, height];"
            "  if (turned === 270) return [y, w - x - width, height, width];"
            "  return [x, y, width, height]; };"
            " var line = function (text) { return String(text).replace(/[\\t\\r\\n]/g, ' '); };")
            + body + QByteArrayLiteral(" } catch (e) { eoEngine.reportError(e); return ''; } })()");
    }
}

QByteArray DocumentInfo::fieldsScript()
{
    // A group of radio buttons is filled if one of them is on
    return pdfScript(
        "var types = AscPDF.FIELD_TYPES, names = {};"
        " names[types.text] = 'text'; names[types.checkbox] = 'checkBox'; names[types.radiobutton] = 'radioButton';"
        " names[types.combobox] = 'comboBox'; names[types.listbox] = 'listBox'; names[types.signature] = 'signature';"
        " var widgets = doc.GetAllWidgets(), filled = {}, result = [];"
        " widgets.forEach(function (widget) {"
        "  var value = widget.GetValue();"
        "  if (value !== null && value !== undefined && value !== '' && value !== 'Off' && !(Array.isArray(value) && !value.length))"
        "   filled[widget.GetFullName()] = true; });"
        " widgets.forEach(function (widget) {"
        "  var page = widget.GetPage(), at = area(page, widget.GetRect());"
        "  if (!at || (widget.IsHidden && widget.IsHidden())) return;"
        "  result.push({ name: widget.GetFullName(), type: names[widget.GetType()] || 'button', page: page,"
        "   x: at[0], y: at[1], width: at[2], height: at[3],"
        "   required: !!widget.IsRequired() && !widget.IsReadOnly(), empty: !filled[widget.GetFullName()] }); });"
        " return JSON.stringify(result);");
}

// Its levels start at 2. How far down a turned page: not known, as in fo_contents()
QByteArray DocumentInfo::contentsScript()
{
    return pdfScript(
        "var items = JSON.parse(eoEngine.getFileOutline() || '[]'), top = 1e9, lines = '';"
        " items.forEach(function (item) { top = Math.min(top, item.level); });"
        " items.forEach(function (item) {"
        "  var y = viewer.getPageRotate(item.page) % 360 ? 0 : item.y || 0;"
        "  lines += (item.level - top + 1) + '\\t' + item.page + '\\t' + y + '\\t' + line(item.title) + '\\n'; });"
        " return lines;");
}

// Only the link annotations: sdkjs doesn't find web addresses in the text, as core does for
// fo_links()
QByteArray DocumentInfo::linksScript(int page)
{
    return pdfScript(QByteArray(
        "var page = " + QByteArray::number(page) + ", types = AscPDF.ACTIONS_TYPES, lines = '';"
        " doc.annots.forEach(function (annot) {"
        "  if (annot.GetType() !== AscPDF.ANNOTATIONS_TYPES.Link || annot.GetPage() !== page) return;"
        "  var at = area(page, annot.GetRect()), up = annot._triggers && annot._triggers.MouseUp;"
        "  if (!at || !up || !up.Actions) return;"
        "  up.Actions.forEach(function (action) {"
        "   var target = -1, y = 0, url = '';"
        "   if (action.type === types.GoTo) {"
        "    target = action.GetPageIdx();"
        "    var turned = target >= 0 ? viewer.getPageRotate(target) % 360 : 0;"
        "    y = action.rect && action.rect.top != null && !turned ? action.rect.top * 25.4 / 72 : 0;"
        "   } else if (action.type === types.URI) url = action.uri || '';"
        "   else return;"
        "   lines += at.join('\\t') + '\\t' + target + '\\t' + y + '\\t' + line(url) + '\\n'; }); });"
        " return lines;").constData());
}

void DocumentInfo::readFields(const QByteArray &json)
{
    fields.clear();
    for (const QJsonValue &value : QJsonDocument::fromJson(json).array()) {
        const QJsonObject object = value.toObject();
        Field field;
        field.name = object.value(QStringLiteral("name")).toString();
        field.type = object.value(QStringLiteral("type")).toString();
        field.page = object.value(QStringLiteral("page")).toInt(-1);
        if (field.page < 0 || field.page >= pages.size() || pages.at(field.page).isEmpty())
            continue;
        const QSizeF size = pages.at(field.page);
        field.area = QRectF(object.value(QStringLiteral("x")).toDouble() / size.width(),
                            object.value(QStringLiteral("y")).toDouble() / size.height(),
                            object.value(QStringLiteral("width")).toDouble() / size.width(),
                            object.value(QStringLiteral("height")).toDouble() / size.height());
        if (!field.area.isValid())
            continue;
        field.required = object.value(QStringLiteral("required")).toBool();
        field.empty = object.value(QStringLiteral("empty")).toBool(true);
        fields.append(field);
    }
}

QVector<DocumentInfo::Field> DocumentInfo::emptyRequired() const
{
    QVector<Field> result;
    for (const Field &field : fields)
        if (field.required && field.empty)
            result.append(field);
    std::stable_sort(result.begin(), result.end(), [](const Field &a, const Field &b) {
        return a.page != b.page ? a.page < b.page : a.area.y() < b.area.y();
    });
    return result;
}
