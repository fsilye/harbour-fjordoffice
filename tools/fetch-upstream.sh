#!/usr/bin/env bash
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Fetches the pinned upstream sources (versions.env) into upstream/ and applies our patches.
# Usage: tools/fetch-upstream.sh sdkjs|engine

set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source versions.env
export GIT_TERMINAL_PROMPT=0

# fetch <repository> <commit> [path ...]: only these paths, if there are any
fetch() {
    local dir="upstream/$1" commit=$2
    shift 2
    [ ! -e "$dir" ] || { echo "$dir exists already" >&2; exit 1; }
    git init -q "$dir"
    git -C "$dir" remote add origin "https://github.com/Euro-Office/$(basename "$dir").git"
    [ $# -eq 0 ] || git -C "$dir" sparse-checkout set --no-cone "$@"
    git -C "$dir" fetch -q --depth 1 --filter=blob:none origin "$commit"
    git -C "$dir" checkout -q "$commit"
    echo "$dir: $commit"
}

mkdir -p upstream
case "${1:-}" in
    sdkjs)
        fetch sdkjs "$SDKJS"
        fetch sdkjs-forms "$SDKJS_FORMS"
        ;;
    engine)
        # core: the headers the engine needs; its libraries come prebuilt (fetch-core.py)
        fetch core "$CORE" /DesktopEditor/ /X2tConverter/ /Common/*.h /Common/*.cpp /Common/3dParty/misc/ \
            /OOXML/ /OfficeUtils/ /UnicodeConverter/ /DocxRenderer/ /PdfFile/ /XpsFile/ /DjVuFile/ /LICENSE /LICENSES/ /3DPARTY.md /MODIFICATIONS.txt
        fetch editors-engine "$EDITORS_ENGINE"
        git -C upstream/editors-engine submodule --quiet update --init --depth 1
        [ "$(git -C upstream/editors-engine/third_party/hunspell rev-parse HEAD)" = "$HUNSPELL" ] ||
            { echo "HUNSPELL in versions.env is not the commit editors-engine uses" >&2; exit 1; }
        git -C upstream/editors-engine apply "$PWD/patches/editors-engine-x2t-in-process.patch"
        fetch core-fonts "$CORE_FONTS" /ASC.ttf /caladea/ /crosextra/ /openoffice/ /opensans/
        # Liberation from its own project: core-fonts has the old GPL version without its licence
        python3 tools/fetch-checked.py "$LIBERATION_URL" "$LIBERATION_SHA256" upstream/liberation-fonts
        fetch document-templates "$DOCUMENT_TEMPLATES" /LICENSE /sample/ /new/en-US/ /new/default/new.odt
        ;;
    *)
        sed -n 's/^# \(Usage.*\)/\1/p' "${BASH_SOURCE[0]}" >&2
        exit 1
        ;;
esac
