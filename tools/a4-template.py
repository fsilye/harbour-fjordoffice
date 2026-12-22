#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Makes Euro-Office's new document (en-US, Letter) an A4 page, with its margins as they are.

Usage: python3 tools/a4-template.py <new.docx in> <new.docx out>
Only word/document.xml's page size changes; every other part is copied as it is.
"""

import re
import sys
import zipfile

LETTER = '<w:pgSz w:w="12240" w:h="15840"/>'
A4 = '<w:pgSz w:w="11906" w:h="16838"/>'  # 210 x 297 mm, in twentieths of a point


def main():
    source, target = sys.argv[1:3]
    with zipfile.ZipFile(source) as inside, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for item in inside.infolist():
            data = inside.read(item)
            if item.filename == "word/document.xml":
                text = data.decode("utf-8")
                # One section, one size: anything else is a template this doesn't know
                if text.count(LETTER) != 1 or len(re.findall(r"<w:pgSz\b", text)) != 1:
                    sys.exit("a4-template: the template's page size isn't the Letter one expected")
                data = text.replace(LETTER, A4).encode("utf-8")
            out.writestr(item, data)


if __name__ == "__main__":
    main()
