#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Writes a PDF form to fill in: text fields (one of them required), a check box, radio buttons, a
combo box, a list box, and a place for a signature. Written by hand, with the standard font
Helvetica, so it needs nothing else.

Usage: make-form.py <file>      form.pdf
"""

import sys

WIDTH, HEIGHT = 595, 842  # A4, in points

# Labels on the page: x, y (from the bottom), text
LABELS = [
    (72, 760, 18, "Membership form"),
    (72, 707, 12, "Name"),
    (72, 657, 12, "Email (required)"),
    (180, 604, 12, "I agree to the rules"),
    (72, 554, 12, "Size"),
    (180, 554, 12, "Small"),
    (290, 554, 12, "Large"),
    (72, 504, 12, "Colour"),
    (72, 444, 12, "Fruit"),
    (72, 300, 12, "Signature"),
]


def stream(content, extra=""):
    data = content.encode("latin-1")
    return f"<< /Length {len(data)}{extra} >>\nstream\n".encode() + data + b"\nendstream"


def build():
    objects = {}  # number: bytes

    def add(number, body):
        objects[number] = body if isinstance(body, bytes) else body.encode("latin-1")

    # 1 catalog, 2 pages, 3 page, 4 contents, 5 font, 6 AcroForm
    add(1, "<< /Type /Catalog /Pages 2 0 R /AcroForm 6 0 R >>")
    add(2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>")
    text = "".join(f"BT /F1 {size} Tf {x} {y} Td ({label}) Tj ET\n" for x, y, size, label in LABELS)
    text += "0.6 G 160 260 m 450 260 l S\n"  # the line to sign on
    add(4, stream(text))
    add(5, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>")

    # Appearances: a check mark, a dot, nothing
    add(20, stream("0 g 3 9 m 7 4 l 15 15 l 13 16 l 7 7 l 5 10 l f", " /Type /XObject /Subtype /Form /BBox [0 0 18 18]"))
    add(21, stream("", " /Type /XObject /Subtype /Form /BBox [0 0 18 18]"))
    add(22, stream("0 g 9 9 m 13 9 l 13 13 l 9 13 l f 0 G 1 1 16 16 re S", " /Type /XObject /Subtype /Form /BBox [0 0 18 18]"))
    add(23, stream("0 G 1 1 16 16 re S", " /Type /XObject /Subtype /Form /BBox [0 0 18 18]"))

    da = "/DA (/Helv 12 Tf 0 g)"
    border = "/MK << /BC [0.5 0.5 0.5] /BG [1 1 1] >> /F 4"
    fields = {
        10: f"<< /FT /Tx /T (name) /Rect [180 700 460 724] {da} {border} /Type /Annot /Subtype /Widget /P 3 0 R >>",
        # Required: bit 2
        11: f"<< /FT /Tx /T (email) /Ff 2 /Rect [180 650 460 674] {da} {border} /Type /Annot /Subtype /Widget /P 3 0 R >>",
        12: f"<< /FT /Btn /T (agree) /V /Off /AS /Off /Rect [150 600 168 618] {border}"
            " /AP << /N << /Yes 20 0 R /Off 21 0 R >> >> /Type /Annot /Subtype /Widget /P 3 0 R >>",
        # Radio buttons (bit 16) that can't all be off (bit 15): a parent with a widget for each
        13: "<< /FT /Btn /T (size) /Ff 49152 /V /Off /Kids [14 0 R 15 0 R] >>",
        14: f"<< /Parent 13 0 R /AS /Off /Rect [150 550 168 568] {border}"
            " /AP << /N << /Small 22 0 R /Off 23 0 R >> >> /Type /Annot /Subtype /Widget /P 3 0 R >>",
        15: f"<< /Parent 13 0 R /AS /Off /Rect [260 550 278 568] {border}"
            " /AP << /N << /Large 22 0 R /Off 23 0 R >> >> /Type /Annot /Subtype /Widget /P 3 0 R >>",
        # A combo box: bit 18
        16: f"<< /FT /Ch /T (colour) /Ff 131072 /Opt [(Red) (Green) (Blue)] /Rect [180 498 330 522] {da} {border}"
            " /Type /Annot /Subtype /Widget /P 3 0 R >>",
        17: f"<< /FT /Ch /T (fruit) /Opt [(Apple) (Pear) (Plum)] /Rect [180 400 330 460] {da} {border}"
            " /Type /Annot /Subtype /Widget /P 3 0 R >>",
    }
    for number, body in fields.items():
        add(number, body)
    widgets = "10 0 R 11 0 R 12 0 R 14 0 R 15 0 R 16 0 R 17 0 R"
    add(3, f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 {WIDTH} {HEIGHT}] /Contents 4 0 R"
           f" /Resources << /Font << /F1 5 0 R >> >> /Annots [{widgets}] >>")
    add(6, "<< /Fields [10 0 R 11 0 R 12 0 R 13 0 R 16 0 R 17 0 R] /NeedAppearances true"
           " /DA (/Helv 12 Tf 0 g) /DR << /Font << /Helv 5 0 R >> >> >>")

    out = bytearray(b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n")
    offsets = {}
    for number in sorted(objects):
        offsets[number] = len(out)
        out += f"{number} 0 obj\n".encode() + objects[number] + b"\nendobj\n"
    size = max(objects) + 1
    xref = len(out)
    out += f"xref\n0 {size}\n0000000000 65535 f \n".encode()
    for number in range(1, size):
        out += (f"{offsets[number]:010d} 00000 n \n" if number in offsets else "0000000000 65535 f \n").encode()
    out += f"trailer\n<< /Size {size} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n".encode()
    return bytes(out)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as file:
        file.write(build())
