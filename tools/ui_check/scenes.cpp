// kestrel-gnd's scenes (ui/sim_scenes.hpp) on this mod's HUD and menu, a picture each, as its ui_sim_sheet reads them.
//
//   scenes ASSETS OUTDIR PART PARTS   writes OUTDIR/sim_<picture>.pam, premultiplied, of every PARTS-th scene from PART
//   (UI_SIM_ONLY=link_: only the scenes whose names start so, as kestrel-gnd's own)
//
// SPDX-License-Identifier: AGPL-3.0-or-later AND GPL-3.0-only
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "fpvos_ui_figures.h"
#include "mod_side.h"
#include "ui/sim_scenes.hpp"

using namespace kestrel_ui;
using namespace kestrel_ui::sim;

static side_scene side_of(const Scene& s) {
    side_scene t{};
    t.link = s.link == Link::Up ? SIDE_UP : s.link == Link::Lost ? SIDE_LOST : SIDE_NONE;
    t.pictures = s.link == Link::Up && !s.camera_hot;
    t.mcs = s.mcs, t.mhz = s.freq_mhz, t.width_mhz = s.bw_mhz, t.dist_m = s.dist_m;
    t.set_mw = s.gt_pro_mw ? s.gt_pro_mw : s.air_mw;
    t.video_kbps = int(s.video_mbps * 1000), t.link_kbps = int(s.link_mbps * 1000), t.latency_ms = int(std::lround(s.latency_ms));
    t.arm = s.arm, t.timer_s = s.timer_s, t.cell_mv = int(std::lround(s.cell_v * 1000)), t.amps_ca = int(std::lround(s.amps * 100));
    t.batt_alert = s.batt_alert, t.recording = s.recording, t.rec_direct = s.rec_direct, t.debug = s.debug, t.debug_on = s.debug || s.resources;
    t.standby = s.standby, t.air_c = int(s.vtx_c), t.camera_off = s.camera_hot, t.goggles_c = int(s.vrx_temp_c);
    t.theme = s.theme, t.hud = s.hud, t.bf_osd = s.bf_osd, t.height = s.hud_height, t.inset = s.hud_inset;
    t.air = s.gt_pro_mw ? SIDE_GT_PRO : s.p1_fov ? SIDE_P1_720P100 : s.aspect_4x3 ? SIDE_LITE_4X3 :
            s.lite_1080p120 ? SIDE_LITE_1080P120 : s.lite_1080p50 ? SIDE_LITE_1080P50 : SIDE_P1;
    // Our simulator's air unit reports nothing, but for the scenes that are of one.
    t.silent = s.menu_tab >= 0 && t.air == SIDE_P1;
    if (s.resources) {
        fpvos_figures f{};
        double ms = 0;
        std::sscanf(s.ui_rate, "%d FPS  MAX %lf MS", &f.fps, &ms);
        f.max_us = int(std::lround(ms * 1000));
        for (int pct : s.res.core_pct) f.core_pct[f.cores++] = pct;
        f.mem_used_mb = s.res.mem_used_mb, f.mem_total_mb = s.res.mem_total_mb, f.decoded = int(s.res.decoded_ps);
        fpvos_figures_text(&f, t.figures);
    }
    return t;
}

// The screens this mod has not (README.md): left out, not compared.
static bool no_screen(const Scene& s) {
#ifdef KESTREL_AR
    if (s.launcher) return true;
#endif
    return s.best || s.calibrate || s.usb_storage || !s.keys.empty();
}

static void write(const std::string& path, const uint32_t* px) {
    std::vector<uint8_t> b(1920 * 1080 * 4);
    for (size_t i = 0; i < 1920u * 1080u; i++) {
        const unsigned a = px[i] >> 24;
        for (int k = 0; k < 3; k++) b[i * 4 + k] = uint8_t(((px[i] >> (16 - 8 * k) & 255u) * a + 127) / 255);
        b[i * 4 + 3] = uint8_t(a);
    }
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::perror(path.c_str()); std::exit(2); }
    std::fprintf(f, "P7\nWIDTH 1920\nHEIGHT 1080\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n");
    std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}

