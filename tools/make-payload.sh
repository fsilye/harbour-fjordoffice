#!/usr/bin/env bash
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: AGPL-3.0-only
#
# Collects what the app needs beside its own code: lib/, runtime/, samples/, licenses/.
# Usage: tools/make-payload.sh <engine build dir> <core package dir> <sdkjs dir> <target dir>

set -euo pipefail
build=$(realpath "$1") core=$(realpath "$2") sdkjs=$(realpath "$3")
mkdir -p "$4"
out=$(realpath "$4")
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source versions.env

mkdir -p "$out"/{lib,samples,licenses} "$out"/runtime/{bundled-fonts,empty}

# Our two libraries, and every library they load that the system (or Harbour) doesn't give us
cp "$build/libfjordengine.so" "$build/editors-engine/libeoengine.so" "$out/lib/"
LD_LIBRARY_PATH="$core/bin" ldd "$out/lib/libfjordengine.so" "$out/lib/libeoengine.so" |
    awk '$2 == "=>" { print $1, $3 }' | sort -u | while read -r name path; do
        case "$path" in
            "$core"/*) cp -L "$path" "$out/lib/$name" ;;
            *libatomic*) cp -L "$path" "$out/lib/$name" ;;
            not) echo "missing: $name" >&2; exit 1 ;;
        esac
    done
strip --strip-unneeded "$out"/lib/*
# The source archive has the source of the phone's libatomic
found=$(dpkg-query -W -f '${Version}' libatomic1)
[ "$(uname -m)" != aarch64 ] || [ "$found" = "$LIBATOMIC_VERSION" ] || {
    echo "libatomic1 is $found, versions.env has $LIBATOMIC_VERSION: change its LIBATOMIC_ lines" >&2
    exit 1
}
patchelf --set-rpath '$ORIGIN' "$out"/lib/lib{fjordengine,eoengine}.so

# Nothing newer than the phone's libraries (glibc 2.41 and GCC 13 in the 5.1 SDK)
newest() { objdump -T "$out"/lib/* | grep -oE "$1_[0-9.]+" | sort -Vu | tail -1 | cut -d_ -f2; }
for limit in "GLIBC 2.41" "GLIBCXX 3.4.32"; do
    set -- $limit
    version=$(newest "$1")
    echo "newest $1: $version (at most $2)"
    [ "$(printf '%s\n' "$version" "$2" | sort -V | tail -1)" = "$2" ] || exit 1
done

cp -r "$sdkjs" "$out/runtime/sdkjs"
for font in caladea crosextra openoffice opensans ASC.ttf; do
    cp -r "upstream/core-fonts/$font" "$out/runtime/bundled-fonts/"
done
# ASC.ttf came without a licence, but is also in an AGPL source file of sdkjs (NOTICE): the same one?
grep -qF "$(base64 -w0 "$out/runtime/bundled-fonts/ASC.ttf")" "$out/runtime/sdkjs/word/sdk-all.js" ||
    { echo "ASC.ttf isn't the font in sdkjs" >&2; exit 1; }
mkdir "$out/runtime/bundled-fonts/liberation"
cp upstream/liberation-fonts/*/{*.ttf,LICENSE} "$out/runtime/bundled-fonts/liberation/"
# A4, as the phone's users mostly have it (the templates are Letter)
python3 tools/a4-template.py upstream/document-templates/new/en-US/new.docx "$out/runtime/empty/new.docx"
python3 tools/a4-template.py upstream/document-templates/new/en-US/new.xlsx "$out/runtime/empty/new.xlsx"
cp upstream/document-templates/new/default/new.odt "$out/runtime/empty/" # A4 already
cp upstream/document-templates/new/en-US/new.pptx "$out/runtime/empty/" # slides have no paper size
# sdkjs before 10 December 2026 also needs xregexp
{
    echo '<Settings>'
    echo '<file>./sdkjs/common/Native/native.js</file>'
    [ ! -e "$out/runtime/sdkjs/vendor/xregexp-all-min.js" ] || echo '<file>./sdkjs/vendor/xregexp-all-min.js</file>'
    echo '<allfonts>./fonts/AllFonts.js</allfonts>'
    echo '<sdkjs>./sdkjs</sdkjs>'
    echo '</Settings>'
} > "$out/runtime/DoctRenderer.config"

cp upstream/document-templates/sample/sample.{docx,xlsx,pptx,pdf} "$out/samples/"
python3 engine-test/make-long-docx.py "$out/samples/long.docx"
python3 engine-test/make-large-xlsx.py "$out/samples/large.xlsx"
python3 engine-test/make-contents.py upstream/liberation-fonts/*/LiberationSans-Regular.ttf "$out/samples"
python3 engine-test/make-form.py "$out/samples/form.pdf"
cp tests/files/{contents.djvu,semicolon.csv,cyrillic.txt,password.docx,password.pdf,endless.ods,memory.odt} "$out/samples/"
head -c 200000 "$out/samples/sample.docx" > "$out/samples/damaged.docx"

for font in caladea crosextra openoffice opensans; do
    cp "upstream/core-fonts/$font/LICENSE.txt" "$out/licenses/font-$font.txt"
done
cp upstream/liberation-fonts/*/LICENSE "$out/licenses/font-liberation.txt"
cp LICENSE NOTICE versions.env "$out/licenses/"
cp upstream/core/LICENSES/Apache-2.0.txt "$out/licenses/icon.txt" # the app icon's symbol
cp upstream/core/LICENSE "$out/licenses/core.txt"
cp -r upstream/core/LICENSES "$out/licenses/core-third-party"
mv "$out/runtime/sdkjs/LICENSES" "$out/licenses/sdkjs-third-party"
mv "$out/runtime/sdkjs/3DPARTY.md" "$out/licenses/sdkjs-third-party.md"
cp upstream/core/3DPARTY.md "$out/licenses/core-third-party.md"
cp upstream/core/MODIFICATIONS.txt "$out/licenses/core-modifications.txt"
cp upstream/document-templates/LICENSE "$out/licenses/document-templates.txt"
cp tools/licenses/v8-parts.txt "$out/licenses/"
cp tools/licenses/CC-BY-SA-4.0.txt "$out/licenses/ribbon-icons.txt"
cat /usr/share/doc/libatomic1/copyright /usr/share/common-licenses/GPL-3 > "$out/licenses/libatomic.txt"
cp upstream/editors-engine/third_party/hunspell/COPYING.MPL "$out/licenses/hunspell.txt"
chmod -R u=rwX,go=rX "$out"
du -sh "$out"/*
