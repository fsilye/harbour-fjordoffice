#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Writes a small book with a contents list and links, the same one as a PDF and as an XPS file.

Usage: make-contents.py <font.ttf> <directory>      contents.pdf and contents.xps
       make-contents.py --djvu <font.ttf> <file>    contents.djvu, with DjVuLibre's cjb2, djvm and
                                                    djvused in $PATH, and Pillow. Needed once: the
                                                    result is tests/files/contents.djvu
"""

import random
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.sax.saxutils import quoteattr

WIDTH, HEIGHT = 595, 842  # A4, in points
MARGIN = 72
WEBSITE = "https://example.com/fjord?a=1&b=2"
WORDS = ("fjord mountain harbour water light stone morning river forest winter summer road "
         "house window letter paper language people market bridge island weather story").split()

# Title, level, page (from 0) and how far down it is, in points
CHAPTERS = [
    ("Chapter 1: The harbour", 1, 1, 72),
    ("1.1 Boats", 2, 2, 72),
    ("1.2 Blåbær og øyer", 2, 2, 450),
    ("Chapter 2: The mountain", 1, 4, 72),
    ("2.1 Paths", 2, 4, 500),
    ("2.1.1 Steep ones", 3, 5, 72),
    ("Chapter 3: The way home", 1, 7, 300),
]
PAGES = 8


def lines():
    """For each page: (x, baseline from the top, size, text, link). A link is a place in CHAPTERS,
    an address or None"""
    rng = random.Random(1)
    pages = [[] for _ in range(PAGES)]
    pages[0].append((MARGIN, 110, 28, "A book with contents", None))
    for i, (title, level, _, _) in enumerate(CHAPTERS):
        pages[0].append((MARGIN + 20 * (level - 1), 170 + 34 * i, 14, title, i))
    pages[0].append((MARGIN, 450, 14, "A page on the web", WEBSITE))
    taken = [set() for _ in range(PAGES)]
    for title, level, page, top in CHAPTERS:
        size = {1: 22, 2: 17, 3: 14}[level]
        pages[page].append((MARGIN, top + size, size, title, None))
        taken[page].add(top)
    for page in range(1, PAGES):
        for y in range(72, HEIGHT - MARGIN, 18):
            if not any(top - 24 < y < top + 48 for top in taken[page]):
                pages[page].append((MARGIN, y, 11, " ".join(rng.choices(WORDS, k=11)), None))
        pages[page].append((WIDTH / 2, HEIGHT - 36, 11, str(page + 1), None))
    return pages


def link_area(line):
    x, y, size, text, _ = line
    return x, y - size, x + len(text) * size * 0.5, y + size * 0.3  # left, top, right, bottom


def make_pdf(path):
    objects = {}
    count = len(CHAPTERS)
    first_page, first_outline = 10, 100

    def destination(i):
        _, _, page, top = CHAPTERS[i]
        return f"[{first_page + 2 * page} 0 R /XYZ 0 {HEIGHT - top} null]"

    objects[1] = ("<< /Type /Catalog /Pages 2 0 R /Outlines 3 0 R "
                  # One of the links goes by a name
                  f"/Names << /Dests << /Names [(last) {destination(count - 1)}] >> >> >>")
    kids = " ".join(f"{first_page + 2 * page} 0 R" for page in range(PAGES))
    objects[2] = f"<< /Type /Pages /Count {PAGES} /Kids [{kids}] >>"
    objects[4] = "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>"
    for page, content in enumerate(lines()):
        stream, annotations = [], []
        for line in content:
            x, y, size, text, link = line
            text = text.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
            color = "0 0 0.8 rg" if link is not None else "0 g"
            stream.append(f"BT {color} /F1 {size} Tf {x} {HEIGHT - y} Td ({text}) Tj ET")
            if link is None:
                continue
            left, top, right, bottom = link_area(line)
            if link == WEBSITE:
                action = f"/A << /S /URI /URI ({link}) >>"
            elif link == count - 1:
                action = "/Dest (last)"
            else:
                action = f"/A << /S /GoTo /D {destination(link)} >>"
            annotations.append(f"<< /Type /Annot /Subtype /Link /Border [0 0 0] "
                               f"/Rect [{left} {HEIGHT - bottom} {right} {HEIGHT - top}] {action} >>")
        stream = "\n".join(stream)
        objects[first_page + 2 * page] = (
            f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 {WIDTH} {HEIGHT}] "
            f"/Resources << /Font << /F1 4 0 R >> >> /Contents {first_page + 2 * page + 1} 0 R "
            f"/Annots [{' '.join(annotations)}] >>")
        objects[first_page + 2 * page + 1] = f"<< /Length {len(stream.encode('cp1252'))} >>\nstream\n{stream}\nendstream"

    def children(parent, level):
        """The entries of that level after the parent, until one of a higher level"""
        for i in range(parent + 1, count):
            if CHAPTERS[i][1] < level:
                return
            if CHAPTERS[i][1] == level:
                yield i

    def ends(numbers):
        return f"/First {first_outline + numbers[0]} 0 R /Last {first_outline + numbers[-1]} 0 R" if numbers else ""

    def add_outlines(parent, parent_object, level):
        numbers = list(children(parent, level))
        for place, i in enumerate(numbers):
            title = ("﻿" + CHAPTERS[i][0]).encode("utf-16-be").hex()
            entry = f"/Title <{title}> /Parent {parent_object} 0 R /Dest {destination(i)}"
            if place > 0:
                entry += f" /Prev {first_outline + numbers[place - 1]} 0 R"
            if place + 1 < len(numbers):
                entry += f" /Next {first_outline + numbers[place + 1]} 0 R"
            below = add_outlines(i, first_outline + i, level + 1)
            objects[first_outline + i] = f"<< {entry} {ends(below)} >>"
        return numbers

    objects[3] = f"<< /Type /Outlines {ends(add_outlines(-1, 3, 1))} >>"

    out, places = bytearray(b"%PDF-1.5\n%\xe2\xe3\xcf\xd3\n"), {}
    for number in sorted(objects):
        places[number] = len(out)
        out += f"{number} 0 obj\n{objects[number]}\nendobj\n".encode("cp1252")
    xref, size = len(out), max(objects) + 1
    out += f"xref\n0 {size}\n0000000000 65535 f \n".encode()
    for number in range(1, size):
        out += (f"{places[number]:010} 00000 n \n" if number in places else "0000000000 00000 f \n").encode()
    out += f"trailer\n<< /Size {size} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n".encode()
    Path(path).write_bytes(out)


def make_xps(path, font):
    k = 96 / 72  # XPS counts in 96ths of an inch
    xps = "http://schemas.microsoft.com/xps/2005/06"
    relations = "http://schemas.openxmlformats.org/package/2006/relationships"

    def relationships(*entries):
        return f'<Relationships xmlns="{relations}">' + "".join(
            f'<Relationship Id="R{i}" Type="{kind}" Target="{target}"/>'
            for i, (kind, target) in enumerate(entries)) + "</Relationships>"

    parts = {
        "[Content_Types].xml":
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="ttf" ContentType="application/vnd.ms-opentype"/>'
            '<Default Extension="fdseq" ContentType="application/vnd.ms-package.xps-fixeddocumentsequence+xml"/>'
            '<Default Extension="fdoc" ContentType="application/vnd.ms-package.xps-fixeddocument+xml"/>'
            '<Default Extension="fpage" ContentType="application/vnd.ms-package.xps-fixedpage+xml"/>'
            '<Default Extension="struct" ContentType="application/vnd.ms-package.xps-documentstructure+xml"/>'
            '</Types>',
        "_rels/.rels": relationships((xps + "/fixedrepresentation", "/Book.fdseq")),
        "Book.fdseq": f'<FixedDocumentSequence xmlns="{xps}"><DocumentReference Source="/Documents/1/Book.fdoc"/></FixedDocumentSequence>',
        "Documents/1/_rels/Book.fdoc.rels": relationships((xps + "/documentstructure", "/Documents/1/Book.struct")),
        "Resources/font.ttf": Path(font).read_bytes(),
    }
    entries = "".join(
        f'<OutlineEntry OutlineLevel="{level}" Description={quoteattr(title)} OutlineTarget="/Documents/1/Book.fdoc#outline{i}"/>'
        for i, (title, level, _, _) in enumerate(CHAPTERS))
    parts["Documents/1/Book.struct"] = (
        '<DocumentStructure xmlns="http://schemas.microsoft.com/xps/2005/06/documentstructure">'
        f'<DocumentStructure.Outline><DocumentOutline xml:lang="en-US">{entries}</DocumentOutline></DocumentStructure.Outline></DocumentStructure>')
    contents = ""
    for page, content in enumerate(lines()):
        targets = "".join(f'<LinkTarget Name="outline{i}"/><LinkTarget Name="link{i}"/>'
                          for i, chapter in enumerate(CHAPTERS) if chapter[2] == page)
        contents += (f'<PageContent Source="/Documents/1/Pages/{page + 1}.fpage"><PageContent.LinkTargets>{targets}'
                     '</PageContent.LinkTargets></PageContent>' if targets else
                     f'<PageContent Source="/Documents/1/Pages/{page + 1}.fpage"/>')
        drawn = ""
        for line in content:
            x, y, size, text, link = line
            color = "#FF0000CC" if link is not None else "#FF000000"
            drawn += (f'<Glyphs FontUri="/Resources/font.ttf" FontRenderingEmSize="{size * k:.2f}" Fill="{color}" '
                      f'OriginX="{x * k:.2f}" OriginY="{y * k:.2f}" UnicodeString={quoteattr(text)}/>')
            if link is None:
                continue
            left, top, right, bottom = (value * k for value in link_area(line))
            target = link if link == WEBSITE else f"/Documents/1/Book.fdoc#link{link}"
            # The engine needs the area before the address
            drawn += (f'<Path Data="M {left:.2f},{top:.2f} L {right:.2f},{top:.2f} L {right:.2f},{bottom:.2f} '
                      f'L {left:.2f},{bottom:.2f} Z" Fill="#00FFFFFF" FixedPage.NavigateUri={quoteattr(target)}/>')
        parts[f"Documents/1/Pages/{page + 1}.fpage"] = (
            f'<FixedPage xmlns="{xps}" Width="{WIDTH * k:.2f}" Height="{HEIGHT * k:.2f}" xml:lang="en-US">{drawn}</FixedPage>')
        parts[f"Documents/1/Pages/_rels/{page + 1}.fpage.rels"] = relationships((xps + "/required-resource", "/Resources/font.ttf"))
    parts["Documents/1/Book.fdoc"] = f'<FixedDocument xmlns="{xps}">{contents}</FixedDocument>'
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, part in parts.items():
            archive.writestr(zipfile.ZipInfo(name), part, zipfile.ZIP_DEFLATED)


def make_djvu(path, font):
    from PIL import Image, ImageDraw, ImageFont

    dpi = 150
    k = dpi / 72
    height = round(HEIGHT * k)
    with tempfile.TemporaryDirectory() as directory:
        directory = Path(directory)
        pages, commands = [], []
        for page, content in enumerate(lines()):
            image = Image.new("1", (round(WIDTH * k), height), 1)
            draw = ImageDraw.Draw(image)
            areas = []
            for line in content:
                x, y, size, text, link = line
                draw.text((x * k, y * k), text, 0, ImageFont.truetype(font, round(size * k)), anchor="ls")
                if link is not None:
                    left, top, right, bottom = (round(value * k) for value in link_area(line))
                    target = link if link == WEBSITE else f"#{CHAPTERS[link][2] + 1}"
                    areas.append(f'(maparea "{target}" "" (rect {left} {height - bottom} {right - left} {bottom - top}) (none))')
            bitmap = directory / f"{page}.pbm"
            image.save(bitmap)
            pages.append(directory / f"{page}.djvu")
            subprocess.run(["cjb2", "-dpi", str(dpi), bitmap, pages[-1]], check=True)
            if areas:
                commands += [f"select {page + 1}", "set-ant", *areas, "."]

        def bookmarks(parent, level):
            result = ""
            for i in range(parent + 1, len(CHAPTERS)):
                title, own, page, _ = CHAPTERS[i]
                if own < level:
                    break
                if own == level:
                    result += f'("{title}" "#{page + 1}" {bookmarks(i, level + 1)})'
            return result

        commands += ["select", "set-outline", f"(bookmarks {bookmarks(-1, 1)})", ".", "save"]
        subprocess.run(["djvm", "-c", path, *pages], check=True)
        (directory / "commands").write_text("\n".join(commands) + "\n", encoding="utf-8")
        subprocess.run(["djvused", "-f", directory / "commands", path], check=True)


if __name__ == "__main__":
    if sys.argv[1] == "--djvu":
        make_djvu(sys.argv[3], sys.argv[2])
    else:
        make_pdf(Path(sys.argv[2]) / "contents.pdf")
        make_xps(Path(sys.argv[2]) / "contents.xps", sys.argv[1])
