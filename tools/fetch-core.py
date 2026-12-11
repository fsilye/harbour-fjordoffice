#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Downloads core's prebuilt package for the pinned commit and checks it.

Usage: fetch-core.py arm64|amd64 <directory>
"""

import importlib
import sys
from pathlib import Path

URL = "https://s3.eu-central-4.ionoscloud.com/eo-build-assets/core/main/linux-{arch}/desktop/{tree}.tar.gz"


def versions():
    rows = (Path(__file__).resolve().parent.parent / "versions.env").read_text().splitlines()
    return dict(row.split("=", 1) for row in rows if "=" in row and not row.startswith("#"))


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("arm64", "amd64"):
        sys.exit(__doc__)
    arch, pinned = sys.argv[1], versions()
    importlib.import_module("fetch-checked").fetch(
        URL.format(arch=arch, tree=pinned["CORE_TREE"]), pinned[f"CORE_SHA256_{arch.upper()}"], sys.argv[2])
