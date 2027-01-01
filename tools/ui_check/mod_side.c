/*
 * mod_side.c - one of kestrel-gnd's scenes on this mod's HUD and menu, drawn as service/fpvos_ui.c draws them.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later AND GPL-3.0-only
 */
#include "mod_side.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fpvos_channels.h"
#include "fpvos_ui_hud.h"

static fpvos_ui_hud *g_hud;
static uint32_t *g_px;
static fpvos_ui_menu g_menu;
static fpvos_ui_air g_air;
static ar8030_osd_screen g_osd;
static fpvos_ui_hud_sag g_sag;
static uint8_t g_ch[FPVOS_NCH];
static uint16_t g_mhz[FPVOS_NCH];
static uint64_t g_picture_at, g_shown_at; /* the last picture; since when it has been shown again */
static int g_had_picture;

void side_open(const char *assets) {
    g_hud = fpvos_ui_hud_open(assets);
    g_px = calloc(FPVOS_UI_HUD_W * FPVOS_UI_HUD_H, sizeof *g_px);
    if (!g_hud || !g_px) {
        fprintf(stderr, "no fonts in %s\n", assets);
        exit(2);
    }
    for (int i = 0; i < FPVOS_NCH; i++) g_ch[i] = (uint8_t)FPVOS_CH[i].index, g_mhz[i] = (uint16_t)FPVOS_CH[i].mhz;
    side_reset();
}

void side_reset(void) {
    memset(&g_osd, 0, sizeof g_osd);
    memset(&g_sag, 0, sizeof g_sag);
    fpvos_ui_menu_init(&g_menu);
}

void side_sag(float avg_mv, uint64_t now) { g_sag.avg_mv = avg_mv, g_sag.at_us = avg_mv > 0 ? now : 0; }

void side_osd(int row, int col, const char *text) {
    for (; *text && row < AR8030_OSD_ROWS && col < AR8030_OSD_COLS; text++, col++) g_osd.cell[row][col] = (uint8_t)*text;
}

static uint64_t g_fc_at;
static fpvos_ui_parser g_unused;

static int scene_channel(int mhz) {
    g_mhz[FPVOS_NCH - 1] = (uint16_t)mhz; /* the scenes' 5800 MHz is no channel of the radio's */
    for (int i = 0; i < FPVOS_NCH; i++)
        if (g_mhz[i] == mhz) return g_ch[i];
    return g_ch[0];
}

static fpvos_ui_menu_world world_of(const side_scene *s) {
    static const char lite[] = "1920x1080@60,1920x1080@50,1856x1044@120,1280x720@120,1440x1080@60,1408x1056@120";
    static const char p1[] = "1920x1080@60,1920x1080@50,1280x720@100,1280x720@60";
    static const struct { uint16_t w, h; uint8_t fps; const char *model, *modes; uint16_t board; } unit[] = {
        [SIDE_P1] = { 1920, 1080, 60, "BETAFPV P1 Air", p1, 0 },
        [SIDE_P1_720P100] = { 1280, 720, 100, "BETAFPV P1 Air", p1, 0 },
        [SIDE_LITE_1080P120] = { 1856, 1044, 120, "Ascent Lite+", lite, 472 },
        [SIDE_LITE_1080P50] = { 1920, 1080, 50, "Ascent Lite+", lite, 472 },
        [SIDE_LITE_4X3] = { 1440, 1080, 60, "Ascent Lite+", lite, 472 },
        [SIDE_GT_PRO] = { 1920, 1080, 60, "Ascent GT Pro", "1920x1080@60,1920x1080@50,1280x720@120", 4861 },
    };
    static fpvos_ui_air silent; /* linked, and nothing said of itself */
    fpvos_ui_air_init(&g_unused);
    silent = g_unused.air;
    fpvos_ui_air *a = &g_air;
    memset(a, 0, sizeof *a);
    if (s->link != SIDE_NONE) {
        a->have_info = a->have_settings = a->have_version = 1;
        a->temp_c = s->air_c, a->power = (uint16_t)s->set_mw, a->low_power = (int8_t)s->standby, a->camera_off = (int8_t)s->camera_off;
        a->low_setting = -1;
        a->features = FPVOS_UI_FEAT_PWR_LEVELS;
        a->width = unit[s->air].w, a->height = unit[s->air].h, a->fps = unit[s->air].fps, a->board = unit[s->air].board;
        snprintf(a->os, sizeof a->os, "fpvOS");
        snprintf(a->version, sizeof a->version, "2026.12");
        snprintf(a->model, sizeof a->model, "%s", unit[s->air].model);
        snprintf(a->modes, sizeof a->modes, "%s", unit[s->air].modes);
    }
    return (fpvos_ui_menu_world){
        .linked = s->link == SIDE_UP, .can_send = 1, .armed = s->arm == 1, .channel = scene_channel(s->mhz), .channel_mode = FPVOS_UI_CH_FIXED,
        .width_mhz = s->width_mhz, .recording = s->recording, .folder = "/media/dvr", .free_mb = -1,
        .channels = g_ch, .mhz = g_mhz, .channel_count = FPVOS_NCH, .air = s->silent && s->link != SIDE_NONE ? &silent : a,
    };
}

