#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Downloads core's prebuilt package for the pinned commit and checks it.

Usage: fetch-core.py arm64|amd64 <directory>
"""

import hashlib
import io
import sys
import tarfile
import urllib.request
from pathlib import Path

URL = "https://s3.eu-central-4.ionoscloud.com/eo-build-assets/core/main/linux-{arch}/desktop/{tree}.tar.gz"


def versions():
    rows = (Path(__file__).resolve().parent.parent / "versions.env").read_text().splitlines()
    return dict(row.split("=", 1) for row in rows if "=" in row and not row.startswith("#"))


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("arm64", "amd64"):
        sys.exit(__doc__)
    arch, target = sys.argv[1], Path(sys.argv[2])
    pinned = versions()
    with urllib.request.urlopen(URL.format(arch=arch, tree=pinned["CORE_TREE"]), timeout=120) as reply:
        data = reply.read()
    found = hashlib.sha256(data).hexdigest()
    if found != pinned[f"CORE_SHA256_{arch.upper()}"]:
        sys.exit(f"The core package has the wrong SHA-256: {found}")
    target.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        archive.extractall(target, filter="data")
    print(f"core for {arch}: {len(data) >> 20} MB")


if __name__ == "__main__":
    main()
