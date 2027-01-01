#!/bin/sh
# test/fpvos_kestrel_test.c with kestrel-gnd's library built for this computer, by whoever has one (fpvOS's
# scripts/tinkerglass-mod.sh): fpvos_kestrel_test.sh TINKERGLASS LIBRARY ARTWORK. kestrel/goggles.h is there by then.
# SPDX-License-Identifier: AGPL-3.0-or-later
set -e
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/work"
cc -std=c11 -Wall -Wextra -Werror -O2 -D_GNU_SOURCE '-DFPVOS_INPUT_DIR="./"' -Iinclude -Igen -Ikestrel -I"$1/device/sdk" \
  service/fpvos_kestrel.c service/fpvos_companion.c service/fpvos_ui_air.c service/ar8030_osd.c test/fpvos_kestrel_test.c "$2" -lstdc++ -lm -lz -lpthread -Wl,--wrap=kg_goggles_set_air -o "$tmp/test"
"$tmp/test" "$3" "$tmp/work" "$PWD/mod.json" > "$tmp/log" 2>&1 || { tail -30 "$tmp/log"; exit 1; }
echo "ok    fpvos_kestrel_test"
