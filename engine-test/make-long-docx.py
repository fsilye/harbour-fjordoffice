#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Writes a text document of about 95 pages, for measuring the engine.

Usage: make-long-docx.py <file.docx>
"""

import random
import sys
import zipfile

WORDS = ("fjord mountain harbour water light stone morning river forest winter summer road "
         "house window letter paper language people market bridge island weather story small "
         "long early quiet open strong northern under over between through before after and "
         "the with from into blåbær ærlig øy år").split()
CHAPTERS = 31
PARAGRAPHS = 16

TYPES = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>"""
RELS = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>"""


def run(text, bold=False, size=24):
    weight = "<w:b/>" if bold else ""
    return (f'<w:r><w:rPr>{weight}<w:sz w:val="{size}"/></w:rPr>'
            f'<w:t xml:space="preserve">{text}</w:t></w:r>')


def paragraph(*runs):
    return f'<w:p><w:pPr><w:spacing w:after="160" w:line="300" w:lineRule="auto"/></w:pPr>{"".join(runs)}</w:p>'


def sentence(rng):
    return " ".join(rng.choices(WORDS, k=rng.randint(8, 18))).capitalize() + ". "


def main():
    rng = random.Random(1)  # the same document every time
    body = []
    for chapter in range(1, CHAPTERS + 1):
        body.append(paragraph(run(f"Chapter {chapter}", bold=True, size=36)))
        for _ in range(PARAGRAPHS):
            text = [sentence(rng) for _ in range(rng.randint(5, 9))]
            body.append(paragraph(run(text[0], bold=rng.random() < 0.2), run("".join(text[1:]))))
    document = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>'
                + "".join(body) +
                '<w:sectPr><w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1440" w:right="1440" '
                'w:bottom="1440" w:left="1440"/></w:sectPr></w:body></w:document>')
    with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("[Content_Types].xml", TYPES)
        archive.writestr("_rels/.rels", RELS)
        archive.writestr("word/document.xml", document)


if __name__ == "__main__":
    main()
