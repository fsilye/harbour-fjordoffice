#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Render the FjordOffice app icon.

One geometry description produces both the scalable SVG (icons/harbour-fjordoffice.svg,
the drawing to edit from) and the launcher PNGs in every size Sailfish OS needs, plus the
logo in the app. Only Pillow is required, so it runs without Inkscape or librsvg.

Usage: python3 tools/render-icon.py   (run from the repository root)
"""

from pathlib import Path

from PIL import Image, ImageDraw

NAME = "harbour-fjordoffice"
CANVAS = 1024
SIZES = (86, 108, 128, 172)
LOGO = 256
ROOT = Path(__file__).resolve().parent.parent

SKY_TOP = (18, 58, 107)
SKY_BOTTOM = (96, 170, 214)
WATER = (14, 52, 86)
BACK_RIDGE = (45, 104, 140)
FRONT_LEFT = (20, 66, 98)
FRONT_RIGHT = (26, 78, 112)
SHINE = (150, 205, 235)
PAPER = (255, 255, 255)
FOLD = (190, 212, 230)
TEXT = (96, 150, 190)

CENTER = CANVAS / 2
RADIUS = 480
HORIZON = 640

BACK = [(32, 640), (250, 420), (360, 500), (512, 380), (660, 470), (780, 400), (992, 640)]
LEFT = [(32, 640), (32, 470), (180, 330), (330, 520), (430, 640)]
RIGHT = [(594, 640), (720, 500), (860, 300), (992, 470), (992, 640)]
SHINE_LINES = [(380, 700, 644, 700), (430, 760, 594, 760), (470, 820, 554, 820)]
# A sheet of paper with a folded corner, standing in the fjord like a sail
SHEET = [(350, 170), (590, 170), (690, 270), (690, 650), (350, 650)]
CORNER = [(590, 170), (590, 270), (690, 270)]
TEXT_LINES = [(410, 350, 630, 350), (410, 430, 630, 430), (410, 510, 630, 510), (410, 590, 540, 590)]


def hexcol(rgb):
    return "#%02x%02x%02x" % rgb


def points(poly):
    return " ".join("%d,%d" % p for p in poly)


def svg():
    shine = "".join(
        '<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="18" '
        'stroke-linecap="round"/>' % (*line, hexcol(SHINE))
        for line in SHINE_LINES
    )
    text = "".join(
        '<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="26" '
        'stroke-linecap="round"/>' % (*line, hexcol(TEXT))
        for line in TEXT_LINES
    )
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {CANVAS} {CANVAS}">
<!-- FjordOffice app icon. Copyright (c) 2026 Frank Paul Silye. SPDX-License-Identifier: AGPL-3.0-only -->
<defs>
<linearGradient id="sky" x1="0" y1="0" x2="0" y2="1">
<stop offset="0" stop-color="{hexcol(SKY_TOP)}"/><stop offset="0.62" stop-color="{hexcol(SKY_BOTTOM)}"/>
</linearGradient>
<clipPath id="disc"><circle cx="{CENTER:g}" cy="{CENTER:g}" r="{RADIUS}"/></clipPath>
</defs>
<g clip-path="url(#disc)">
<rect width="{CANVAS}" height="{HORIZON}" fill="url(#sky)"/>
<rect y="{HORIZON}" width="{CANVAS}" height="{CANVAS - HORIZON}" fill="{hexcol(WATER)}"/>
<polygon points="{points(BACK)}" fill="{hexcol(BACK_RIDGE)}"/>
<polygon points="{points(LEFT)}" fill="{hexcol(FRONT_LEFT)}"/>
<polygon points="{points(RIGHT)}" fill="{hexcol(FRONT_RIGHT)}"/>
{shine}
</g>
<polygon points="{points(SHEET)}" fill="{hexcol(PAPER)}"/>
<polygon points="{points(CORNER)}" fill="{hexcol(FOLD)}"/>
{text}
</svg>
"""


def gradient():
    img = Image.new("RGB", (CANVAS, CANVAS), WATER)
    draw = ImageDraw.Draw(img)
    for y in range(HORIZON):
        t = y / HORIZON
        draw.line(
            [(0, y), (CANVAS, y)],
            fill=tuple(int(a + (b - a) * t) for a, b in zip(SKY_TOP, SKY_BOTTOM)),
        )
    return img


def scene():
    img = gradient()
    draw = ImageDraw.Draw(img)
    draw.polygon(BACK, fill=BACK_RIDGE)
    draw.polygon(LEFT, fill=FRONT_LEFT)
    draw.polygon(RIGHT, fill=FRONT_RIGHT)
    for x0, y0, x1, y1 in SHINE_LINES:
        draw.line([(x0, y0), (x1, y1)], fill=SHINE, width=18)
    return img


def disc_mask():
    mask = Image.new("L", (CANVAS, CANVAS), 0)
    ImageDraw.Draw(mask).ellipse(
        (CENTER - RADIUS, CENTER - RADIUS, CENTER + RADIUS, CENTER + RADIUS), fill=255
    )
    return mask


def round_line(draw, line, fill, width):
    x0, y0, x1, y1 = line
    draw.line([(x0, y0), (x1, y1)], fill=fill, width=width)
    for x, y in ((x0, y0), (x1, y1)):
        draw.ellipse((x - width / 2, y - width / 2, x + width / 2, y + width / 2), fill=fill)


def sheet(img):
    draw = ImageDraw.Draw(img)
    draw.polygon(SHEET, fill=PAPER + (255,))
    draw.polygon(CORNER, fill=FOLD + (255,))
    for line in TEXT_LINES:
        round_line(draw, line, TEXT + (255,), 26)


def raster():
    out = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    out.paste(scene(), (0, 0), disc_mask())
    sheet(out)
    return out


def main():
    (ROOT / "icons" / f"{NAME}.svg").write_text(svg())
    big = raster()
    big.resize((LOGO, LOGO), Image.LANCZOS).save(ROOT / "qml" / "images" / "logo.png")
    for size in SIZES:
        target = ROOT / "icons" / f"{size}x{size}" / f"{NAME}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        big.resize((size, size), Image.LANCZOS).save(target)
    print("icons written")


if __name__ == "__main__":
    main()
