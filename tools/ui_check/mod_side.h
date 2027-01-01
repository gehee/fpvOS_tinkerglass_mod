/*
 * mod_side.h - what scenes.cpp (C++, kestrel-gnd's scenes) hands to mod_side.c (C, this mod's HUD and menu).
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later AND GPL-3.0-only
 */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { SIDE_NONE, SIDE_UP, SIDE_LOST }; /* kestrel-gnd sim::Link */
/* the air unit of a scene, which says what modes there are */
enum { SIDE_P1, SIDE_P1_720P100, SIDE_LITE_1080P120, SIDE_LITE_1080P50, SIDE_LITE_4X3, SIDE_GT_PRO };

typedef struct {
    int link, pictures;
    int debug_on; /* the setting; `debug` is the HUD's mark for it */
    int silent;  /* the air unit has not said what it is */
    int no_size; /* no picture's size known yet */
    int mcs, mhz, width_mhz, dist_m, set_mw, video_kbps, link_kbps, latency_ms;
    int arm, timer_s, cell_mv, amps_ca, batt_alert;
    int recording, rec_direct, debug, standby, air_c, camera_off, goggles_c;
    int theme, hud, bf_osd, height, inset;
    int air;
    char figures[160]; /* SYSTEM > Debug's */
} side_scene;

void side_open(const char *assets);
/* nothing open, no text of the flight controller's */
void side_reset(void);
void side_sag(float avg_mv, uint64_t now); /* the SAG's average cell voltage by now */
void side_osd(int row, int col, const char *text);
/* O: OK, B: BACK, l r u d: the arrows */
void side_key(const side_scene *s, char key);
/* the menu opened on kestrel-gnd's tab `tab` (Model::tab_name's numbers), DOWN pressed `downs` times */
int  side_menu(const side_scene *s, int tab, int downs);
/* 1920 x 1080, straight alpha, ARGB; `now_us` only goes forward */
const uint32_t *side_draw(const side_scene *s, uint64_t now_us);

#ifdef __cplusplus
}
#endif
