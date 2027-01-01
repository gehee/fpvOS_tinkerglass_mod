#!/bin/sh
# The HUD and the menu against fpvOS's own: kestrel-gnd's scenes drawn by this mod and by kestrel-gnd's AR9311 HUD, each
# pair compared by kestrel-gnd's ui_sim_sheet. README.md says how to read it and when to run it.
#
#   tools/ui_check/run.sh KESTREL_GND            exit 1 on a difference exceptions.txt does not give a reason for
#   UI_CHECK_ONLY=link_ tools/ui_check/run.sh... only the scenes whose names start so
#   UI_CHECK_NEW=1                               another kestrel-gnd commit than the one in the file KESTREL
#
# Writes .local/ui-check/index.html. Needs Docker with kestrel-gnd's tools/ui_sim.sh image and inputs (UI_SIM_IMAGE,
# UI_SIM_LVGL, UI_SIM_UI_SRC: see there).
set -e
if [ "$1" = "--in-container" ]; then
    REF=$2 OUT=/mod/.local/ui-check B=/mod/.local/ui-check/build L=/k/.local/ui-sim/b-lv
    mkdir -p $B $OUT/vrxpro/1080 $OUT/png
    if [ ! -f "$REF/done" ]; then
        echo "== kestrel-gnd's HUD: its scenes (once for each commit)"
        mkdir -p $L "$REF/1080"
        cmake -S /k -B $L -G Ninja -DKESTREL_LVGL_TOOLS_ONLY=ON -DKESTREL_LVGL_SOURCE_DIR=/lvgl \
            -DKESTREL_UI_FONT=/ui-src/ChakraPetch-SemiBold.ttf -DKESTREL_UI_BACKGROUND=/ui-src/background.png >$B/cmake.log 2>&1 || { tail -30 $B/cmake.log; exit 2; }
        ninja -C $L kestrel-ui-sim kestrel-ui-profiles kg_ui >$B/ninja.log 2>&1 || { grep -E "error|FAILED" -A3 $B/ninja.log | head -40; exit 2; }
        $L/ui_lvgl/kestrel-ui-sim $L/ui-assets/1920x1080 "$REF/1080" 1080 10 >$B/reference.log 2>&1 || { tail $B/reference.log; exit 2; }
        c++ -std=c++17 -O2 -I/k /k/tools/ui_sim_sheet.cpp $L/libkg_ui.a $(pkg-config --cflags --libs cairo) -lpthread -o "$REF/sheet"
        touch "$REF/done"
    fi
    echo "== the mod's"
    PIDS=
    for f in fpvos_ui_hud fpvos_ui_menu fpvos_ui_air ar8030_osd fpvos_ui_region fpvos_ui_region_data fpvos_ui_stats fpvos_ui_stats_page; do
        cc -std=c11 -O2 -D_GNU_SOURCE -I/mod/include -I/mod/gen -I/mod/service -c /mod/service/$f.c -o $B/$f.o & PIDS="$PIDS $!"
    done
    cc -std=c11 -O2 -Wall -Wextra -D_GNU_SOURCE -I/mod/include -I/mod/gen -c /mod/tools/ui_check/mod_side.c -o $B/mod_side.o & PIDS="$PIDS $!"
    for p in $PIDS; do wait $p; done
    AR=$(grep -q KESTREL_AR $L/build.ninja && echo -DKESTREL_AR=1 || true)
    c++ -std=c++17 -O2 $AR -I/k -I/mod/include /mod/tools/ui_check/scenes.cpp $B/*.o $L/libkg_ui.a -lm -lz -lpthread -o $B/scenes
    rm -f $OUT/vrxpro/1080/*.pam $OUT/png/*.png
    export UI_SIM_ONLY="$UI_CHECK_ONLY"
    PIDS=
    for i in 0 1 2 3; do $B/scenes /mod/assets $OUT/vrxpro/1080 $i 4 & PIDS="$PIDS $!"; done
    for p in $PIDS; do wait $p; done
    rm -rf $OUT/ar9311; mkdir -p $OUT/ar9311
    ln -s "$REF/1080" $OUT/ar9311/1080
    RC=0; "$REF/sheet" $OUT /mod/tools/ui_check/exceptions.txt --check >$OUT/result.txt || RC=$?
    rm -rf $OUT/vrxpro $OUT/ar9311
    # the sheet's own names for its two sides
    sed -i 's/VRX Pro/the mod/g; s/AR9311/fpvOS/g' $OUT/result.txt $OUT/index.html
    exit $RC
fi

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
[ -n "$1" ] || { sed -n '2,12p' "$0"; exit 2; }
K=$(cd "$1" && pwd)
AT=$(git -C "$K" rev-parse HEAD) WANT=$(cat "$ROOT/tools/ui_check/KESTREL")
if [ "$AT" != "$WANT" ] && [ -z "$UI_CHECK_NEW" ]; then
    echo "$K is at $AT, the check is written for $WANT (UI_CHECK_NEW=1: compare anyway)" >&2
    exit 2
fi
: "${DOCKER_CONFIG:=$HOME/Sandbox/fpvos-docker/.docker}"
[ -z "$DOCKER_HOST" ] && [ -S "$HOME/.colima/default/docker.sock" ] && DOCKER_HOST=unix://$HOME/.colima/default/docker.sock
export DOCKER_CONFIG DOCKER_HOST
LVGL=${UI_SIM_LVGL:-$HOME/Sandbox/kestrel-gnd-parity/.local/b-ascent/_deps/lvgl-src}
UISRC=${UI_SIM_UI_SRC:-$HOME/Sandbox/fpvOS/output/kestrel-runtime/work-ascent}
mkdir -p "$ROOT/.local/ui-check" "$K/.local/ui-check/$AT"
RC=0
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e "UI_CHECK_ONLY=$UI_CHECK_ONLY" -v "$ROOT:/mod" -v "$K:/k" -v "$LVGL:/lvgl:ro" \
    -v "$UISRC:/ui-src:ro" "${UI_SIM_IMAGE:-kg-lead-pc:latest}" sh /mod/tools/ui_check/run.sh --in-container "/k/.local/ui-check/$AT" || RC=$?
tail -3 "$ROOT/.local/ui-check/result.txt"
echo "pictures: $ROOT/.local/ui-check/index.html"
exit $RC
