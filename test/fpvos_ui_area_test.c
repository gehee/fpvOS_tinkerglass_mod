/* What is drawn alone (the pairing figure, the menu) stays within the area it says, and a screen put together from such areas is
 * the one drawn whole. Args: the fonts' folder (assets).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fpvos_layers.h"
#include "fpvos_ui_hud.h"
#include "fpvos_ui_menu.h"

#define W FPVOS_UI_HUD_W
#define H FPVOS_UI_HUD_H
#define SUB "Push the bind button on the air unit  -  BACK to cancel"

static uint32_t *screen(void) {
    uint32_t *p = calloc((size_t)W * H, 4u);
    assert(p);
    return p;
}

static void only_within(const uint32_t *px, fpvos_area a) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (px[y * W + x]) assert(x >= a.x0 && x < a.x1 && y >= a.y0 && y < a.y1);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    fpvos_ui_hud *h = fpvos_ui_hud_open(argv[1]);
    assert(h);
    uint32_t *alone = screen(), *fixed = screen(), *px = screen(), *whole = screen(), *base = screen();

    /* the figure at every stage, and its texts */
    static const struct { const char *head, *sub; } say[] = { { "BINDING   119s", SUB }, { "CANCELLING", "" }, { "BOUND", "DE:AD:BE:EF   saved" },
                                                             { "NO AIR UNIT FOUND", "Push the bind button on the air unit" } };
    for (int k = 0; k < 4; k++) {
        const fpvos_area a = fpvos_ui_hud_lock_area(h, say[k].head, say[k].sub);
        memset(alone, 0, (size_t)W * H * 4u);
        for (int i = 0; i < 60; i++) fpvos_ui_hud_lock(h, alone, 0, (float)i * 0.17f, k == 2 ? (float)i * 0.03f : -1.0f, say[k].head, say[k].sub);
        only_within(alone, a);
    }
    /* counting down needs no more room than it began with, and the side panels stay clear of it */
    const fpvos_area room = fpvos_ui_hud_lock_area(h, "BINDING   119s", SUB);
    for (int s = 0; s < 120; s++) {
        char head[24];
        snprintf(head, sizeof head, "BINDING   %ds", s);
        assert(fpvos_area_holds(room, fpvos_ui_hud_lock_area(h, head, SUB)));
    }
    assert(fpvos_area_holds(room, fpvos_ui_hud_lock_area(h, "CANCELLING", "")));
    assert(!fpvos_area_holds(room, (fpvos_area){ 0, 0, W, H }));

    /* the menu, on both sides and each tab, through its unfolding, with a value being edited too */
    static fpvos_ui_air air;
    static const uint8_t ch[] = { 23, 15 };
    static const uint16_t mhz[] = { 5740, 5839 };
    fpvos_ui_menu_world w = { .channel = 15, .channels = ch, .mhz = mhz, .channel_count = 2, .width_mhz = 20, .air = &air, .binding = 1, .bind_s = 90 };
    uint64_t now = 10000000u;
    for (int side = 0; side < 2; side++)
        for (int linked = 0; linked < 2; linked++) {
            fpvos_ui_menu m;
            fpvos_ui_menu_init(&m);
            w.linked = w.can_send = linked, w.binding = !linked;
            fpvos_ui_menu_key(&m, &w, FPVOS_KEY_OK);
            assert(fpvos_ui_hud_menu_area(&m).x1 == 0); /* the panels name themselves: nothing drawn */
            fpvos_ui_menu_key(&m, &w, side ? FPVOS_KEY_RIGHT : FPVOS_KEY_LEFT);
            fpvos_ui_menu_key(&m, &w, FPVOS_KEY_OK);
            int tabs[FPVOS_UI_MENU_SIDE_TABS];
            const int n = fpvos_ui_menu_tabs(&m, &w, side, tabs);
            for (int t = 0; t < n; t++) {
                m.tab[side] = tabs[t], m.row = 0, m.stage = FPVOS_UI_MENU_BROWSE;
                fpvos_ui_menu_row rows[FPVOS_UI_MENU_ROWS];
                const int count = fpvos_ui_menu_rows(&m, &w, tabs[t], rows);
                for (int r = -1; r < count; r++) {
                    if (r >= 0 && !rows[r].editable) continue;
                    m.stage = r < 0 ? FPVOS_UI_MENU_BROWSE : FPVOS_UI_MENU_EDIT, m.row = r < 0 ? 0 : r, m.choice = 0;
                    fpvos_ui_hud_data d = fpvos_ui_hud_none();
                    d.menu_awake = 1, d.menu = FPVOS_UI_HUD_MENU_UNFOLDED, d.menu_side = (uint8_t)side;
                    for (int f = 0; f < (r < 0 ? 3 : 1); f++) fpvos_ui_hud_draw(h, base, &d, 0, now += 90000u); /* it unfolds */
                    memset(alone, 0, (size_t)W * H * 4u);
                    fpvos_ui_hud_menu(h, alone, &m, &w, 0);
                    only_within(alone, fpvos_ui_hud_menu_area(&m));
                }
            }
        }

    /* the idle screen while pairing: the figure moves alone, then the menu opens over it and its cursor moves */
    fpvos_ui_menu m;
    fpvos_ui_menu_init(&m);
    w.linked = w.can_send = 0, w.binding = 1;
    fpvos_ui_hud_data d = fpvos_ui_hud_none();
    memset(base, 0, (size_t)W * H * 4u);
    fpvos_ui_hud_draw(h, base, &d, 0, now += 1000000u);
    fpvos_ui_hud_backdrop(h, base, 0, 255, -1, "", "");
    memcpy(fixed, base, (size_t)W * H * 4u);
    uint32_t *under = malloc((size_t)(room.x1 - room.x0) * (size_t)(room.y1 - room.y0) * 4u);
    assert(under);
    fpvos_area_keep(under, fixed, room);
    static fpvos_composed done, all;
    static fpvos_panels none;
    static fpvos_ink ink, dirty;
    fpvos_ink_scan(&ink, fixed);
    fpvos_compose(&done, px, &none, fixed, &ink, 0, 0, 1, &dirty);
    fpvos_area menu_room = { 0, 0, 0, 0 };
    for (int i = 0; i < 24; i++) {
        const float ph = 0.4f + (float)i * 0.21f;
        char head[24];
        snprintf(head, sizeof head, "BINDING   %ds", 110 - i);
        if (i == 8) fpvos_ui_menu_key(&m, &w, FPVOS_KEY_OK), fpvos_ui_menu_key(&m, &w, FPVOS_KEY_RIGHT), fpvos_ui_menu_key(&m, &w, FPVOS_KEY_OK);
        if (i > 8 && i < 16) fpvos_ui_menu_key(&m, &w, FPVOS_KEY_DOWN);
        if (i == 18) fpvos_ui_menu_key(&m, &w, FPVOS_KEY_BACK), fpvos_ui_menu_key(&m, &w, FPVOS_KEY_BACK);
        fpvos_ink_reset(&dirty);
        fpvos_area_put(fixed, under, room);
        fpvos_ui_hud_lock(h, fixed, 0, ph, -1.0f, head, SUB);
        fpvos_compose_area(&done, px, fixed, room, &dirty);
        fpvos_compose_area(&done, px, fixed, menu_room, &dirty);
        menu_room = fpvos_ui_hud_menu_area(&m);
        fpvos_compose_area(&done, px, fixed, menu_room, &dirty);
        fpvos_ui_hud_menu(h, px, &m, &w, 0);
        /* the same, whole */
        memcpy(alone, base, (size_t)W * H * 4u);
        fpvos_ui_hud_lock(h, alone, 0, ph, -1.0f, head, SUB);
        static fpvos_ink ink2, dirty2;
        fpvos_ink_scan(&ink2, alone);
        fpvos_compose(&all, whole, &none, alone, &ink2, 0, 0, 1, &dirty2);
        fpvos_ui_hud_menu(h, whole, &m, &w, 0);
        fpvos_ink_full(&all.ink);
        assert(!memcmp(px, whole, (size_t)W * H * 4u));
    }
    free(under), free(alone), free(fixed), free(px), free(whole), free(base);
    fpvos_ui_hud_close(h);
    puts("fpvos_ui_area_test: ok");
    return 0;
}
