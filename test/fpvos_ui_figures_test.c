/*
 * SYSTEM > Debug's figures: each core's share from /proc/stat, and the two lines with their colours.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#include <assert.h>

#include "fpvos_ui_figures.h"

int main(void) {
    fpvos_figures_cpu was = { 0 }, now = { 0 };
    fpvos_figures_stat_line("cpu  100 0 0 900 0 0 0 0 0 0", &was); /* all of them together: not a core */
    assert(was.cores == 0);
    fpvos_figures_stat_line("cpu0 100 0 100 700 100 0 0 0 0 0", &was);
    fpvos_figures_stat_line("cpu1 0 0 0 1000 0 0 0 0 0 0", &was);
    fpvos_figures_stat_line("intr 1 2 3 4 5 6 7 8", &was);
    fpvos_figures_stat_line("cpu99 1 1 1 1 1 1 1 1", &was);
    assert(was.cores == 2 && was.busy[0] == 200 && was.all[0] == 1000);
    fpvos_figures_stat_line("cpu0 180 0 116 702 102 0 0 0 0 0", &now); /* 96 busy of 100 */
    fpvos_figures_stat_line("cpu1 28 0 0 1072 0 0 0 0 0 0", &now);
    fpvos_figures f = { .fps = 60, .max_us = 4249, .mem_used_mb = 98, .mem_total_mb = 137, .decoded = 60 };
    fpvos_figures_cores(&was, &now, &f);
    assert(f.cores == 2 && f.core_pct[0] == 96 && f.core_pct[1] == 28);
    fpvos_figures_cpu same = now;
    fpvos_figures g = { 0 };
    fpvos_figures_cores(&now, &same, &g); /* no time gone by */
    assert(g.cores == 2 && g.core_pct[0] == 0);

    char text[FPVOS_FIGURES_TEXT];
    fpvos_figures_text(&f, text);
    assert(!strcmp(text, "60 FPS  MAX 4.2 MS\nCPU\3 96%\1 28%\1  MEM 98/137 MB\1  DEC 60/s"));
    assert(fpvos_figures_mark(74) == FPVOS_FIGURE_PLAIN && fpvos_figures_mark(75) == FPVOS_FIGURE_AMBER && fpvos_figures_mark(90) == FPVOS_FIGURE_RED);
    f.cores = 0, f.mem_total_mb = 0, f.decoded = -1; /* nothing known but its own */
    fpvos_figures_text(&f, text);
    assert(!strcmp(text, "60 FPS  MAX 4.2 MS\n"));
    f.cores = FPVOS_FIGURES_CORES, f.mem_used_mb = f.mem_total_mb = 99999999, f.decoded = 1000000000; /* the longest fits */
    for (int i = 0; i < f.cores; i++) f.core_pct[i] = 100;
    fpvos_figures_text(&f, text);
    assert(strlen(text) < sizeof text);
    printf("fpvos_ui_figures_test: ok\n");
    return 0;
}
