#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Makes the ribbon's icons, white on nothing (Silica colours them): Euro-Office's Android icons,
drawn from its vector drawables, and a few of our own.

Usage: python3 tools/ribbon-icons.py <editors-android checkout>
Needs PyGObject with Rsvg. The checkout used: Euro-Office/editors-android at 07a7502.
The icons' licences are in NOTICE; Material Design's are by Google (Apache-2.0), the others by
Ascensio System SIA (CC BY-SA 4.0).
"""

import re
import sys
from pathlib import Path

import gi

gi.require_version("Rsvg", "2.0")
from gi.repository import Rsvg  # noqa: E402

SIZE = 128
ICONS = Path(__file__).resolve().parent.parent / "qml/icons"

# Ours: the name there
MATERIAL = {
    "bold": "bold", "italic": "italic", "underline": "underline", "align-left": "align_left",
    "align-center": "align_center", "align-right": "align_right", "ribbon": "format", "undo": "undo",
    "redo": "redo", "back": "back", "shading": "palette", "highlight": "pen", "table": "table",
    "picture": "image", "camera": "camera", "link": "link", "close": "close", "headings": "outline",
    "pen": "pen", "text-box": "text_box",
}
ASCENSIO = {
    "strikeout": "strikeout", "subscript": "subscript", "superscript": "superscript", "clear-format": "clear_format",
    "bullets": "bullets", "numbers": "numbering", "list": "multilevel", "indent-less": "indent_less",
    "indent-more": "indent_more", "line-spacing": "line_spacing", "rtl": "text_rtl",
    "row-above": "table_row_above", "row-below": "table_row_below", "column-left": "table_column_left",
    "column-right": "table_column_right", "delete-row": "table_delete_row", "delete-column": "table_delete_column",
    "merge-cells": "merge_cells", "search": "search", "wrap": "wrap_text",
    "page-break": "page_break", "section-break": "section_break", "portrait": "page_portrait",
    "landscape": "page_landscape", "page-number": "page_number", "mobile-view": "mobile_view",
    "footnote": "footnote", "contents": "table_contents",
}

LETTER = '<text x="{x}" y="{y}" font-family="Liberation Sans" font-size="{size}" text-anchor="middle" fill="white"{more}>{text}</text>'


def own():
    def letters(*parts):
        return "".join(LETTER.format(x=x, y=y, size=size, text=text, more=more) for x, y, size, text, more in parts)

    bold = ' font-weight="bold"'
    return {
        # As the Material Design ones beside it: rows of the same width
        "align-justify": "".join(f'<rect x="3" y="{y}" width="18" height="2" fill="white"/>' for y in (3, 7, 11, 15, 19)),
        # The ribbon paints the colour below the letter
        "text-color": letters((12, 16, 17, "A", bold)),
        "caps": letters((12, 17, 14, "AB", bold)),
        "small-caps": letters((7.5, 17, 14, "A", bold), (16.5, 17, 10.5, "B", bold)),
        "text-case": letters((7.5, 17, 14, "A", ""), (16.5, 17, 14, "a", "")),
        # A roller, and one on a page
        "copy-format": '<path fill="white" d="M4 3h13v2h3v7h-7v2h1v7h-4v-7h1v-4h7V7h-1v1H4z"/>',
        # A table's frame, as Material's table: split in two, deleted, all of it selected
        "split-cell": '<path fill="none" stroke="white" stroke-width="2" d="M3 5h18v14H3z"/>'
                      '<path fill="none" stroke="white" stroke-width="2" stroke-dasharray="2 2" d="M12 5v14"/>'
                      '<path fill="white" d="M5 12l3-3v6zM19 12l-3-3v6z"/>',
        "delete-table": '<path fill="none" stroke="white" stroke-width="2" d="M3 4h14v12H3zM3 10h14M10 4v12"/>'
                        '<path fill="none" stroke="white" stroke-width="2" d="M15 15l6 6M21 15l-6 6"/>',
        "select-table": '<path fill="none" stroke="white" stroke-width="2" d="M5 7h14v10H5zM5 12h14M12 7v10"/>'
                        '<path fill="none" stroke="white" stroke-width="2" d="M2 5V2h3M19 2h3v3M22 19v3h-3M5 22H2v-3"/>',
        "symbol": letters((12, 19, 19, "Ω", "")),
        # A picture's frame: struck out, and back to its own size
        "delete-picture": '<path fill="none" stroke="white" stroke-width="2" d="M3 4h14v12H3z"/>'
                          '<path fill="white" d="M5 14l4-5 3 4 2-2 3 3z"/>'
                          '<path fill="none" stroke="white" stroke-width="2" d="M15 15l6 6M21 15l-6 6"/>',
        "original-size": '<path fill="none" stroke="white" stroke-width="2" d="M6 6h12v12H6z"/>'
                         '<path fill="none" stroke="white" stroke-width="2" d="M2 7V2h5M17 2h5v5M22 17v5h-5M7 22H2v-5"/>',
        # Material's link, struck through
        "link-off": '<path fill="none" stroke="white" stroke-width="2" d="M10 8H7a4 4 0 0 0 0 8h3M14 8h3a4 4 0 0 1 0 8h-3M3 3l18 18"/>',
        # A page, its top or its bottom part marked
        "header": '<path fill="none" stroke="white" stroke-width="2" d="M5 2h14v20H5z"/>'
                  '<path fill="white" d="M7 4h10v4H7z"/><path fill="white" opacity=".5" d="M8 11h8v1.5H8zM8 14h8v1.5H8zM8 17h6v1.5H8z"/>',
        "footer": '<path fill="none" stroke="white" stroke-width="2" d="M5 2h14v20H5z"/>'
                  '<path fill="white" d="M7 16h10v4H7z"/><path fill="white" opacity=".5" d="M8 5h8v1.5H8zM8 8h8v1.5H8zM8 11h6v1.5H8z"/>',
        # As Ascensio's footnote (Ab¹), with the endnotes' usual roman i
        "endnote": letters((9.5, 18, 14, "Ab", ""), (20.5, 11, 10, "i", "")),
        # The contents' lines, and the arrows of updating
        "update-contents": '<path fill="white" d="M3 4h10v2H3zM3 8h10v2H3zM3 12h6v2H3z"/>'
                           '<path fill="none" stroke="white" stroke-width="2" d="M20.5 15.5a4.5 4.5 0 1 1-1.3-3.2"/>'
                           '<path fill="white" d="M21.5 10v4.5H17z"/>',
        # A link, and an arrow out of it
        "open-link": '<path fill="none" stroke="white" stroke-width="2" d="M11 4H5v15h15v-6M14 3h7v7M21 3l-9 9"/>',
        # Words above, and how many
        "word-count": letters((12, 10, 9, "abc", ""), (12, 21, 9.5, "123", bold)),
        "paste-format": '<path fill="white" d="M3 5h12v5H3z"/><path fill="none" stroke="white" stroke-width="2"'
                        ' d="M3 14h9M3 18h7M13 17l3 3 6-7"/>',
        # PDFs: a pen's tip over the colour the ribbon paints below it
        "pen-color": '<path fill="white" d="M14.5 2.5l4 4L9 16H5v-4z"/>',
        # Letters on a highlighted line, as a PDF's highlight (the pen is the pen there)
        "mark-highlight": '<path fill="white" opacity=".45" d="M2 8h20v11H2z"/>' + letters((12, 17, 11, "abc", bold)),
        # Lines from thin to thick
        "pen-width": '<path fill="white" d="M3 4h18v1H3zM3 9h18v2H3zM3 15h18v3H3z"/>',
        # An eraser, tilted, on a line
        "eraser": '<path fill="none" stroke="white" stroke-width="2" d="M8.5 19.5L3.5 14.5 13 5l7 7-7.5 7.5zM3 21h18"/>'
                  '<path fill="white" d="M3.5 14.5L8 10l6.5 6.5-3 3h-3z"/>',
        # A mark on a line of text, struck out
        "delete-annotation": '<path fill="white" opacity=".5" d="M3 6h12v6H3z"/><path fill="white" d="M3 14h9v2H3z"/>'
                             '<path fill="none" stroke="white" stroke-width="2" d="M15 15l6 6M21 15l-6 6"/>',
        # Forms: a signature written on its line
        "signature": '<path fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"'
                     ' d="M3 15c2-6 4-9 5-7s-2 8 0 8 3-6 5-5 1 4 3 4 3-2 5-3"/><path fill="white" d="M3 19h18v1.5H3z"/>',
        # A field, and down to the next one
        "next-field": '<path fill="none" stroke="white" stroke-width="2" d="M3 3h18v7H3zM12 12v8M8 16.5l4 4 4-4"/>',
        # Presentations: a slide, wide, with a plus, a second one behind it, an arrow up or down, struck
        # out (hidden, its frame dashed) or crossed (deleted)
        "slide-add": '<path fill="none" stroke="white" stroke-width="2" d="M2 5h20v13H2z"/><path fill="white" d="M11 8h2v3h3v2h-3v3h-2v-3H8v-2h3z"/>',
        "slide-duplicate": '<path fill="none" stroke="white" stroke-width="2" d="M6 3h16v11M2 7h16v12H2z"/>',
        "slide-earlier": '<path fill="none" stroke="white" stroke-width="2" d="M2 11h20v10H2z"/><path fill="white" d="M12 1l5 5h-4v4h-2V6H7z"/>',
        "slide-later": '<path fill="none" stroke="white" stroke-width="2" d="M2 3h20v10H2z"/><path fill="white" d="M12 23l5-5h-4v-4h-2v4H7z"/>',
        "slide-hide": '<path fill="none" stroke="white" stroke-width="2" stroke-dasharray="3 2" d="M2 5h20v13H2z"/>'
                      '<path fill="none" stroke="white" stroke-width="2" d="M4 21L20 2"/>',
        "slide-delete": '<path fill="none" stroke="white" stroke-width="2" d="M2 3h16v12H2z"/>'
                        '<path fill="none" stroke="white" stroke-width="2" d="M15 15l6 6M21 15l-6 6"/>',
        # The parts of a slide: a title and two boxes
        "slide-layout": '<path fill="none" stroke="white" stroke-width="2" d="M2 4h20v16H2z"/><path fill="white" d="M5 7h14v3H5zM5 12h6v5H5zM13 12h6v5h-6z"/>',
    }


def drawable(path):
    xml = path.read_text()
    width, height = (float(re.search(rf'viewport{side}="([\d.]+)"', xml)[1]) for side in ("Width", "Height"))
    body = ""
    for attributes in re.findall(r"<path(.*?)/>", xml, re.S):
        def value(name):
            found = re.search(rf'android:{name}="([^"]*)"', attributes)
            return found[1] if found else ""

        fill = value("fillColor")
        filled = fill and "transparent" not in fill and not fill.startswith("#00")
        body += f'<path d="{value("pathData")}" fill="{"white" if filled else "none"}"'
        if value("strokeColor"):
            body += f' stroke="white" stroke-width="{value("strokeWidth") or 1}"'
        if value("fillType") == "evenOdd":
            body += ' fill-rule="evenodd"'
        body += "/>"
    return width, height, body


def draw(name, width, height, body):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE}" height="{SIZE}" viewBox="0 0 {width:g} {height:g}">'
           f'{body}</svg>')
    Rsvg.Handle.new_from_data(svg.encode()).get_pixbuf().savev(str(ICONS / f"{name}.png"), "png", [], [])


def main():
    drawables = Path(sys.argv[1]) / "libresources/src/main/res/drawable"
    ICONS.mkdir(parents=True, exist_ok=True)
    for name, theirs in {**MATERIAL, **ASCENSIO}.items():
        path = drawables / f"ic_editor_{theirs}.xml"
        # The licence of each, as the file itself says
        if ("Apache License 2.0" in path.read_text()) != (name in MATERIAL):
            sys.exit(f"{theirs}: another licence than expected")
        draw(name, *drawable(path))
    for name, body in own().items():
        draw(name, 24, 24, body)


if __name__ == "__main__":
    main()
