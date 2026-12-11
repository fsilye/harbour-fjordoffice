#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Makes damaged and odd files from good ones, always the same for the same seed.

Usage: make-bad-files.py <directory with good files> <new directory> [variants per kind of damage] [seed]
"""

import random
import re
import sys
import zipfile
from pathlib import Path

ALREADY_BAD = {"cut", "damaged", "endless", "memory", "password"}  # copied as they are
ZIPPED = {".docx", ".xlsx", ".pptx", ".odt", ".ods", ".odp", ".xps"}


def cut(data, part):
    return data[: int(len(data) * part)]


def flip(data, rng, count):
    out = bytearray(data)
    for _ in range(count):
        out[rng.randrange(len(out))] = rng.randrange(256)
    return bytes(out)


def rezip(source, target, change):
    """A valid zip again, with change(name, data) applied to its parts; None drops a part"""
    with zipfile.ZipFile(source) as old, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as new:
        for name in old.namelist():
            data = change(name, old.read(name))
            if data is not None:
                new.writestr(name, data)


def damage_xml(data, rng):
    """XML that is still well-formed more often than not, but says strange things"""
    text = data.decode("utf-8", "replace")
    kind = rng.randrange(5)
    if kind == 0:  # numbers out of range
        numbers = list(re.finditer(r'="(-?\d+)"', text))
        for match in sorted(rng.sample(numbers, min(8, len(numbers))), key=lambda m: -m.start()):
            value = rng.choice(["-1", "0", "2147483647", "-2147483648", "99999999999999999999", "65536", "x"])
            text = text[: match.start(1)] + value + text[match.end(1):]
    elif kind == 1:  # elements missing
        empty = list(re.finditer(r"<[\w:]+(?: [^<>]*)?/>", text))
        for match in sorted(rng.sample(empty, min(10, len(empty))), key=lambda m: -m.start()):
            text = text[: match.start()] + text[match.end():]
    elif kind == 2:  # elements twice
        empty = list(re.finditer(r"<[\w:]+(?: [^<>]*)?/>", text))
        for match in sorted(rng.sample(empty, min(5, len(empty))), key=lambda m: -m.start()):
            text = text[: match.end()] + match.group() * 50 + text[match.end():]
    elif kind == 3:  # references to nothing, or to something else
        text = re.sub(r'((?:r:id|r:embed|r:link|w:val|Id|s|idx)=")([^"]*)(")',
                      lambda m: m.group(1) + rng.choice(["rId999", "", m.group(2)]) + m.group(3)
                      if rng.random() < 0.1 else m.group(0), text)
    else:  # broken off
        text = text[: rng.randrange(len(text) + 1)]
    return text.encode("utf-8")


def make(source, target, variants, seed):
    target.mkdir(parents=True, exist_ok=True)
    every = sorted(path for path in source.iterdir() if path.is_file())
    for path in every:
        if path.stem in ALREADY_BAD:
            (target / path.name).write_bytes(path.read_bytes())
    good = [path for path in every if path.stem not in ALREADY_BAD]
    for path in good:
        data, stem, suffix = path.read_bytes(), path.stem, path.suffix
        rng = random.Random(f"{seed} {path.name}")

        def write(label, content):
            (target / f"{stem}{suffix[1:]}-{label}{suffix}").write_bytes(content)

        for part in (0.02, 0.5, 0.98):
            write(f"cut{int(part * 100)}", cut(data, part))
        for i in range(variants):
            write(f"flip{i}", flip(data, rng, rng.choice([1, 20, 400])))
        if suffix not in ZIPPED or not zipfile.is_zipfile(path):
            continue
        with zipfile.ZipFile(path) as archive:
            names = [name for name in archive.namelist() if name.endswith((".xml", ".rels", ".fdseq", ".fdoc", ".fpage", ".struct"))]
            parts = archive.namelist()
        for i in range(variants):
            chosen = set(rng.sample(names, min(rng.choice([1, 3, 10]), len(names))))
            # The main part every second time
            main = [n for n in names if re.search(r"((word/document|workbook|sheet1|slide1|content)\.xml|Book\.\w+|/1\.fpage)$", n)]
            if i % 2 and main:
                chosen.add(rng.choice(main))
            rezip(path, target / f"{stem}{suffix[1:]}-xml{i}{suffix}",
                  lambda name, part: damage_xml(part, rng) if name in chosen else part)
            gone = set(rng.sample(parts, min(rng.choice([1, 3]), len(parts))))
            rezip(path, target / f"{stem}{suffix[1:]}-gone{i}{suffix}",
                  lambda name, part: None if name in gone else part)

    # Files that aren't what their names say, and empty ones
    kinds = sorted({path.suffix for path in good})
    png = b"\x89PNG\r\n\x1a\n" + bytes(range(256)) * 8
    for suffix in kinds:
        (target / f"empty{suffix}").write_bytes(b"")
        (target / f"words{suffix}").write_bytes(b"This is not a document.\n")
        (target / f"zeros{suffix}").write_bytes(bytes(100_000))
        (target / f"picture{suffix}").write_bytes(png)
        other = next(path for path in good if path.suffix != suffix and path.suffix in (".docx", ".xlsx"))
        (target / f"really{other.suffix[1:]}{suffix}").write_bytes(other.read_bytes())

    # Small files that unpack to a lot of text, or nest very deeply
    docx = next((path for path in good if path.name == "sample.docx"), None)
    if docx:
        def body(content):
            return lambda name, part: re.sub(rb"(<w:body>).*(</w:body>)", lambda m: m.group(1) + content + m.group(2),
                                             part, flags=re.S) if name == "word/document.xml" else part
        rezip(docx, target / "nested.docx", body(b"<w:tbl><w:tr><w:tc>" * 3000 + b"<w:p/>" + b"</w:tc></w:tr></w:tbl>" * 3000))
        rezip(docx, target / "unpacks-to-200mb.docx", body(b"<w:p><w:r><w:t>" + b"a " * 100_000_000 + b"</w:t></w:r></w:p>"))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    make(Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 2,
         sys.argv[4] if len(sys.argv) > 4 else "1")
