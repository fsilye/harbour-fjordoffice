// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "TextSelection.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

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

// The toolbar's values ("interface", as sdkjs' asc_on* callbacks report them) and the format
// panel's ("format")
void TextFormat::read(const QJsonObject &state)
{
    *this = TextFormat();
    // A PDF's tools and what is selected
    const QJsonValue pdfState = state.value(QStringLiteral("pdf"));
    if (pdfState.isObject()) {
        const QJsonObject tools = pdfState.toObject();
        known = pdf = true;
        // sdkjs' eraser is its ink drawer too
        eraser = tools.value(QStringLiteral("inkEraser")).toBool();
        pen = tools.value(QStringLiteral("ink")).toBool() && !eraser;
        annotation = tools.value(QStringLiteral("annotation")).isObject();
        // A shape's text, or a cursor: in a free text annotation
        textBox = tools.value(QStringLiteral("textBox")).toBool() || state.value(QStringLiteral("cursor")).isObject();
        const QJsonObject field = tools.value(QStringLiteral("field")).toObject();
        const QString type = field.value(QStringLiteral("type")).toString();
        if (type == QLatin1String("comboBox") || type == QLatin1String("listBox")) {
            fieldType = type;
            for (const QJsonValue &option : field.value(QStringLiteral("options")).toArray())
                fieldOptions.append(option.toString());
            for (const QJsonValue &chosen : field.value(QStringLiteral("selected")).toArray())
                if (chosen.isDouble() && chosen.toInt() >= 0 && chosen.toInt() < fieldOptions.size())
                    fieldChosen.append(chosen.toInt());
        }
    }
    // A presentation: the slide commands work without text
    const int currentSlide = state.value(QStringLiteral("currentPage")).toInt(-1);
    if (currentSlide >= 0) {
        known = true;
        slide = currentSlide;
    }
    const QJsonObject format = state.value(QStringLiteral("format")).toObject();
    if (format.isEmpty() || !format.contains(QStringLiteral("FontSize")))
        return;
    const QJsonObject toolbar = state.value(QStringLiteral("interface")).toObject();
    known = true;
    bold = toolbar.value(QStringLiteral("Bold")).toBool();
    italic = toolbar.value(QStringLiteral("Italic")).toBool();
    underline = toolbar.value(QStringLiteral("Underline")).toBool();
    strikeout = format.value(QStringLiteral("Strikeout")).toBool();
    caps = format.value(QStringLiteral("Caps")).toBool();
    smallCaps = format.value(QStringLiteral("SmallCaps")).toBool();
    baseline = qBound(int(Normal), format.value(QStringLiteral("VertAlign")).toInt(), int(Superscript));
    font = format.value(QStringLiteral("FontName")).toString();
    size = format.value(QStringLiteral("FontSize")).toDouble();
    color = format.value(QStringLiteral("Color")).toString();
    highlight = format.value(QStringLiteral("Highlight")).toString();
    style = format.value(QStringLiteral("Style")).toString();
    const QJsonValue alignment = toolbar.value(QStringLiteral("PrAlign"));
    align = alignment.isDouble() ? qBound(int(AlignUnknown), alignment.toInt(), int(AlignJustify)) : int(AlignUnknown);
    list = qBound(int(NoList), format.value(QStringLiteral("List")).toInt(NoList), int(Numbers));
    lineRule = qBound(int(AtLeast), format.value(QStringLiteral("LineRule")).toInt(Multiple), int(Exactly));
    line = format.value(QStringLiteral("Line")).toDouble();
    spaceBefore = format.value(QStringLiteral("SpacingBefore")).toDouble();
    spaceAfter = format.value(QStringLiteral("SpacingAfter")).toDouble();
    firstLine = format.value(QStringLiteral("FirstLine")).toDouble();
    rtl = format.value(QStringLiteral("Rtl")).toBool();
    shading = format.value(QStringLiteral("Shading")).toString();
}

namespace
{
    struct ListKind
    {
        const char *name;
        const char *command;
    };

    // sdkjs' old list types and subtypes (NumberingCommon.js), and the engine's presets. In a list,
    // sdkjs changes all of its level; but none is only for the paragraphs at the cursor or selected,
    // as in Word
    const ListKind ListKinds[] = {
        {"none", "if (!logic.IsSelectionLocked(AscCommon.changestype_Paragraph_Properties)) {"
                 " logic.StartAction(AscDFH.historydescription_Document_SetParagraphNumbering);"
                 " logic.GetSelectedParagraphs().forEach(function (paragraph) { paragraph.RemoveNumPr(); });"
                 " logic.Recalculate(); logic.UpdateSelection(); logic.UpdateInterface(); logic.FinalizeAction(); }"},
        {"dot", "eoEngine.setList(0, 1);"},
        {"circle", "eoEngine.setList(0, 2);"},
        {"square", "eoEngine.setList(0, 3);"},
        {"dash", "eoEngine.setList(0, 8);"},
        {"1.", "eoEngine.setList(1, 1);"},
        {"1)", "eoEngine.setList(1, 2);"},
        {"I.", "eoEngine.setList(1, 3);"},
        {"A.", "eoEngine.setList(1, 4);"},
        {"a)", "eoEngine.setList(1, 5);"},
        {"a.", "eoEngine.setList(1, 6);"},
        {"i.", "eoEngine.setList(1, 7);"},
        {"1.1.", "eoEngine.setListPreset(\"multilevel\", 1);"},
        {"headings", "eoEngine.setListPreset(\"multilevel\", 6);"}
    };

    // Points as mm, as the paragraphs have them
    QString millimetres(double value)
    {
        return QString::number(value, 'f', 2);
    }
}

QStringList TextEdit::listKinds()
{
    QStringList names;
    for (const ListKind &kind : ListKinds)
        names.append(QLatin1String(kind.name));
    return names;
}

