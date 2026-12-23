#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Makes Euro-Office's new document or spreadsheet (en-US, Letter) A4, with its margins as they are.

Usage: python3 tools/a4-template.py <new.docx or new.xlsx in> <the same out>
Only the page size changes (word/document.xml, xl/worksheets/sheet1.xml); every other part is
copied as it is.
"""

import re
import sys
import zipfile

# part: (Letter, A4, what finds every page size in it)
SIZES = {
    "word/document.xml": ('<w:pgSz w:w="12240" w:h="15840"/>',
                          '<w:pgSz w:w="11906" w:h="16838"/>',  # 210 x 297 mm, in twentieths of a point
                          r"<w:pgSz\b"),
    "xl/worksheets/sheet1.xml": ('<pageSetup paperSize="1" ',
                                 '<pageSetup paperSize="9" ',  # Excel's numbers: 1 Letter, 9 A4
                                 r"<pageSetup\b"),
}


def main():
    source, target = sys.argv[1:3]
    changed = 0
    with zipfile.ZipFile(source) as inside, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for item in inside.infolist():
            data = inside.read(item)
            if item.filename in SIZES:
                letter, a4, any_size = SIZES[item.filename]
                text = data.decode("utf-8")
                # One section, one size: anything else is a template this doesn't know
                if text.count(letter) != 1 or len(re.findall(any_size, text)) != 1:
                    sys.exit("a4-template: the template's page size isn't the Letter one expected")
                data = text.replace(letter, a4).encode("utf-8")
                changed += 1
            out.writestr(item, data)
    if changed != 1:
        sys.exit("a4-template: no page size found to change")


if __name__ == "__main__":
    main()
