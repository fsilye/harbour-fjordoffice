#!/usr/bin/env bash
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Collects the source code the AGPL asks for beside the app: this repository at the current
# commit, the upstream sources at the commits in versions.env, the libraries inside core's
# prebuilt package (third-party-sources.txt), libatomic's and the fonts.
# Usage: tools/make-source-archive.sh <file.tar>

set -euo pipefail
out=$(realpath -m "$1")
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source versions.env
export GIT_TERMINAL_PROMPT=0
version=$(sed -n 's/^Version: *//p' rpm/harbour-fjordoffice.spec)
name=harbour-fjordoffice-$version-source
mkdir -p "$(dirname "$out")"
# Beside the result: too much for a /tmp in memory
work=$(mktemp -d "$(dirname "$out")/source-XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/$name"/{upstream,third-party}

# pack <directory> <file without .tar.xz>: all of it, also what .gitattributes keeps out of archives
pack() {
    tar -C "$(dirname "$1")" --exclude=.git -c "$(basename "$1")" | xz -T0 > "$2.tar.xz"
}
# fetch <repository> <tag or commit> <kind> <name> [path ...]: packs it as <kind>/<name>-<ref>,
# and leaves it in $work/src/<name>
fetch() {
    local url=$1 ref=$2 target="$work/$name/$3/$4-${2:0:40}" dir="$work/src/$4"
    shift 4
    [[ $ref =~ ^[0-9a-f]{40}$ ]] || ref=refs/tags/$ref
    git init -q "$dir"
    git -C "$dir" remote add origin "$url"
    [ $# -eq 0 ] || git -C "$dir" sparse-checkout set --no-cone "$@"
    for try in 1 2 3 failed; do
        [ $try != failed ] || { echo "can't fetch $url $ref" >&2; return 1; }
        git -C "$dir" fetch -q --depth 1 ${1:+--filter=blob:none} origin "$ref" && break
        sleep $((try * 10))
    done
    git -C "$dir" -c advice.detachedHead=false checkout -q FETCH_HEAD
    printf '%s\t%s\t%s\n' "$(basename "$target").tar.xz" "$url" "$(git -C "$dir" rev-parse HEAD)" >> "$work/list"
    pack "$dir" "$target"
}
# download <url> <sha256> <directory>: as it is
download() {
    local file
    file="$3/$(basename "$1")"
    python3 -c 'import sys, urllib.request; urllib.request.urlretrieve(*sys.argv[1:])' "$1" "$file"
    echo "$2  $file" | sha256sum --check --quiet
    printf '%s\t%s\tSHA-256 %s\n' "$(basename "$file")" "$1" "$2" >> "$work/list"
}

git archive --format=tar.gz --prefix="harbour-fjordoffice-$version/" -o "$work/$name/harbour-fjordoffice-$version.tar.gz" HEAD
github=https://github.com
fetch $github/Euro-Office/core "$CORE" upstream core
fetch $github/Euro-Office/sdkjs "$SDKJS" upstream sdkjs
fetch $github/Euro-Office/sdkjs-forms "$SDKJS_FORMS" upstream sdkjs-forms
fetch $github/Euro-Office/editors-engine "$EDITORS_ENGINE" upstream editors-engine
fetch $github/hunspell/hunspell "$HUNSPELL" upstream editors-engine-hunspell # its third_party/hunspell
fetch $github/Euro-Office/document-templates "$DOCUMENT_TEMPLATES" upstream document-templates
fetch $github/Euro-Office/core-fonts "$CORE_FONTS" upstream core-fonts /ASC.ttf /caladea/ /crosextra/ /openoffice/ /opensans/
download "$LIBERATION_URL" "$LIBERATION_SHA256" "$work/$name/upstream"

# The list against core's own scripts: the same libraries, at the same places and versions
scripts="$work/src/core/Common/3dParty"
wrong=0
while read -r script library url ref; do
    case "$script" in
        ''|\#*|V8) continue ;;
        icu) ref='"74"' ;; # put together there
    esac
    for text in "$url" "$ref"; do
        grep -qF -- "$text" "$scripts/$script/nc-build.py" ||
            { echo "$library: $script/nc-build.py doesn't have $text" >&2; wrong=1; }
    done
done < tools/third-party-sources.txt
# Not in the package we use: tests, the desktop app, and builds for browsers
for script in "$scripts"/*/nc-build.py; do
    script=$(basename "$(dirname "$script")")
    case "$script" in
        googletest|cef|qt|sparkle|winsparkle|openssl-hash|*-wasm|boost) continue ;;
    esac
    grep -q "^$script " tools/third-party-sources.txt ||
        { echo "$script is missing in third-party-sources.txt" >&2; wrong=1; }
done
grep -qF '"boost-1.83.0"' "$scripts/boost/nc-build.py" || { echo "BOOST_URL isn't core's version" >&2; wrong=1; }
[ $wrong = 0 ]

while read -r script library url ref; do
    case "$script" in ''|\#*) continue ;; esac
    if [ "$script" = V8 ] && ! grep -qF -- "$ref" "$work/src/v8/DEPS"; then
        echo "$library: V8's DEPS doesn't have $ref" >&2
        exit 1
    fi
    fetch "$url" "$ref" third-party "$library"
    [ "$library" = v8 ] || rm -rf "$work/src/$library"
done < tools/third-party-sources.txt
download "$BOOST_URL" "$BOOST_SHA256" "$work/$name/third-party"
for file in $LIBATOMIC_FILES; do
    download "$LIBATOMIC_URL/${file%:*}" "${file#*:}" "$work/$name/third-party"
done

{
    echo "The source code of FjordOffice $version, as this archive has it:"
    echo "file, where it is from, and the commit or checksum."
    echo
    cat "$work/list"
} > "$work/$name/SOURCES.txt"
cp NOTICE LICENSE "$work/$name/"
find "$work/$name" -name '*.xz' -exec xz -t {} +
find "$work/$name" -name '*.gz' -exec gzip -t {} +
tar -C "$work" -cf "$out" "$name"
du -h "$work/$name"/*/* | sort -h | tail -12
ls -l "$out"