void TextSelection::read(const QByteArray &state, const QByteArray &bounds, const DocumentInfo &info, bool editing)
{
    *this = TextSelection();
    const QJsonObject engine = QJsonDocument::fromJson(state).object();
    modified = engine.value(QStringLiteral("modified")).toBool();
    const QJsonObject edges = QJsonDocument::fromJson(bounds).object();
    canUndo = edges.value(QStringLiteral("canUndo")).toBool();
    canRedo = edges.value(QStringLiteral("canRedo")).toBool();
    // A spreadsheet's cells
    const QJsonObject sheet = engine.value(QStringLiteral("sheet")).toObject();
    if (sheet.contains(QStringLiteral("col"))) {
        const QJsonObject state = engine.value(QStringLiteral("interface")).toObject();
        canUndo = state.value(QStringLiteral("CanUndo")).toBool();
        canRedo = state.value(QStringLiteral("CanRedo")).toBool();
        cells.col = sheet.value(QStringLiteral("col")).toInt(-1);
        cells.row = sheet.value(QStringLiteral("row")).toInt(-1);
        cells.c1 = sheet.value(QStringLiteral("c1")).toInt(cells.col);
        cells.r1 = sheet.value(QStringLiteral("r1")).toInt(cells.row);
        cells.c2 = sheet.value(QStringLiteral("c2")).toInt(cells.col);
        cells.r2 = sheet.value(QStringLiteral("r2")).toInt(cells.row);
        cells.name = sheet.value(QStringLiteral("name")).toString();
        cells.text = sheet.value(QStringLiteral("text")).toString();
    }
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
    for (const QJsonValue &value : engine.value(QStringLiteral("drawings")).toArray()) {
        const QJsonObject one = value.toObject();
        const int page = one.value(QStringLiteral("page")).toInt(-1);
        const QJsonArray points = one.value(QStringLiteral("points")).toArray();
        if (!fits(page, info) || points.size() != 8)
            continue;
        Drawing drawing;
        drawing.page = page;
        for (int i = 0; i < 8; i += 2)
            drawing.corners.append(part(points.at(i).toDouble(), points.at(i + 1).toDouble(), info.pages.at(page)));
        drawing.canMove = one.value(QStringLiteral("canMove")).toBool();
        drawing.canResize = one.value(QStringLiteral("canResize")).toBool();
        drawings.append(drawing);
    }
    const QJsonValue found = engine.value(QStringLiteral("search"));
    if (found.isObject()) {
        search.count = found.toObject().value(QStringLiteral("count")).toInt();
        search.current = found.toObject().value(QStringLiteral("current")).toInt(-1);
        search.replaced = found.toObject().value(QStringLiteral("replaced")).toInt(-1);
    }
    const QJsonObject to = engine.value(QStringLiteral("navigate")).toObject();
    const int toPage = to.value(QStringLiteral("page")).toInt(-1);
    if (fits(toPage, info) && info.pages.at(toPage).height() > 0)
        navigate = toPage + qBound(0.0, to.value(QStringLiteral("y")).toDouble() / info.pages.at(toPage).height(), 0.999);
    if (editing) {
        format.read(engine);
        formatCopied = edges.value(QStringLiteral("formatCopied")).toBool();
        const QJsonObject table = edges.value(QStringLiteral("table")).toObject();
        format.inTable = !table.isEmpty();
        format.canMerge = table.value(QStringLiteral("merge")).toBool();
        format.canSplit = table.value(QStringLiteral("split")).toBool();
        format.tableStyle = table.value(QStringLiteral("style")).toString();
        format.tableStyleName = table.value(QStringLiteral("styleName")).toString();
        format.rows = table.value(QStringLiteral("rows")).toInt();
        format.columns = table.value(QStringLiteral("columns")).toInt();
        const QJsonObject picture = edges.value(QStringLiteral("picture")).toObject();
        format.picture = !picture.isEmpty();
        format.wrap = picture.value(QStringLiteral("wrap")).toInt(-1);
        format.link = edges.value(QStringLiteral("link")).toString();
        const QJsonObject page = edges.value(QStringLiteral("page")).toObject();
        format.pageWidth = page.value(QStringLiteral("width")).toDouble();
        format.pageHeight = page.value(QStringLiteral("height")).toDouble();
        format.landscape = page.value(QStringLiteral("landscape")).toBool();
        format.margins = QMarginsF(page.value(QStringLiteral("left")).toDouble(), page.value(QStringLiteral("top")).toDouble(),
                                   page.value(QStringLiteral("right")).toDouble(), page.value(QStringLiteral("bottom")).toDouble());
        format.pageColumns = page.value(QStringLiteral("columns")).toInt(1);
        format.watermark = edges.value(QStringLiteral("watermark")).toString();
        const QJsonObject structure = engine.value(QStringLiteral("structure")).toObject();
        format.inHeaderFooter = structure.value(QStringLiteral("inHeaderFooter")).toBool();
        format.differentFirst = structure.value(QStringLiteral("differentFirst")).toBool();
        format.differentOddEven = structure.value(QStringLiteral("differentOddEven")).toBool();
        format.inNote = structure.value(QStringLiteral("inNote")).toBool();
        const QJsonObject slide = edges.value(QStringLiteral("slide")).toObject();
        if (format.slide >= 0 && !slide.isEmpty()) {
            format.slideCount = slide.value(QStringLiteral("count")).toInt();
            format.slideHidden = slide.value(QStringLiteral("hidden")).toBool();
            format.layout = slide.value(QStringLiteral("layout")).toInt(-1);
            format.layoutName = slide.value(QStringLiteral("layoutName")).toString();
        }
    }
    if (!areas.isEmpty()) {
        start = lineOf(edges.value(QStringLiteral("start")).toObject(), info);
        end = lineOf(edges.value(QStringLiteral("end")).toObject(), info);
        // The PDF editor has none: the first area's left edge, the last one's right edge
        if ((!start.isValid() || !end.isValid()) && engine.value(QStringLiteral("pdf")).isObject()) {
            const Area &first = areas.first(), &last = areas.last();
            start = Line{first.page, first.rect.topLeft(), first.rect.bottomLeft()};
            end = Line{last.page, last.rect.topRight(), last.rect.bottomRight()};
        }
    } else if (editing) {
        cursor = lineOf(engine.value(QStringLiteral("cursor")).toObject(), info);
        if (cursor.isValid()) {
            before = edges.value(QStringLiteral("before")).toString();
            after = edges.value(QStringLiteral("after")).toString();
        }
    }
}

