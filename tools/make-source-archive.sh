#!/usr/bin/env bash
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Collects the source code the AGPL asks for beside the app: this repository at the current
# commit and the upstream sources at the commits in versions.env.
# Usage: tools/make-source-archive.sh <file.tar>

set -euo pipefail
out=$(realpath -m "$1")
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source versions.env
version=$(sed -n 's/^Version: *//p' rpm/harbour-fjordoffice.spec)
name=harbour-fjordoffice-$version-source
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/$name"

git archive --format=tar.gz --prefix="harbour-fjordoffice-$version/" -o "$work/$name/harbour-fjordoffice-$version.tar.gz" HEAD
fetch() {
    curl -fsSL --retry 3 -o "$work/$name/$(basename "$1")-${2::10}.tar.gz" "https://codeload.github.com/$1/tar.gz/$2"
}
fetch Euro-Office/core "$CORE"
fetch Euro-Office/sdkjs "$SDKJS"
fetch Euro-Office/sdkjs-forms "$SDKJS_FORMS"
fetch Euro-Office/editors-engine "$EDITORS_ENGINE"
fetch hunspell/hunspell "$HUNSPELL" # third_party/hunspell in editors-engine
fetch Euro-Office/document-templates "$DOCUMENT_TEMPLATES"

for file in "$work/$name"/*.tar.gz; do
    gzip -t "$file"
done
cp NOTICE LICENSE "$work/$name/"
tar -C "$work" -cf "$out" "$name"
ls -l "$work/$name"
