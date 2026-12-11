#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
"""Downloads a tar file, checks its SHA-256 and unpacks it into a new directory.

Usage: fetch-checked.py <url> <sha256> <directory>
"""

import hashlib
import io
import sys
import tarfile
import urllib.request
from pathlib import Path


def fetch(url, sha256, directory):
    with urllib.request.urlopen(url, timeout=120) as reply:
        data = reply.read()
    found = hashlib.sha256(data).hexdigest()
    if found != sha256:
        sys.exit(f"{url} has the wrong SHA-256: {found}")
    target = Path(directory)
    target.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        archive.extractall(target, filter="data")
    print(f"{directory}: {len(data) / (1 << 20):.1f} MB")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    fetch(*sys.argv[1:])