void TextSelection::leaveOut(const QString &composed)
{
    if (!composed.isEmpty() && before.endsWith(composed))
        before.chop(composed.size());
}

// sdkjs' own, which its mobile editors put their handles on; turned with text in a shape. The text
// around the cursor as Paragraph.GetCurrentSentence() reads it, from the paragraph's start
const char *TextSelection::boundsScript()
{
    return "(function () { try {"
           " var logic = Asc.editor.WordControl.m_oLogicDocument;"
           " var result = { canUndo: Asc.editor.asc_getCanUndo(), canRedo: Asc.editor.asc_getCanRedo(),"
           " formatCopied: !!Asc.editor.getFormatPainterData() };"
           // A presentation: its current slide, which has the text being edited too (sdkjs counts
           // a shape's text from its page 0)
           " var presentation = typeof logic.GetSlidesCount === \"function\", currentSlide = presentation ? logic.CurPage : -1;"
           " if (presentation) { try { var slide = logic.Slides[currentSlide];"
           "  result.slide = { count: logic.GetSlidesCount(), hidden: !!slide && !slide.isVisible(),"
           "   layout: slide && slide.Layout ? logic.GetAllLayouts().indexOf(slide.Layout) : -1,"
           "   layoutName: slide && slide.Layout ? String(slide.Layout.getName() || \"\") : \"\" }; } catch (e) {} }"
           " function selecting() {"
           "  if (!presentation) return logic.IsSelectionUse();"
           "  var controller = logic.GetCurrentController(), content = controller && controller.getTargetDocContent();"
           "  return !!content && content.IsSelectionUse() && !content.IsSelectionEmpty(); }"
           // The table at the cursor: what the ribbon's Table tab needs
           " var elements = Asc.editor.getSelectedElements() || [];"
           " try { for (var i = 0; i < elements.length; ++i) {"
           "  if (elements[i].get_ObjectType() !== Asc.c_oAscTypeSelectElement.Table) continue;"
           "  var properties = elements[i].get_ObjectValue(), styleId = properties.get_TableStyle(), style = styleId && logic.Styles ? logic.Styles.Get(styleId) : null;"
           "  var current = logic.GetCurrentParagraph(), cell = current && current.IsTableCellContent(true), table = cell && cell.GetTable();"
           // A presentation's table selected as a whole: its frame's
           "  if (!table && presentation) { var controller = logic.GetCurrentController(), frames = controller ? controller.getSelectedArray() : [];"
           "   table = frames.length === 1 && frames[0].graphicObject && frames[0].graphicObject.GetRowsCount ? frames[0].graphicObject : null; }"
           "  result.table = { merge: !!Asc.editor.CheckBeforeMergeCells(), split: !!Asc.editor.CheckBeforeSplitCells(),"
           "   style: typeof styleId === \"string\" ? styleId : \"\", styleName: style && style.GetName ? String(style.GetName() || \"\") : \"\","
           "   rows: table && table.GetRowsCount ? Number(table.GetRowsCount()) : 0,"
           "   columns: table && table.TableGrid ? Number(table.TableGrid.length) : 0 };"
           " } } catch (e) {}"
           // A picture, not a shape; and a link at the cursor
           " for (var j = 0; j < elements.length; ++j) {"
           "  var element = elements[j].get_ObjectValue();"
           "  if (elements[j].get_ObjectType() === Asc.c_oAscTypeSelectElement.Image && element.get_ImageUrl && element.get_ImageUrl())"
           "   result.picture = { wrap: element.get_WrappingStyle() };"
           "  if (elements[j].get_ObjectType() === Asc.c_oAscTypeSelectElement.Hyperlink)"
           "   result.link = element.get_Value() || \"\";"
           " }"
           // The section's page setup, and the watermark
           " try { result.page = JSON.parse(eoEngine.getPageSetup()); } catch (e) {}"
           " try { var watermark = Asc.editor.asc_GetWatermarkProps();"
           "  result.watermark = watermark.get_Type() === Asc.c_oAscWatermarkType.Text ? watermark.get_Text() || \"\" : \"\"; } catch (e) {}"
           " var bounds = logic.GetSelectionBounds();"
           " var matrix = Asc.editor.WordControl.m_oDrawingDocument.SelectionMatrix;"
           // A presentation's are in its shape: placed on the slide as the text is
           " if (presentation) { var inShape = logic.GetCurrentParagraph();"
           "  matrix = inShape && inShape.Get_ParentTextTransform ? inShape.Get_ParentTextTransform() : null; }"
           " function point(x, y) { return matrix ? [matrix.TransformPointX(x, y), matrix.TransformPointY(x, y)] : [x, y]; }"
           // Not in a presentation's table: there they aren't numbers
           " function line(edge) { if (typeof edge.X !== \"number\" || typeof edge.Y !== \"number\" || typeof edge.H !== \"number\") return null;"
           " var top = point(edge.X, edge.Y), bottom = point(edge.X, edge.Y + edge.H);"
           " return { page: presentation ? currentSlide : edge.Page, x1: top[0], y1: top[1], x2: bottom[0], y2: bottom[1] }; }"
           " if (bounds && bounds.Start && bounds.End) { var start = line(bounds.Start), end = line(bounds.End);"
           "  if (start && end) { result.start = start; result.end = end; } }"
           " if (!selecting()) {"
           "  var paragraph = logic.GetCurrentParagraph();"
           "  if (paragraph && paragraph.GetStartPos && !paragraph.IsSelectionUse()) {"
           "   var state = paragraph.SaveSelectionState(), at = paragraph.Get_ParaContentPos(false, false);"
           // A picture, a page number or a watermark in it make the clear text null: without them then
           "   function text(from, to) { paragraph.Selection.Use = true; paragraph.Set_SelectionContentPos(from, to);"
           "    var clear = paragraph.GetSelectedText(true, { Numbering: false });"
           "    return clear !== null ? clear : paragraph.GetSelectedText(false, { Numbering: false }) || \"\"; }"
           "   try { result.before = text(paragraph.GetStartPos(), at).slice(-500);"
           "    result.after = text(at, paragraph.GetEndPos(false)).slice(0, 500); }"
           "   finally { paragraph.LoadSelectionState(state); }"
           "  }"
           " }"
           " return JSON.stringify(result);"
           " } catch (e) { return \"\"; } })()";
}

