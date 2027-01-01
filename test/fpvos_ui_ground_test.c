/*
 * The idle screen two ways: drawn whole each time (fpvos_ui_hud_backdrop) and with only what changed done again over
 * a kept ground (fpvos_compose_ground). The same drawings must give the same picture, and what is sent must be all
 * that changed.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "fpvos_layers.h"
#include "fpvos_ui_hud.h"
#include "fpvos_ui_menu.h"

#define N ((size_t)FPVOS_UI_HUD_W * FPVOS_UI_HUD_H)

static double ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}

/* the largest difference of any colour */
static int apart(const uint32_t *a, const uint32_t *b) {
    int most = 0;
    for (size_t i = 0; i < N; i++) {
        if (a[i] == b[i]) continue;
        for (int c = 0; c < 32; c += 8) {
            const int d = abs((int)(a[i] >> c & 255u) - (int)(b[i] >> c & 255u));
            if (d > most) most = d;
        }
    }
    return most;
}

int main(int argc, char **argv) {
    assert(argc > 1);
    /* the blend itself: x / 255 rounded down, or to the nearest */
    for (uint32_t a = 0; a < 256u; a++)
        for (uint32_t f = 0; f < 256u; f += 5)
            for (uint32_t g = 0; g < 256u; g += 3)
                for (uint32_t half = 0; half < 128u; half += 127u) {
                    uint32_t out = 0xff000000u | g * 0x10101u;
                    const uint32_t in = a << 24 | f * 0x10101u;
                    fpvos_over_solid(&out, &in, 1, half);
                    assert(out == (0xff000000u | (f * a + g * (255u - a) + half) / 255u * 0x10101u));
                }

    fpvos_ui_hud *whole = fpvos_ui_hud_open(argv[1]), *part = fpvos_ui_hud_open(argv[1]);
    assert(whole && part);
    uint32_t *a = calloc(N, 4), *fixed[2] = { calloc(N, 4), calloc(N, 4) }, *b = calloc(N, 4), *sent = calloc(N, 4), *apart_px = calloc(N, 4);
    static fpvos_ink all_ink, all_dirty;
    static fpvos_composed all_c;
    static fpvos_panels all;
    static fpvos_ink ink[2];
    static fpvos_composed c;
    static fpvos_panels panels;
    static fpvos_ui_air air;
    static const uint8_t ch[] = { 23, 15 };
    static const uint16_t mhz[] = { 5740, 5839 };
    fpvos_ui_menu m;
    fpvos_ui_menu_init(&m);
    const fpvos_ui_menu_world w = { .channel = 15, .channels = ch, .mhz = mhz, .channel_count = 2, .air = &air };
    fpvos_ui_hud_data d = fpvos_ui_hud_none();
    d.goggles_pct = 60;
    static const int keys[] = { FPVOS_KEY_OK, FPVOS_KEY_LEFT, FPVOS_KEY_RIGHT, FPVOS_KEY_OK, FPVOS_KEY_DOWN, FPVOS_KEY_DOWN, FPVOS_KEY_BACK,
                                FPVOS_KEY_LEFT, FPVOS_KEY_OK, FPVOS_KEY_DOWN, FPVOS_KEY_UP, FPVOS_KEY_BACK, FPVOS_KEY_BACK, 0 };
    const int n_keys = (int)(sizeof keys / sizeof *keys);
    uint64_t now = 90000000u, written = 0;
    fpvos_area menu_was = { 0, 0, 0, 0 };
    double t_whole = 0, t_part = 0;
    int back = 0, drawings = 0;
    for (int k = 0; k < 2 * n_keys; k++) {
        const int theme = k >= n_keys, style = k >= n_keys; /* the second time in another colour, with ARENA */
        if (keys[k % n_keys]) fpvos_ui_menu_key(&m, &w, keys[k % n_keys]);
        d.style = (uint8_t)style;
        d.menu_awake = m.stage != FPVOS_UI_MENU_CLOSED;
        d.menu = (uint8_t)(m.stage == FPVOS_UI_MENU_CLOSED ? FPVOS_UI_HUD_MENU_SHUT : m.stage == FPVOS_UI_MENU_PICK ? FPVOS_UI_HUD_MENU_PICKING : FPVOS_UI_HUD_MENU_UNFOLDED);
        d.menu_side = (uint8_t)m.side;
        const int side = m.stage == FPVOS_UI_MENU_BROWSE || m.stage == FPVOS_UI_MENU_EDIT ? m.side : -1;
        for (int i = 0; i < 14; i++, drawings++) {
            now += i < 10 ? 16600 : 100000;
            const char *clock = k % 3 ? "12:34" : "", *tail = k % 5 == 4 ? "" : "Ready", *head = *tail ? "HD " : "";
            const fpvos_area room = m.stage != FPVOS_UI_MENU_CLOSED ? fpvos_ui_hud_menu_area(&m) : (fpvos_area){ 0, 0, 0, 0 };
            double t = ms();
            memset(apart_px, 0, N * 4);
            fpvos_ui_hud_layered(whole, 1);
            fpvos_ui_hud_draw(whole, apart_px, &d, theme, now);
            fpvos_ui_hud_panels(whole, NULL, &all);
            fpvos_ink_scan(&all_ink, apart_px);
            memset(a, 0, N * 4);
            memset(&all_c, 0, sizeof all_c);
            fpvos_compose(&all_c, a, &all, apart_px, &all_ink, 0, 0, 1, &all_dirty); /* as over the video */
            fpvos_ui_hud_backdrop(whole, a, theme, 255u, side, head, tail);
            fpvos_ui_hud_corner(whole, a, theme, clock, "");
            if (m.stage != FPVOS_UI_MENU_CLOSED) fpvos_ui_hud_menu(whole, a, &m, &w, theme);
            t_whole += ms() - t;

            t = ms();
            fpvos_ink dirty;
            fpvos_area moved[4];
            fpvos_ink_reset(&dirty);
            const uint32_t *ground = fpvos_ui_hud_scene(part, theme, side, head, tail, moved);
            assert(ground);
            for (int j = 0; j < 4; j++) fpvos_ink_area(&dirty, moved[j]);
            fpvos_ink_clear(fixed[back], &ink[back]);
            fpvos_ui_hud_layered(part, 1);
            fpvos_ui_hud_draw(part, fixed[back], &d, theme, now);
            fpvos_ui_hud_corner(part, fixed[back], theme, clock, "");
            fpvos_ink_scan(&ink[back], fixed[back]);
            fpvos_ui_hud_panels(part, NULL, &panels);
            fpvos_ink_area(&dirty, menu_was);
            fpvos_ink_area(&dirty, room);
            fpvos_compose_ground(&c, b, ground, &panels, fixed[back], &ink[back], &ink[back ^ 1], 1, &dirty);
            if (m.stage != FPVOS_UI_MENU_CLOSED) fpvos_ui_hud_menu(part, b, &m, &w, theme);
            t_part += ms() - t;
            fpvos_ink_copy(sent, b, &dirty);
            for (int y = 0; y < FPVOS_INK_H; y++)
                for (int s = 0; s < 2; s++)
                    if (dirty.from[y][s] < dirty.to[y][s]) written += (uint64_t)(dirty.to[y][s] - dirty.from[y][s]);
            menu_was = room, back ^= 1;
            assert(!memcmp(sent, b, N * 4));
            const int off = apart(a, b);
            if (off > 1) printf("key %d, drawing %d: %d apart\n", k, i, off);
            assert(off <= 1);
        }
    }
    printf("%d drawings: whole %.2f ms, only what changed %.2f ms and %d %% of the screen\n", drawings, t_whole / drawings, t_part / drawings,
           (int)(written * 100u / ((uint64_t)drawings * N)));
    fpvos_ui_hud_close(whole), fpvos_ui_hud_close(part);
    free(a), free(b), free(sent), free(apart_px), free(fixed[0]), free(fixed[1]);
    printf("fpvos_ui_ground_test: ok\n");
    return 0;
}
