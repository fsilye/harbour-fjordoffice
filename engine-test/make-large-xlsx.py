#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Makes a large spreadsheet to scroll in: a sheet of sales with frozen headings, a sheet that
sums them up, one with long texts whose rows have no height in the file, a hidden one and an empty one.

Usage: make-large-xlsx.py <file.xlsx> [rows]
"""

import sys
import zipfile
from xml.sax.saxutils import escape

MAIN = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
REL = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PACKAGE = "http://schemas.openxmlformats.org/package/2006"
HEAD = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
PLACES = ["Oslo", "Bergen", "Trondheim", "Tromsø", "Stavanger", "Helsinki", "Tampere"]
GOODS = ["Boat", "Net", "Compass", "Rope", "Anchor", "Lantern"]
# Number, place, goods, 24 months, sum
COLUMNS = 3 + 24 + 1


def column(index):
    name = ""
    index += 1
    while index:
        index, rest = divmod(index - 1, 26)
        name = chr(65 + rest) + name
    return name


def text(col, row, value, style=0):
    return f'<c r="{column(col)}{row}" s="{style}" t="inlineStr"><is><t>{escape(value)}</t></is></c>'


def number(col, row, value, style=0, formula=""):
    formula = f"<f>{formula}</f>" if formula else ""
    return f'<c r="{column(col)}{row}" s="{style}">{formula}<v>{value}</v></c>'


def sheet(rows, before=""):
    return f'{HEAD}<worksheet xmlns="{MAIN}">{before}<sheetData>{"".join(rows)}</sheetData></worksheet>'


def values(i):
    return [(i * 37 + month * 101) % 997 + month / 4 for month in range(24)]


def sales(count):
    titles = ["No.", "Place", "Goods"] + [f"{month} {year}" for year in (2025, 2026) for month in MONTHS] + ["Sum"]
    rows = ['<row r="1" ht="24" customHeight="1">' + "".join(text(c, 1, t, 1) for c, t in enumerate(titles)) + "</row>"]
    for i in range(count):
        row = i + 2
        cells = [number(0, row, i + 1), text(1, row, PLACES[i % len(PLACES)]), text(2, row, GOODS[i % len(GOODS)])]
        cells += [number(3 + month, row, value, 2) for month, value in enumerate(values(i))]
        cells.append(number(COLUMNS - 1, row, sum(values(i)), 3, f"SUM(D{row}:{column(COLUMNS - 2)}{row})"))
        rows.append(f'<row r="{row}">{"".join(cells)}</row>')
    return sheet(rows, '<sheetViews><sheetView workbookViewId="0" tabSelected="1"><pane xSplit="1" ySplit="1" '
                       'topLeftCell="B2" activePane="bottomRight" state="frozen"/></sheetView></sheetViews>'
                       '<cols><col min="1" max="1" width="7" customWidth="1"/><col min="2" max="3" width="12" customWidth="1"/></cols>')


def summary(count):
    rows = ['<row r="1">' + text(0, 1, "Place", 1) + text(1, 1, "Sum", 1) + "</row>"]
    for i, place in enumerate(PLACES):
        formula = f"SUMIF(Sales!B2:B{count + 1},A{i + 2},Sales!{column(COLUMNS - 1)}2:{column(COLUMNS - 1)}{count + 1})"
        total = sum(sum(values(k)) for k in range(i, count, len(PLACES)))
        rows.append(f'<row r="{i + 2}">' + text(0, i + 2, place) + number(1, i + 2, total, 3, formula) + "</row>")
    return sheet(rows, '<cols><col min="1" max="2" width="14" customWidth="1"/></cols>')


def comments(count):
    rows = []
    for i in range(count):
        words = " ".join(GOODS[(i + k) % len(GOODS)].lower() for k in range(5 + i * 7 % 40))
        rows.append(f'<row r="{i + 1}">' + text(0, i + 1, PLACES[i % len(PLACES)]) + text(1, i + 1, words, 4) + "</row>")
    return sheet(rows, '<cols><col min="2" max="2" width="40" customWidth="1"/></cols>')


STYLES = f"""{HEAD}<styleSheet xmlns="{MAIN}">
<fonts count="2"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="11"/><color rgb="FFFFFFFF"/><name val="Calibri"/></font></fonts>
<fills count="4"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill>
<fill><patternFill patternType="solid"><fgColor rgb="FF287CA9"/></patternFill></fill>
<fill><patternFill patternType="solid"><fgColor rgb="FFE8F2F7"/></patternFill></fill></fills>
<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>
<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>
<cellXfs count="5"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
<xf numFmtId="0" fontId="1" fillId="2" borderId="0" xfId="0" applyFont="1" applyFill="1"/>
<xf numFmtId="4" fontId="0" fillId="0" borderId="0" xfId="0" applyNumberFormat="1"/>
<xf numFmtId="4" fontId="0" fillId="3" borderId="0" xfId="0" applyNumberFormat="1" applyFill="1"/>
<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0" applyAlignment="1"><alignment wrapText="1" vertical="top"/></xf></cellXfs>
</styleSheet>"""


def make(path, count):
    sheets = [("Sales", "", sales(count)), ("Summary", "", summary(count)), ("Comments", "", comments(1000)),
              ("Notes", ' state="hidden"', sheet([f'<row r="1">{text(0, 1, "Hidden")}</row>'])), ("Empty", "", sheet([]))]
    kind = "application/vnd.openxmlformats-officedocument.spreadsheetml"
    files = {
        "[Content_Types].xml": f'{HEAD}<Types xmlns="{PACKAGE}/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            f'<Override PartName="/xl/workbook.xml" ContentType="{kind}.sheet.main+xml"/>'
            f'<Override PartName="/xl/styles.xml" ContentType="{kind}.styles+xml"/>'
            + "".join(f'<Override PartName="/xl/worksheets/sheet{i}.xml" ContentType="{kind}.worksheet+xml"/>'
                      for i in range(1, len(sheets) + 1)) + "</Types>",
        "_rels/.rels": f'{HEAD}<Relationships xmlns="{PACKAGE}/relationships">'
            f'<Relationship Id="rId1" Type="{REL}/officeDocument" Target="xl/workbook.xml"/></Relationships>',
        "xl/workbook.xml": f'{HEAD}<workbook xmlns="{MAIN}" xmlns:r="{REL}"><sheets>'
            + "".join(f'<sheet name="{name}" sheetId="{i}"{state} r:id="rId{i}"/>' for i, (name, state, _) in enumerate(sheets, 1))
            + "</sheets></workbook>",
        "xl/_rels/workbook.xml.rels": f'{HEAD}<Relationships xmlns="{PACKAGE}/relationships">'
            + "".join(f'<Relationship Id="rId{i}" Type="{REL}/worksheet" Target="worksheets/sheet{i}.xml"/>' for i in range(1, len(sheets) + 1))
            + f'<Relationship Id="rId{len(sheets) + 1}" Type="{REL}/styles" Target="styles.xml"/></Relationships>',
        "xl/styles.xml": STYLES,
    }
    files.update({f"xl/worksheets/sheet{i}.xml": xml for i, (_, _, xml) in enumerate(sheets, 1)})
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, contents in files.items():
            archive.writestr(zipfile.ZipInfo(name, (2026, 12, 11, 0, 0, 0)), contents, zipfile.ZIP_DEFLATED)


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    make(sys.argv[1], int(sys.argv[2]) if len(sys.argv) == 3 else 5000)