// As Qt's text fields: the replaced text goes, the text comes in its place, and the cursor is
// after it. The engine counts letters as JavaScript does, as Qt
QString TextEdit::typeScript() const
{
    QString script;
    const auto keys = [&script](int code, int times) {
        if (times > 0)
            script += QStringLiteral("for (var i = 0; i < %1; ++i) eoEngine.keyDown(%2, false, false);").arg(times).arg(code);
    };
    if (dropComposed)
        script += QStringLiteral("eoEngine.setComposingText(\"\"); eoEngine.finishComposingText();");
    if (replaceLength > 0) {
        // To the end of it, and back over it
        const int end = replaceStart + replaceLength;
        keys(Right, end);
        keys(Left, -end);
        keys(Backspace, replaceLength);
    }
    // A new line is the Enter key; only the first piece takes the place of the composed text
    const QStringList pieces = text.split(QLatin1Char('\n'));
    for (int i = 0; i < pieces.size(); ++i) {
        if (i > 0)
            keys(Enter, 1);
        if (!pieces.at(i).isEmpty())
            script += QStringLiteral("eoEngine.commitText(%1);").arg(quoted(pieces.at(i)));
    }
    if (!compose.isEmpty())
        script += QStringLiteral("eoEngine.setComposingText(%1);").arg(quoted(compose));
    return script;
}

