#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Draws the app icon: Euro-Office's, on a round plate.

Euro-Office's logo is the Material Symbols icon "description" by Google (Apache License 2.0),
white on #0082C9 in its Android app. The proportions are those of that app's round icon.
Only Pillow is needed. Usage: python3 tools/render-icon.py
"""

from pathlib import Path

from PIL import Image, ImageDraw

NAME = "harbour-fjordoffice"
SIZES = (86, 108, 128, 172)
LOGO = 256
CANVAS = 2048
ROOT = Path(__file__).resolve().parent.parent

BLUE = "#0082C9"
WHITE = "#FFFFFF"

# The symbol as Google draws it, on a field of 960 x 960 with y from -960 to 0
SYMBOL = (
    "M320,-240h320v-80H320v80Zm0,-160h320v-80H320v80ZM240,-80q-33,0 -56.5,-23.5T160,-160v-640"
    "q0,-33 23.5,-56.5T240,-880h320l240,240v480q0,33 -23.5,56.5T720,-80H240Zm280,-520v-200H240"
    "v640h480v-440H520Z"
)
FIELD = 960
PLATE = 1200  # the plate's diameter: 108 units of the Android icon show 72, and the symbol takes 57.6

# The same shape for Pillow: the sheet, its inside and the two lines of text
SHEET = (160, -880, 800, -80)
RADIUS = 80
CUT = [(560, -880), (800, -880), (800, -640)]
INSIDE = [(240, -800), (520, -800), (520, -600), (720, -600), (720, -160), (240, -160)]
LINES = [(320, -480, 640, -400), (320, -320, 640, -240)]


def svg():
    margin = (PLATE - FIELD) / 2
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {PLATE} {PLATE}">
<!-- Material Symbols "description" by Google, Apache License 2.0; on a blue plate as Euro-Office has it -->
<circle cx="{PLATE / 2:g}" cy="{PLATE / 2:g}" r="{PLATE / 2:g}" fill="{BLUE}"/>
<path transform="translate({margin:g} {margin + FIELD:g})" fill="{WHITE}" d="{SYMBOL}"/>
</svg>
"""


def raster():
    scale = CANVAS / PLATE
    margin = (PLATE - FIELD) / 2

    def place(points):
        return [((x + margin) * scale, (y + FIELD + margin) * scale) for x, y in points]

    def box(x0, y0, x1, y1):
        (left, top), (right, bottom) = place([(x0, y0), (x1, y1)])
        return left, top, right - 1, bottom - 1

    image = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.ellipse((0, 0, CANVAS - 1, CANVAS - 1), fill=BLUE)
    draw.rounded_rectangle(box(*SHEET), radius=RADIUS * scale, fill=WHITE)
    draw.polygon(place(CUT), fill=BLUE)
    draw.polygon(place(INSIDE), fill=BLUE)
    for line in LINES:
        draw.rectangle(box(*line), fill=WHITE)
    return image


def main():
    (ROOT / "icons" / f"{NAME}.svg").write_text(svg())
    icon = raster()
    icon.resize((LOGO, LOGO), Image.LANCZOS).save(ROOT / "qml" / "images" / "logo.png")
    for size in SIZES:
        target = ROOT / "icons" / f"{size}x{size}" / f"{NAME}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        icon.resize((size, size), Image.LANCZOS).save(target)


if __name__ == "__main__":
    main()
