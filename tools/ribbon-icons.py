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
    "redo": "redo", "back": "back", "shading": "palette", "highlight": "pen",
}
ASCENSIO = {
    "strikeout": "strikeout", "subscript": "subscript", "superscript": "superscript", "clear-format": "clear_format",
    "bullets": "bullets", "numbers": "numbering", "list": "multilevel", "indent-less": "indent_less",
    "indent-more": "indent_more", "line-spacing": "line_spacing", "rtl": "text_rtl",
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
        "paste-format": '<path fill="white" d="M3 5h12v5H3z"/><path fill="none" stroke="white" stroke-width="2"'
                        ' d="M3 14h9M3 18h7M13 17l3 3 6-7"/>',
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