// The engine's toolbar commands. A word the keyboard composed is done first
QString TextEdit::formatScript() const
{
    static const QRegularExpression Hex(QStringLiteral("^([0-9A-Fa-f]{6})?$"));
    static const QRegularExpression HexOrTheme(QStringLiteral("^([0-9A-Fa-f]{6}|theme:[0-9]{1,2})?$"));
    const QString color = text.startsWith(QLatin1String("theme:")) ? text : text.toUpper();
    const QString on = QLatin1String(this->on ? "true" : "false");
    QString command;
    switch (property) {
    case Bold:
        command = QStringLiteral("eoEngine.setBold(%1);").arg(on);
        break;
    case Italic:
        command = QStringLiteral("eoEngine.setItalic(%1);").arg(on);
        break;
    case Underline:
        command = QStringLiteral("eoEngine.setUnderline(%1);").arg(on);
        break;
    case Strikeout:
        command = QStringLiteral("eoEngine.setStrikeout(%1);").arg(on);
        break;
    case Baseline:
        command = QStringLiteral("eoEngine.setBaseline(%1);").arg(qBound(0, int(value), 2));
        break;
    case Font:
        if (!text.trimmed().isEmpty())
            command = QStringLiteral("eoEngine.setFontName(%1);").arg(quoted(text.trimmed()));
        break;
    case Size:
        // As the web editor's field: from 1 to 300, in half points
        if (value >= 1 && value <= 300)
            command = QStringLiteral("eoEngine.setFontSize(%1);").arg(std::round(value * 2) / 2);
        break;
    case Color:
        if (HexOrTheme.match(text).hasMatch())
            command = QStringLiteral("eoEngine.setTextColor(\"%1\");").arg(color);
        break;
    case Highlight:
        if (Hex.match(text).hasMatch())
            command = QStringLiteral("eoEngine.setHighlight(\"%1\");").arg(color);
        break;
    case Caps:
        command = QStringLiteral("eoEngine.setCaps(%1);").arg(on);
        break;
    case SmallCaps:
        command = QStringLiteral("eoEngine.setSmallCaps(%1);").arg(on);
        break;
    case TextCase: // of the word at the cursor, without a selection
        if (value >= 0 && value <= 4)
            command = QStringLiteral("Asc.editor.asc_ChangeTextCase(%1);").arg(int(value));
        break;
    case ClearFormat:
        command = QStringLiteral("eoEngine.clearFormatting();");
        break;
    case CopyFormat:
        command = QStringLiteral("logic.Document_Format_Copy();");
        break;
    case PasteFormat: // as sdkjs' own shortcut
        command = QStringLiteral("if (!logic.IsSelectionLocked(AscCommon.changestype_Paragraph_Content)) {"
                                 " logic.StartAction(AscDFH.historydescription_Document_FormatPasteHotKey);"
                                 " logic.Document_Format_Paste(); logic.FinalizeAction(); }");
        break;
    case Style:
        if (!text.trimmed().isEmpty())
            command = QStringLiteral("eoEngine.setStyle(%1);").arg(quoted(text.trimmed()));
        break;
    case Align:
        if (value >= TextFormat::AlignRight && value <= TextFormat::AlignJustify)
            command = QStringLiteral("eoEngine.setAlign(%1);").arg(int(value));
        break;
    case List:
        for (const ListKind &kind : ListKinds) {
            if (text == QLatin1String(kind.name))
                command = QLatin1String(kind.command);
        }
        break;
    case Indent:
        command = QStringLiteral("eoEngine.indent(%1);").arg(on);
        break;
    case LineSpacing:
        if (value >= 0.5 && value <= 10)
            command = QStringLiteral("eoEngine.setLineSpacing(%1, %2);").arg(int(TextFormat::Multiple)).arg(value);
        break;
    case SpaceBefore:
        if (value >= 0 && value <= 500)
            command = QStringLiteral("Asc.editor.put_LineSpacingBeforeAfter(0, %1);").arg(millimetres(value));
        break;
    case SpaceAfter:
        if (value >= 0 && value <= 500)
            command = QStringLiteral("Asc.editor.put_LineSpacingBeforeAfter(1, %1);").arg(millimetres(value));
        break;
    case FirstLine:
        if (value >= -500 && value <= 500)
            command = QStringLiteral("eoEngine.setFirstLineIndent(%1);").arg(millimetres(value));
        break;
    case Rtl:
        command = QStringLiteral("eoEngine.setRtl(%1);").arg(on);
        break;
    case Shading:
        if (HexOrTheme.match(text).hasMatch())
            command = QStringLiteral("eoEngine.setParagraphShading(\"%1\");").arg(color);
        break;
    case RestartNumbering:
        command = QStringLiteral("eoEngine.restartNumbering();");
        break;
    case ContinueNumbering:
        command = QStringLiteral("eoEngine.continueNumbering();");
        break;
    case InsertTable: {
        static const QRegularExpression Size(QStringLiteral("^([0-9]{1,2})x([0-9]{1,3})$"));
        const QRegularExpressionMatch size = Size.match(text);
        // As the web editor: at most 63 columns
        if (size.hasMatch() && size.captured(1).toInt() >= 1 && size.captured(1).toInt() <= 63 && size.captured(2).toInt() >= 1)
            command = QStringLiteral("eoEngine.insertTable(%1, %2);").arg(size.captured(1).toInt()).arg(size.captured(2).toInt());
        break;
    }
    case TableStyle:
        if (!text.isEmpty())
            command = QStringLiteral("eoEngine.setTableStyle(%1);").arg(quoted(text));
        break;
    case TableAction:
        if (tableActions().contains(text))
            command = QStringLiteral("eoEngine.tableAction(\"%1\");").arg(text);
        break;
    case Wrap: {
        const int style = int(value);
        if (style == value && style >= 0 && style <= 6 && style != 3)
            command = QStringLiteral("var picture = new Asc.asc_CImgProperty(); picture.put_WrappingStyle(%1);"
                                     " Asc.editor.ImgApply(picture);").arg(style);
        break;
    }
    case OriginalSize:
        // At 96 pixels to the inch, as sdkjs counts it; no larger than the page's margins let it be
        command = QStringLiteral("var size = Asc.editor.get_OriginalSizeImage(); if (size) {"
                                 " var w = size.get_ImageWidth(), h = size.get_ImageHeight();"
                                 " var frame = logic.GetPageContentFrame(logic.CurPage);"
                                 " var scale = Math.min(1, (frame.XLimit - frame.X) / w, (frame.YLimit - frame.Y) / h);"
                                 " var picture = new Asc.asc_CImgProperty(); picture.put_Width(w * scale);"
                                 " picture.put_Height(h * scale); Asc.editor.ImgApply(picture); }");
        break;
    case PageSize:
        for (const auto &size : pageSizes()) {
            if (text == QLatin1String(size.name))
                command = QStringLiteral("eoEngine.setPageSetup({ width: %1, height: %2 });").arg(number(size.width), number(size.height));
        }
        break;
    case Orientation:
        if (value == 0 || value == 1)
            command = QStringLiteral("eoEngine.setPageSetup({ landscape: %1 });").arg(QLatin1String(value == 1 ? "true" : "false"));
        break;
    case Margins:
        for (const auto &set : marginSets()) {
            if (text == QLatin1String(set.name))
                command = QStringLiteral("eoEngine.setPageSetup({ left: %1, top: %2, right: %3, bottom: %4 });")
                        .arg(number(set.left), number(set.top), number(set.right), number(set.bottom));
        }
        break;
    case Columns:
        if (value == 1 || value == 2 || value == 3)
            command = QStringLiteral("eoEngine.setPageSetup({ columns: %1 });").arg(int(value));
        break;
    case Watermark: {
        const QString mark = text.trimmed();
        if (mark.isEmpty()) {
            command = QStringLiteral("Asc.editor.asc_WatermarkRemove();");
        } else if (mark.size() <= 40 && !mark.contains(QLatin1Char('\n'))) {
            // Across the page, as large as it fits
            const int points = qBound(36, 1100 / qMax(4, int(mark.size())), 120);
            command = QStringLiteral("var mark = new Asc.CAscWatermarkProperties(); mark.put_Api(Asc.editor);"
                                     " mark.put_Type(Asc.c_oAscWatermarkType.Text); mark.put_Text(%1); mark.put_IsDiagonal(true);"
                                     " mark.put_Opacity(128); var look = new Asc.CTextProp();"
                                     " look.put_FontFamily(new AscCommon.asc_CTextFontFamily({ Name: \"Calibri\", Index: -1 }));"
                                     " look.put_FontSize(%2); look.put_Color(AscCommon.CreateAscColorCustom(192, 192, 192));"
                                     " mark.put_TextPr(look); Asc.editor.asc_SetWatermarkProps(mark);").arg(quoted(mark)).arg(points);
        }
        break;
    }
    case Break:
        if (text == QLatin1String("page") || text == QLatin1String("sectionNextPage") || text == QLatin1String("sectionContinuous")
            || text == QLatin1String("column"))
            command = QStringLiteral("eoEngine.insertBreak(\"%1\");").arg(text);
        break;
    case HeaderFooter:
        if (text == QLatin1String("close"))
            command = QStringLiteral("eoEngine.endHeaderFooter();");
        else if ((text == QLatin1String("header") || text == QLatin1String("footer")) && value >= 0 && value == int(value))
            command = QStringLiteral("eoEngine.editHeaderFooter(%1, %2);").arg(int(value)).arg(QLatin1String(text == QLatin1String("footer") ? "true" : "false"));
        break;
    case DifferentFirst:
    case DifferentOddEven:
        command = QStringLiteral("eoEngine.setHeaderFooterOption(\"%1\", %2);")
                .arg(QLatin1String(property == DifferentFirst ? "differentFirst" : "differentOddEven"), QLatin1String(this->on ? "true" : "false"));
        break;
    case PageNumber: {
        // where: 1 header, 2 footer, -1 at the cursor; align: 0 right, 1 left, 2 center
        static const QRegularExpression Place(QStringLiteral("^(header|footer)-(left|center|right)$"));
        const QRegularExpressionMatch place = Place.match(text);
        if (text == QLatin1String("here"))
            command = QStringLiteral("eoEngine.insertPageNumber(-1, 0);");
        else if (place.hasMatch())
            command = QStringLiteral("eoEngine.insertPageNumber(%1, %2);").arg(place.captured(1) == QLatin1String("header") ? 1 : 2)
                    .arg(place.captured(2) == QLatin1String("right") ? 0 : place.captured(2) == QLatin1String("left") ? 1 : 2);
        break;
    }
    case Note:
        if (text == QLatin1String("footnote"))
            command = QStringLiteral("eoEngine.addFootnote();");
        else if (text == QLatin1String("endnote"))
            command = QStringLiteral("eoEngine.addEndnote();");
        else if (text == QLatin1String("back"))
            command = QStringLiteral("eoEngine.endNoteEditing();");
        break;
    case FootnoteFormat:
    case EndnoteFormat:
        if (noteFormats().contains(text)) {
            const QLatin1String endnote(property == EndnoteFormat ? "true" : "false");
            command = QStringLiteral("var notes = JSON.parse(eoEngine.getNoteSettings(%1)); notes.format = \"%2\";"
                                     " eoEngine.setNoteSettings(%1, notes);").arg(endnote, text);
        }
        break;
    case MarkHighlight:
    case MarkUnderline:
    case MarkStrikeout:
        if (isColor(text))
            command = QStringLiteral("eoEngine.markup(\"%1\", \"%2\");")
                    .arg(QLatin1String(property == MarkHighlight ? "highlight" : property == MarkUnderline ? "underline" : "strikeout"), text);
        break;
    case Pen:
        if (!this->on)
            command = QStringLiteral("eoEngine.stopInk();");
        else if (isColor(text) && value > 0)
            command = QStringLiteral("eoEngine.stopInk(); eoEngine.startInk(\"%1\", %2, 1);").arg(text, number(qMin(value, 20.0)));
        break;
    case Eraser:
        // One tool at a time
        command = this->on ? QStringLiteral("eoEngine.stopInk(); eoEngine.startInkEraser();") : QStringLiteral("eoEngine.stopInk();");
        break;
    case DeleteAnnotation:
        command = QStringLiteral("var pdf = Asc.editor.getPDFDoc(); if (pdf && pdf.mouseDownAnnot) eoEngine.deleteSelection();");
        break;
    case FieldOption:
        if (value >= 0 && value < 10000)
            command = QStringLiteral("eoEngine.selectFieldOption(%1);").arg(int(value));
        break;
    case Contents:
        if (text == QLatin1String("insert"))
            command = QStringLiteral("eoEngine.addTableOfContents();");
        else if (text == QLatin1String("update"))
            command = QStringLiteral("eoEngine.updateTableOfContents();");
        break;
    case Find:
        // sdkjs stops at the last match (the first, going back): from the other end again then
        if (!text.isEmpty())
            command = QStringLiteral("var matches = logic.SearchEngine;"
                                     " if (matches && matches.Count > 0 && matches.GetElementIndexById(matches.CurId) === (%4 ? matches.Count - 1 : 0)) {"
                                     " logic.RemoveSelection(); if (%4) logic.MoveCursorToStartOfDocument(); else logic.MoveCursorToEndPos(false);"
                                     " logic.Document_UpdateSelectionState(); }"
                                     " eoEngine.find(%1, %2, %3, %4);").arg(quoted(text))
                    .arg(QLatin1String(int(value) & MatchCase ? "true" : "false"), QLatin1String(int(value) & WholeWords ? "true" : "false"),
                         QLatin1String(this->on ? "true" : "false"));
        break;
    case Replace:
        if (!text.isEmpty())
            command = QStringLiteral("eoEngine.replace(%1, %2, %3, %4, %5);").arg(quoted(text), quoted(replacement))
                    .arg(QLatin1String(int(value) & MatchCase ? "true" : "false"), QLatin1String(int(value) & WholeWords ? "true" : "false"),
                         QLatin1String(this->on ? "true" : "false"));
        break;
    case EndFind:
        command = QStringLiteral("eoEngine.endFind();");
        break;
    case DeleteDrawing: // as the Delete key does it
        command = QStringLiteral("if (Asc.editor.getSelectedElements().some(function (e)"
                                 " { return e.get_ObjectType() === Asc.c_oAscTypeSelectElement.Image; })) eoEngine.keyDown(46, false, false);");
        break;
    case Slide:
        if (text == QLatin1String("add"))
            command = QStringLiteral("eoEngine.addSlide();");
        else if (text == QLatin1String("duplicate"))
            command = QStringLiteral("eoEngine.duplicateSlide();");
        else if (text == QLatin1String("delete")) // not the last one
            command = QStringLiteral("if (logic.GetSlidesCount() > 1) eoEngine.deleteSlide();");
        else if (text == QLatin1String("earlier"))
            command = QStringLiteral("eoEngine.moveSlide(logic.CurPage - 1);");
        else if (text == QLatin1String("later"))
            command = QStringLiteral("eoEngine.moveSlide(logic.CurPage + 1);");
        else if (text == QLatin1String("hide") || text == QLatin1String("show"))
            command = QStringLiteral("eoEngine.hideSlide(%1);").arg(QLatin1String(text == QLatin1String("hide") ? "true" : "false"));
        else if (text == QLatin1String("go") && value >= 0 && value < 100000)
            command = QStringLiteral("eoEngine.gotoSlide(%1);").arg(int(value));
        break;
    case Layout:
        if (value >= 0 && value < 10000)
            command = QStringLiteral("eoEngine.setLayout(%1);").arg(int(value));
        break;
    case Link: {
        const QString address = text.trimmed();
        // Changes the one at the cursor, or makes one of the selected text, or of the address
        if (address.isEmpty())
            command = QStringLiteral("Asc.editor.getSelectedElements().forEach(function (e) {"
                                     " if (e.get_ObjectType() === Asc.c_oAscTypeSelectElement.Hyperlink) Asc.editor.remove_Hyperlink(e.get_ObjectValue()); });");
        else if (isLink(address))
            command = QStringLiteral("var address = %1, old = null;"
                                     " Asc.editor.getSelectedElements().forEach(function (e) {"
                                     "  if (e.get_ObjectType() === Asc.c_oAscTypeSelectElement.Hyperlink) old = e.get_ObjectValue(); });"
                                     " if (old) { old.put_Text(old.get_Text() === old.get_Value() ? address : null);"
                                     "  old.put_Value(address); Asc.editor.change_Hyperlink(old); }"
                                     " else { var link = new Asc.CHyperlinkProperty(); link.put_Value(address);"
                                     "  link.put_Text(logic.IsSelectionUse() ? null : address); Asc.editor.add_Hyperlink(link); }").arg(quoted(address));
        break;
    }
    }
    return command.isEmpty() ? command : QStringLiteral("eoEngine.finishComposingText(); ") + command;
}