// The 10 s average of the cell voltage that SAG is read against, through the scenes in their order: our simulator is one
// receiver flown through all of them, this one starts each afresh.
struct Pack {
    float mv = 0;
    void fly(const Scene& sc) {
        for (int ms = 0; ms <= sc.shot_times().back(); ms += 40) {
            const Scene s = sc.at(ms);
            if (s.link != Link::Up) mv = 0;
            else if (s.cell_v > 0) mv = mv > 0 ? mv + 0.004f / 1.004f * (s.cell_v * 1000 - mv) : s.cell_v * 1000;
        }
    }
};

int main(int argc, char** argv) {
    if (argc != 5) { std::fprintf(stderr, "scenes ASSETS OUTDIR PART PARTS\n"); return 2; }
    const int part = std::atoi(argv[3]), parts = std::atoi(argv[4]);
    const char* only = std::getenv("UI_SIM_ONLY");
    if (!only) only = "";
    int at = 0;
    Pack pack;
    bool linked = false;
    side_open(argv[1]);
    uint64_t now = 100000000;
    int written = 0, left_out = 0;
    for (const auto& sc : scenes()) {
        const float average = pack.mv;
        pack.fly(sc);
        const bool flown = linked;
        linked |= sc.at(0).link != Link::None;
        if (at++ % parts != part || std::strncmp(sc.name, only, std::strlen(only))) continue;
        if (no_screen(sc)) { left_out++; continue; }
        side_reset();
        const Scene first = sc.at(0);
        // Linked for long enough that the panels, the warnings and the SAG's average have settled, on the flight before
        // this one: its figures are the last scene's that had any, as in kestrel-gnd's own run. The state word and REC
        // let go, so that a scene that starts armed or recording shows it begin (ui/sim_scenes.hpp).
        if (first.link == Link::None && !flown) { // as it was switched on
        } else if (first.link == Link::None) { // the air unit of the scene before was switched off, long since
            Scene before = first;
            before.link = Link::Up, before.timer_s = before.arm = -1, before.cell_v = before.amps = 0, before.dist_m = -1;
            side_scene b = side_of(before);
            const side_scene gone = side_of(first);
            b.no_size = true;
            for (int i = 0; i < 10; i++) side_draw(&b, now += 500000);
            for (int i = 0; i < 20; i++) side_draw(&gone, now += 500000);
        } else {
            Scene before = first;
            before.link = Link::Up, before.camera_hot = false, before.recording = false, before.timer_s = -1, before.arm = -1;
            if (first.link == Link::Lost) before.cell_v = 0;
            side_scene b = side_of(before);
            b.no_size = first.link == Link::Lost || first.camera_hot;
            for (int i = 0; i < 40; i++) side_draw(&b, now += 500000);
        }
        side_sag(average, now);
        for (const auto& l : sc.bf_text) side_osd(l.first.first, l.first.second, l.second);
        now = (now / kPhaseUs + 1) * kPhaseUs;
        const uint64_t t0 = now;
        const bool no_size = first.link == Link::Lost || first.camera_hot;
        side_scene st = side_of(first);
        bool picking = false;
        if (sc.menu_tab >= 0) {
            if (side_menu(&st, sc.menu_tab, sc.menu_row)) { std::printf("%s: no tab %d\n", sc.name, sc.menu_tab); return 2; }
        } else if (sc.menu_pick >= 0) side_key(&st, 'O'), side_key(&st, sc.menu_pick == 0 ? 'l' : 'r'), picking = true;
        // 40 ms frames, a step's change on the frame after it (kestrel-gnd tools/test/ui_sim_lvgl.cpp)
        const auto shots = sc.shot_times();
        size_t k = 0;
        for (int ms = 40; k < shots.size(); ms += 40) {
            const Scene c = sc.at(ms - 40);
            st = side_of(c);
            st.no_size = no_size;
            if (picking && c.menu_pick < 0) side_key(&st, 'B'), picking = false;
            const uint32_t* px = side_draw(&st, now = t0 + uint64_t(ms) * 1000);
            while (k < shots.size() && ms >= shots[k] - 20) write(std::string(argv[2]) + "/sim_" + sc.shot_name(k++) + ".pam", px), written++;
        }
    }
    std::printf("%d pictures; %d scenes this mod has no screen for\n", written, left_out);
}
