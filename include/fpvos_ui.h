/*
 * fpvos_ui.h — the fpvOS UI of a session: its HUD, menu and Stats screen over the video, on the goggles' buttons. One thread
 * draws, another reads the buttons; the receiver feeds it what it knows and asks it what is to be done. Settings stay on
 * the settings page: the menu reads and writes that, and the session's own code takes it to the air unit.
 *
 * With the UI off, fpvos_ui_start() returns NULL, and every call does nothing with that.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef FPVOS_UI_H
#define FPVOS_UI_H

#include <stddef.h>
#include <stdint.h>

#include "ar8030_osd.h"
#include "fpvos_latency.h"
#include "fpvos_osd_link.h"
#include "video_out.h"

typedef struct fpvos_ui fpvos_ui;

/* What the receiver knows of the link, as the UI asks for it some times a second */
typedef struct {
    int      linked, pairing, can_send;
    int      restarting;    /* the radio is loaded anew: a new link after a loss or a stop, or what the menu asked for */
    int      foreign;       /* the air unit heard is paired to another receiver: only Bind helps */
    int      searching;     /* the other channels are being listened on, as the menu asked */
    int      strips_failed; /* a number of strips that is not tried again, 0: none */
    int      quality;       /* 0..100 */
    int      kbps, fps;     /* of the video, over the last second */
    int      latency_ms;    /* -1: not known */
    int      mcs;           /* as named, -99: not known */
    int      width_mhz;     /* 0: not known */
    int      channel, mhz;
    int      video_width, video_height, video_fps; /* of the pictures coming in, 0: none yet */
    uint32_t lost;          /* pictures lost so far */
    uint32_t peer;          /* the paired air unit's address, 0: not known */
    uint64_t last_video_us; /* CLOCK_MONOTONIC, 0: none yet */
} fpvos_ui_link;

typedef struct {
    fpvos_video_out *video;
    fpvos_osd_link  *osd;       /* the buzzer is on the preload's side */
    const char      *data_dir, *run_root;
    void           (*sample)(fpvos_ui_link *link, void *ctx);
    void           (*act)(int what, void *ctx); /* FPVOS_UI_DO_*, from a thread of the UI's; one at a time */
    void           (*latency)(void *ctx); /* hand the pictures shown since the last call to fpvos_ui_picture() */
    void            *ctx;
} fpvos_ui_cfg;

/* What the receiver is to do for the menu */
enum {
    FPVOS_UI_DO_NOTHING,
    FPVOS_UI_DO_STOP,    /* end the session */
    FPVOS_UI_DO_RESTART, /* start the video anew: Picture Size */
    FPVOS_UI_DO_PAIR,    /* open the pairing window */
    FPVOS_UI_DO_UNPAIR,  /* close it */
    FPVOS_UI_DO_PAIR_OVER, /* the same, its time being over: the next receiver says that none was found */
    FPVOS_UI_DO_SEARCH,  /* look for the air unit on the other channels now; only listens */
    FPVOS_UI_DO_RADIO,   /* load the radio anew: FCC Power */
};

/* The Picture Size that is kept, percent. The video output is given it before it opens. */
int fpvos_ui_picture_size(const char *data_dir);

/* NULL if the "HUD and menu" setting says no, or there are no fonts or no screen layer */
fpvos_ui *fpvos_ui_start(const fpvos_ui_cfg *cfg);
/* before the video output is closed */
void fpvos_ui_stop(fpvos_ui *ui);
/* the flight controller armed (1), disarmed (0), or nothing says (-1) */
int fpvos_ui_armed(const fpvos_ui *ui);
/* 1: LEAD TIGHT is chosen in the menu */
int fpvos_ui_lead_tight(const fpvos_ui *ui);
/* 1: the air unit is to ask the flight controller for what AR needs (AR8030_CMD_AR), 0: not any more, -1: it was never to, on this link */
int fpvos_ui_ar(const fpvos_ui *ui);

/* The flight controller's OSD, and the air unit's messages as they come on the OSD port */
void fpvos_ui_osd(fpvos_ui *ui, const ar8030_osd_screen *screen);
void fpvos_ui_air_bytes(fpvos_ui *ui, const uint8_t *data, size_t len);
/* A picture reached the screen: `one` as fpvos_lat_take() gave it, at `shown_us` on the air unit's clock */
void fpvos_ui_picture(fpvos_ui *ui, const fpvos_lat_one *one, uint64_t shown_us, uint32_t lost);
/* A picture as it came (Annex B), taken at time_us: for the camera stream recorder, and the camera IMU's message in it moves
 * the Dynamic HUD. 1: the recorder waits for a keyframe to begin with. */
int fpvos_ui_au(fpvos_ui *ui, const uint8_t *annexb, size_t len, int keyframe, uint64_t time_us);
/* Before the video output is opened: Picture Size and the Stats screen's box, if this UI is going to be used */
void fpvos_ui_video_prepare(const char *data_dir);
/* 1: the menu has this tone (FPVOS_TONE_*) switched off */
int fpvos_ui_quiet(const fpvos_ui *ui, int tone);
/* 1: there is no UI, or it gave up: DJI's is to be shown */
int fpvos_ui_gone(const fpvos_ui *ui);

#endif /* FPVOS_UI_H */