const QVector<TextEdit::PaperSize> &TextEdit::pageSizes()
{
    static const QVector<PaperSize> sizes = {
        {"A3", 297, 420}, {"A4", 210, 297}, {"A5", 148, 210}, {"B5", 176, 250},
        {"Letter", 215.9, 279.4}, {"Legal", 215.9, 355.6}
    };
    return sizes;
}

const QStringList &TextEdit::noteFormats()
{
    static const QStringList formats = {QStringLiteral("decimal"), QStringLiteral("lowerLetter"), QStringLiteral("upperLetter"),
                                        QStringLiteral("lowerRoman"), QStringLiteral("upperRoman")};
    return formats;
}

const QVector<TextEdit::MarginSet> &TextEdit::marginSets()
{
    static const QVector<MarginSet> sets = {
        {"normal", 25.4, 25.4, 25.4, 25.4}, {"narrow", 12.7, 12.7, 12.7, 12.7},
        {"moderate", 19.05, 25.4, 19.05, 25.4}, {"wide", 50.8, 25.4, 50.8, 25.4}
    };
    return sets;
}

QString TextEdit::pageSizeName(double width, double height)
{
    const double shorter = qMin(width, height), longer = qMax(width, height);
    for (const PaperSize &size : pageSizes()) {
        if (qAbs(size.width - shorter) < 1 && qAbs(size.height - longer) < 1)
            return QLatin1String(size.name);
    }
    return QString();
}

