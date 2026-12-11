#!/usr/bin/env bash
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Runs editors-engine's own regression tests on the engine as we build and pack it. As upstream
# does, with the bundled fonts only: the computer's own fonts would change some results.
# Usage: tools/run-upstream-tests.sh <engine build dir> <core package dir> <payload dir> <results dir>

set -euo pipefail
render=$(realpath "$1/editors-engine/eo-render") core=$(realpath "$2") payload=$(realpath "$3")
mkdir -p "$4"
results=$(realpath "$4")
runtime=$results/runtime
rm -rf "$runtime"
cp -r "$payload/runtime" "$runtime"
mkdir "$runtime/fonts"
LD_LIBRARY_PATH="$core/bin" "$core/tools/allfontsgen" --input="$runtime/bundled-fonts" \
    --allfonts="$runtime/fonts/AllFonts.js" --selection="$runtime/fonts/font_selection.bin"

cd "$(dirname "${BASH_SOURCE[0]}")/../upstream" # the tests name their documents from here
OUT_DIR="$results/files" editors-engine/tests/run.sh "$render" "$runtime" | tee "$results/upstream-tests.log"
