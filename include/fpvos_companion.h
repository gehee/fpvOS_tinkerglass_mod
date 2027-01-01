/*
 * fpvos_companion.h — the fpvOS Companion's web page on a computer, over the USB cable: what fpvOS here is, and its HUD layout
 * read and changed. The page opens a stream to this mod on TinkerGlass's link (tg_stream.h); what goes over it are the frames
 * fpvOS's receivers answer on their USB serial port.
 *
 * Three requests are answered: who is there, the settings the page may change, and a change to them. The last two only carry
 * text between the page and the UI (kestrel-gnd's ui/remote_config.hpp), which checks every value; the one place written is
 * the folder they meet in, below the mod's run folder. There is no request for a file, a command, the radio or DJI's firmware.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef FPVOS_COMPANION_H
#define FPVOS_COMPANION_H

#include <stddef.h>

typedef struct fpvos_companion fpvos_companion;

/* The folder the UI and this meet in, for kg_goggles_config.configurator; made if it is not there. 0, or -1 */
int fpvos_companion_dir(const char *run_root, char *out, size_t n);
/* Listens, in a thread of its own; `version` is fpvOS's. NULL if it cannot: all else goes on without it. */
fpvos_companion *fpvos_companion_start(const char *run_root, const char *version);
void fpvos_companion_stop(fpvos_companion *c);

#endif