QString TextEdit::marginSetName(const QMarginsF &margins)
{
    for (const MarginSet &set : marginSets()) {
        if (qAbs(set.left - margins.left()) < 0.5 && qAbs(set.top - margins.top()) < 0.5
            && qAbs(set.right - margins.right()) < 0.5 && qAbs(set.bottom - margins.bottom()) < 0.5)
            return QLatin1String(set.name);
    }
    return QString();
}

bool TextEdit::isColor(const QString &text)
{
    static const QRegularExpression Color(QStringLiteral("^[0-9A-Fa-f]{6}$"));
    return Color.match(text).hasMatch();
}

bool TextEdit::isLink(const QString &text)
{
    static const QRegularExpression Address(QStringLiteral("^(https?://|mailto:)\\S+$"), QRegularExpression::CaseInsensitiveOption);
    return Address.match(text.trimmed()).hasMatch();
}

QStringList TextEdit::tableActions()
{
    return {QStringLiteral("rowAbove"), QStringLiteral("rowBelow"), QStringLiteral("columnLeft"), QStringLiteral("columnRight"),
            QStringLiteral("deleteRow"), QStringLiteral("deleteColumn"), QStringLiteral("deleteTable"), QStringLiteral("merge"),
            QStringLiteral("split"), QStringLiteral("select")};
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
        // The engine counts the document as unchanged after that
        // A PDF's form fields are filled with OnlyForms, as pdf.js opens it: with None its fields
        // are designed instead
        script = QStringLiteral("var changed = Asc.editor.isDocumentModified(), types = Asc.c_oAscRestrictionType;"
                                " var pdf = Asc.editor.isPdfEditor && Asc.editor.isPdfEditor();"
                                " Asc.editor.asc_setRestriction(%1); clear();"
                                " if (changed) Asc.editor.SetDocumentModified(true);")
                .arg(on ? QStringLiteral("pdf ? types.OnlyForms : types.None") : QStringLiteral("types.View"));
        // A PDF's pen and eraser stop with editing
        if (!on)
            script += QStringLiteral(" if (Asc.editor.isPdfEditor && Asc.editor.isPdfEditor()) eoEngine.stopInk();");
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
    case Type:
        script = typeScript();
        break;
    case Key:
        script = QStringLiteral("eoEngine.keyDown(%1, %2, false);").arg(key).arg(QLatin1String(shift ? "true" : "false"));
        break;
    case Undo:
        script = QStringLiteral("eoEngine.finishComposingText(); eoEngine.undo();");
        break;
    case Redo:
        script = QStringLiteral("eoEngine.finishComposingText(); eoEngine.redo();");
        break;
    case Save: // the worker does these
    case Password:
        return QByteArray();
    case Modified:
        script = QStringLiteral("Asc.editor.SetDocumentModified(true);");
        break;
    case Format:
        if (property == MobileView) {
            // Places beside the pages: no place to keep
            const QString keep = to.y() >= 0 && to.y() < pages.size() ? QStringLiteral(", ") + place(to) : QString();
            if (!on)
                script = QStringLiteral("eoEngine.setMobileView(false, 0, 0, 1%1);").arg(keep);
            else if (from.x() >= 20 && from.y() >= 20 && value > 0)
                script = QStringLiteral("eoEngine.setMobileView(true, %1, %2, %3%4);")
                        .arg(number(from.x()), number(from.y()), number(value), keep);
        } else if (property == TextBox) {
            // A PDF's free text annotation, or a presentation's text box
            script = QStringLiteral("if (Asc.editor.isPdfEditor && Asc.editor.isPdfEditor()) eoEngine.addFreeText(%1);"
                                    " else eoEngine.insertTextBox(%1);").arg(place(from));
        } else {
            script = formatScript();
        }
        break;
    case Ink: {
        // As a mouse: pressed, moved, let go. Not more than a finger gives in a long stroke
        if (points.isEmpty())
            break;
        const int count = qMin(points.size(), 2000);
        script = QStringLiteral("eoEngine.mouse(0, %1, 1, false, false);").arg(place(points.first()));
        for (int i = 1; i < count; ++i)
            script += QStringLiteral("eoEngine.mouse(1, %1, 1, false, false);").arg(place(points.at(i)));
        script += QStringLiteral("eoEngine.mouse(2, %1, 1, false, false);").arg(place(points.at(count - 1)));
        break;
    }
    case InsertImage:
        // Without a path: the worker gives the name in the engine's folder
        if (text.isEmpty() || text.contains(QLatin1Char('/')) || !imageSize.isValid()) {
            break;
        } else if (value > 0 && !pages.isEmpty()) {
            // In a PDF: where it was asked for, not larger than the page
            const int page = qBound(0, int(std::floor(from.y())), pages.size() - 1);
            const QSizeF size = pages.at(page);
            double width = qMin(value, size.width());
            double height = width * imageSize.height() / imageSize.width();
            if (height > size.height())
                width *= size.height() / height, height = size.height();
            const double x = qBound(0.0, qBound(0.0, from.x(), 1.0) * size.width() - width / 2, size.width() - width);
            const double y = qBound(0.0, qBound(0.0, from.y() - page, 1.0) * size.height() - height / 2, size.height() - height);
            script = QStringLiteral("eoEngine.placeImage(%1, %2, %3, %4, %5, %6, %7, %8);").arg(quoted(text)).arg(imageSize.width())
                    .arg(imageSize.height()).arg(page).arg(number(x), number(y), number(width), number(height));
        } else {
            script = QStringLiteral("eoEngine.insertImage(%1, %2, %3);").arg(quoted(text)).arg(imageSize.width()).arg(imageSize.height());
        }
        break;
    case DragDrawing:
        // On the picture that is selected: not a new cursor first
        script = QStringLiteral("eoEngine.mouse(0, %1, 1); eoEngine.mouse(1, %2, 1); eoEngine.mouse(2, %2, 1);").arg(place(from), place(to));
        break;
    case SelectCells: // a spreadsheet's: sheetScript()
    case CellText:
    case ClearCells:
        return QByteArray();
    }
    // Without a selection the engine's cursor stays where it was; at the start of the page, if there was none
    return QStringLiteral("(function () { var logic = Asc.editor.WordControl.m_oLogicDocument;"
                          " function clear() { logic.RemoveSelection(); logic.UpdateSelection(); }"
                          " try { %1 } catch (e) { eoEngine.reportError(e); } return \"\"; })()").arg(script).toUtf8();
}

