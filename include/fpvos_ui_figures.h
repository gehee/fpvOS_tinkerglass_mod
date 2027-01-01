/*
 * fpvos_ui_figures.h - SYSTEM > Debug's figures in the top left corner, as kestrel-gnd's ui/resources.hpp writes them:
 *
 *   60 FPS  MAX 4.2 MS
 *   CPU 96% 28%  MEM 98/137 MB  DEC 60/s
 *
 * how often this UI was drawn in the last second and its slowest drawing, each core busy, memory in use, and the pictures
 * decoded a second. A core and the memory turn amber from 75 % and red from 90 %.
 *
 * Parts of this file are ported from kestrel-gnd, the receiver of fpvOS (https://github.com/gehee/kestrel-gnd).
 * Copyright (C) 2026 gehee and the kestrel-gnd contributors.
 * Those parts are free software under the GNU General Public License, version 3, as published by the Free
 * Software Foundation, and come WITHOUT ANY WARRANTY; see LICENSES/GPL-3.0-only.txt. Changed for this mod
 * since 2026-12-30.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later AND GPL-3.0-only
 */
#ifndef FPVOS_UI_FIGURES_H
#define FPVOS_UI_FIGURES_H

#include <stdio.h>
#include <string.h>

#define FPVOS_FIGURES_TEXT 160
#define FPVOS_FIGURES_CORES 8
/* before a piece of the text: its colour */
#define FPVOS_FIGURE_PLAIN '\1'
#define FPVOS_FIGURE_AMBER '\2'
#define FPVOS_FIGURE_RED   '\3'

/* /proc/stat's cores, in ticks since the start */
typedef struct {
    int cores;
    unsigned long long busy[FPVOS_FIGURES_CORES], all[FPVOS_FIGURES_CORES];
} fpvos_figures_cpu;

typedef struct {
    int fps, max_us;                  /* this UI's */
    int cores, core_pct[FPVOS_FIGURES_CORES];
    long mem_used_mb, mem_total_mb;   /* 0: not known */
    int decoded;                      /* pictures a second, -1: not known */
} fpvos_figures;

static inline void fpvos_figures_stat_line(const char *line, fpvos_figures_cpu *out) {
    unsigned long long n[8] = { 0 }, all = 0;
    int core;
    if (sscanf(line, "cpu%d %llu %llu %llu %llu %llu %llu %llu %llu", &core, &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7]) < 5 ||
        core < 0 || core >= FPVOS_FIGURES_CORES) return;
    for (int i = 0; i < 8; i++) all += n[i];
    out->busy[core] = all - n[3] - n[4]; /* all but idle and waiting for the disk */
    out->all[core] = all;
    if (core >= out->cores) out->cores = core + 1;
}

/* Each core's share of the time since `was` */
static inline void fpvos_figures_cores(const fpvos_figures_cpu *was, const fpvos_figures_cpu *now, fpvos_figures *f) {
    f->cores = 0;
    for (int i = 0; i < now->cores && i < was->cores; i++) {
        const unsigned long long all = now->all[i] - was->all[i], busy = now->busy[i] - was->busy[i];
        f->core_pct[i] = now->all[i] > was->all[i] && now->busy[i] >= was->busy[i] ? (int)(busy * 100u / all) : 0;
        f->cores = i + 1;
    }
}

static inline char fpvos_figures_mark(int pct) { return pct >= 90 ? FPVOS_FIGURE_RED : pct >= 75 ? FPVOS_FIGURE_AMBER : FPVOS_FIGURE_PLAIN; }

static inline void fpvos_figures_text(const fpvos_figures *f, char out[FPVOS_FIGURES_TEXT]) {
    int at = snprintf(out, FPVOS_FIGURES_TEXT, "%d FPS  MAX %d.%d MS\n", f->fps, f->max_us / 1000, f->max_us % 1000 / 100);
    const char *gap = "";
#define FIGURE_(...) do { if (at < FPVOS_FIGURES_TEXT) at += snprintf(out + at, (size_t)(FPVOS_FIGURES_TEXT - at), __VA_ARGS__); } while (0)
    if (f->cores > 0) {
        FIGURE_("CPU");
        for (int i = 0; i < f->cores; i++) FIGURE_("%c %d%%", fpvos_figures_mark(f->core_pct[i]), f->core_pct[i]);
        gap = "  ";
    }
    if (f->mem_total_mb > 0) {
        FIGURE_("%c%sMEM %ld/%ld MB", fpvos_figures_mark((int)(100 * f->mem_used_mb / f->mem_total_mb)), gap, f->mem_used_mb, f->mem_total_mb);
        gap = "  ";
    }
    if (f->decoded >= 0) FIGURE_("%c%sDEC %d/s", FPVOS_FIGURE_PLAIN, gap, f->decoded);
#undef FIGURE_
}

#endif /* FPVOS_UI_FIGURES_H */