void side_key(const side_scene *s, char key) {
    const fpvos_ui_menu_world w = world_of(s);
    fpvos_ui_menu_key(&g_menu, &w, key == 'O' ? FPVOS_KEY_OK : key == 'B' ? FPVOS_KEY_BACK : key == 'l' ? FPVOS_KEY_LEFT
                                   : key == 'r' ? FPVOS_KEY_RIGHT : key == 'u' ? FPVOS_KEY_UP : FPVOS_KEY_DOWN);
}

int side_menu(const side_scene *s, int tab, int downs) {
    static const int tabs[] = { FPVOS_TAB_VIDEO, FPVOS_TAB_RADIO, FPVOS_TAB_HUD, FPVOS_TAB_DISPLAY, FPVOS_TAB_DVR,
                                FPVOS_TAB_SYSTEM, FPVOS_TAB_INFO, FPVOS_TAB_SERIAL, FPVOS_TAB_ALERTS };
    if (tab < 0 || tab >= (int)(sizeof tabs / sizeof tabs[0])) return -1;
    const int side = !((tab >= 2 && tab <= 5) || tab == 8);
    side_key(s, 'O'), side_key(s, side ? 'r' : 'l'), side_key(s, 'O');
    for (int i = 0; i < FPVOS_UI_MENU_SIDE_TABS; i++) side_key(s, 'l');
    for (int i = 0; i < FPVOS_UI_MENU_SIDE_TABS && g_menu.tab[side] != tabs[tab]; i++) side_key(s, 'r');
    while (downs-- > 0) side_key(s, 'd');
    return g_menu.tab[side] == tabs[tab] ? 0 : -1;
}