QByteArray TextEdit::sheetScript() const
{
    // Excel's last column and row
    const auto column = [](double x) { return qBound(0, int(x), 16383); };
    const auto row = [](double y) { return qBound(0, int(y), 1048575); };
    QString script;
    switch (action) {
    case SelectCells:
        script = QStringLiteral("eoEngine.selectCells(%1, %2, %3, %4);").arg(column(from.x())).arg(row(from.y()))
                .arg(column(to.x())).arg(row(to.y()));
        break;
    case CellText:
        script = QStringLiteral("eoEngine.setCellText(%1);").arg(quoted(text));
        break;
    case ClearCells:
        script = QStringLiteral("eoEngine.clearCells();");
        break;
    case Copy:
        return "eoEngine.copy()";
    case Cut:
        return "(function () { try { var copied = eoEngine.copy(); eoEngine.cut(); return copied; }"
               " catch (e) { eoEngine.reportError(e); return \"\"; } })()";
    case Paste:
        script = QStringLiteral("eoEngine.paste(%1, %2);").arg(quoted(text), quoted(internal));
        break;
    case Undo:
        script = QStringLiteral("eoEngine.undo();");
        break;
    case Redo:
        script = QStringLiteral("eoEngine.redo();");
        break;
    case Modified:
        // Saved anyway: a spreadsheet counts as changed by its history alone, until it is saved
        script = QStringLiteral("AscCommon.History.ForceSave = true;");
        break;
    default:
        return QByteArray();
    }
    return QStringLiteral("(function () { try { %1 } catch (e) { eoEngine.reportError(e); } return \"\"; })()").arg(script).toUtf8();
}