const uint32_t *side_draw(const side_scene *s, uint64_t now) {
    const fpvos_ui_menu_world w = world_of(s);
    const fpvos_ui_air *a = &g_air;
    fpvos_ui_hud_data d = fpvos_ui_hud_none();
    d.channel = w.channel, d.mhz = s->mhz, d.width_mhz = s->width_mhz;
    d.goggles_temp_c = s->goggles_c, d.goggles_pct = 85;
    /* what service/fpvos_ui.c ui_values() makes of a link */
    if (w.linked) {
        if (s->cell_mv > 0) {
            d.cells = 4, d.pack_mv = s->cell_mv * 4, d.amps_ca = s->amps_ca;
            d.sag_mv = fpvos_ui_hud_sag_mv(&g_sag, (float)s->cell_mv, now);
        }
        d.batt_alert = s->batt_alert, d.armed = s->arm, d.flight_s = s->timer_s, d.dist_m = s->dist_m;
        d.link_pct = 90, d.mcs = s->mcs, d.latency_ms = s->latency_ms, d.fps = a->fps;
        d.kbps = s->pictures ? s->video_kbps : 0, d.link_kbps = s->link_kbps;
        if (!s->no_size) d.pic_w = a->width, d.pic_h = a->height == 1044 ? 1080 : a->height;
        d.air_temp_c = a->temp_c, d.low_power = a->low_power == 1, d.air_fpvos = a->have_info, d.camera_off = s->camera_off;
        d.air_auto = s->set_mw % 5 == 1;
        d.air_mw = fpvos_ui_hud_air_mw(s->set_mw - d.air_auto, 0, d.low_power);
        d.range_blocks = fpvos_ui_hud_range(s->mcs, s->width_mhz, s->set_mw, 0);
        g_fc_at = now;
    } else g_sag.at_us = 0;
    /* and its drawing thread of the pictures: the idle screen 1.5 s after the last, gone 0.45 s after they are back */
    if (s->pictures) {
        if (!g_had_picture || now - g_picture_at >= 1500000u) g_shown_at = now;
        g_picture_at = now, g_had_picture = 1;
    }
    const int picture = g_had_picture && now - g_picture_at < 1500000u;
    const uint64_t shown = picture ? now - g_shown_at : 0;
    const unsigned veil = !picture ? 255u : shown < 450000u ? (unsigned)(255u - 255u * shown / 450000u) : 0u;
    d.fc_stale = g_fc_at && now - g_fc_at >= 2000000u;
    d.pictures = g_had_picture, d.frozen = g_had_picture && now - g_picture_at > 400000u;

    d.rec_s = s->recording ? 3 : -1, d.rec_stream = s->rec_direct, d.debug = s->debug;
    d.menu_awake = g_menu.stage != FPVOS_UI_MENU_CLOSED, d.menu_side = (uint8_t)g_menu.side;
    d.menu = g_menu.stage == FPVOS_UI_MENU_CLOSED ? FPVOS_UI_HUD_MENU_SHUT
             : g_menu.stage == FPVOS_UI_MENU_PICK ? FPVOS_UI_HUD_MENU_PICKING : FPVOS_UI_HUD_MENU_UNFOLDED;
    d.menu_only = s->hud == 0, d.style = (uint8_t)(s->hud >= 2 ? s->hud - 1 : 0);
    g_menu.want[FPVOS_ROW_HUD] = s->hud, g_menu.want[FPVOS_ROW_THEME] = s->theme;
    g_menu.want[FPVOS_ROW_HUD_UP] = s->height, g_menu.want[FPVOS_ROW_HUD_INSET] = s->inset;
    g_menu.want[FPVOS_ROW_DEBUG] = s->debug_on;
    g_menu.want[FPVOS_ROW_OSD] = s->bf_osd ? FPVOS_OSD_FPVOS : FPVOS_OSD_OFF;
    fpvos_ui_hud_place(g_hud, s->height, s->inset, 10);
    fpvos_ui_hud_draw(g_hud, g_px, &d, s->theme, now);
    if (s->bf_osd && w.linked) fpvos_ui_hud_osd(g_hud, FPVOS_OSD_FPVOS, g_px, &g_osd);
    if (veil) {
        const int side = g_menu.stage == FPVOS_UI_MENU_BROWSE || g_menu.stage == FPVOS_UI_MENU_EDIT ? g_menu.side : -1;
        fpvos_ui_hud_backdrop(g_hud, g_px, s->theme, veil, side, w.linked ? "" : "HD ", w.linked ? "" : "Ready");
    }
    fpvos_ui_hud_corner(g_hud, g_px, s->theme, "", s->figures[0] ? s->figures : "");
    fpvos_ui_hud_menu(g_hud, g_px, &g_menu, &w, s->theme);
    return g_px;
}
