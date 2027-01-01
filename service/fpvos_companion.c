/*
 * fpvos_companion.c — see fpvos_companion.h. A frame is 36 bytes, little endian, and its payload: magic, version, type (1 a
 * request, 2 an answer), command at 12, length at 20, the request's number at 24, CRC-32 of it all at 32 (counted as 0).
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* pipe2 */
#endif
#include "fpvos_companion.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "tg_stream.h"

#define HEADER     36u
#define TEXT_MAX   4000u /* of the settings, as on every fpvOS receiver */
#define ANSWER_MS  3000  /* the UI looks for a change four times a second */
#define WRITE_MS   2000  /* a page that reads nothing for so long is let go */

enum { UNKNOWN = 0, FIND_DEVICE = 60, GET_CONFIG = 203, SET_CONFIG = 204 };

struct fpvos_companion {
    pthread_t thread;
    int listen, client; /* client -1: none */
    int stop[2];        /* a pipe: a byte in it ends the thread */
    char dir[256], version[32];
    size_t have;
    uint8_t in[HEADER + TEXT_MAX], out[HEADER + 4u + TEXT_MAX];
};

static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }

static uint32_t frame_crc(const uint8_t *p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) {
        c ^= i >= 32u && i < 36u ? 0u : p[i];
        for (int b = 0; b < 8; b++) c = c >> 1 ^ (c & 1u ? 0xedb88320u : 0u);
    }
    return ~c;
}

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* `ms` later: 0; told to stop before that: 1 */
static int stopping(fpvos_companion *c, int ms) {
    struct pollfd p = { c->stop[0], POLLIN, 0 };
    return poll(&p, 1, ms) > 0;
}

/* The payload is at out + HEADER. 0, or -1: the page is gone */
static int answer(fpvos_companion *c, uint32_t command, size_t n) {
    memcpy(c->out, c->in, HEADER);
    c->out[6] = 2, c->out[7] = 0;
    put32(c->out + 12, command);
    put32(c->out + 20, (uint32_t)n);
    put32(c->out + 32, frame_crc(c->out, HEADER + n));
    for (size_t at = 0; at < HEADER + n;) {
        const ssize_t k = send(c->client, c->out + at, HEADER + n - at, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (k > 0) { at += (size_t)k; continue; }
        if (k < 0 && errno == EINTR) continue;
        struct pollfd p[2] = { { c->client, POLLOUT, 0 }, { c->stop[0], POLLIN, 0 } };
        if (k == 0 || (errno != EAGAIN && errno != EWOULDBLOCK) || poll(p, 2, WRITE_MS) <= 0 || p[1].revents) return -1;
    }
    return 0;
}

/* 0: done; -1: why not */
static int answer_status(fpvos_companion *c, int status, const char *text) {
    uint8_t *body = c->out + HEADER;
    memset(body, 0, 68);
    put32(body, (uint32_t)status);
    snprintf((char *)body + 4, 64, "%s", text);
    return answer(c, get32(c->in + 12), 68);
}

static int find_device(fpvos_companion *c) {
    uint8_t *body = c->out + HEADER;
    memset(body, 0, 300);
    put32(body, TEXT_MAX);
    snprintf((char *)body + 4, 32, "%s", c->version);
    snprintf((char *)body + 36, 32, "fpvOS mod");
    snprintf((char *)body + 168, 32, "fpvos-goggles3"); /* the same on all of them: no number of the goggles' */
    snprintf((char *)body + 200, 32, "DJI_GOGGLES_3");
    snprintf((char *)body + 236, 64, "normal mode");
    return answer(c, FIND_DEVICE, 300);
}

static FILE *open_in(const fpvos_companion *c, const char *name, const char *mode) {
    char path[300];
    snprintf(path, sizeof path, "%s/%s", c->dir, name);
    return fopen(path, mode);
}
static void remove_in(const fpvos_companion *c, const char *name) {
    char path[300];
    snprintf(path, sizeof path, "%s/%s", c->dir, name);
    unlink(path);
}

static int get_config(fpvos_companion *c) {
    FILE *f = open_in(c, "current", "re");
    if (!f) return answer_status(c, -1, "the fpvOS menu is not running");
    const size_t n = fread(c->out + HEADER + 4, 1, TEXT_MAX, f);
    const int more = fgetc(f) != EOF;
    fclose(f);
    if (!n || more) return answer_status(c, -1, "settings not readable");
    put32(c->out + HEADER, 0);
    return answer(c, GET_CONFIG, 4 + n);
}

static int set_config(fpvos_companion *c, const uint8_t *text, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (text[i] != '\n' && text[i] != '\t' && (text[i] < 0x20 || text[i] > 0x7e)) return answer_status(c, -1, "invalid settings");
    if (!n) return answer_status(c, -1, "invalid settings");
    FILE *f = open_in(c, "current", "re");
    if (!f) return answer_status(c, -1, "the fpvOS menu is not running");
    fclose(f);
    remove_in(c, "result");
    char from[300], to[300];
    snprintf(from, sizeof from, "%s/set.new", c->dir);
    snprintf(to, sizeof to, "%s/set", c->dir);
    f = fopen(from, "we");
    int bad = !f || fwrite(text, 1, n, f) != n;
    if (f && fclose(f)) bad = 1;
    if (bad || rename(from, to)) {
        unlink(from);
        return answer_status(c, -1, "settings not passed on");
    }
    for (const int64_t until = now_ms() + ANSWER_MS; now_ms() < until;) {
        if (stopping(c, 50)) return -1;
        if (!(f = open_in(c, "result", "re"))) continue;
        char said[128] = "";
        if (!fgets(said, sizeof said, f)) said[0] = 0;
        fclose(f);
        remove_in(c, "result");
        said[strcspn(said, "\r\n")] = 0;
        if (!strcmp(said, "ok")) return answer_status(c, 0, "OK");
        return answer_status(c, -1, !strncmp(said, "error: ", 7) ? said + 7 : "settings refused");
    }
    unlink(to); /* not taken later, when nobody waits for it */
    return answer_status(c, -1, "the fpvOS menu did not answer");
}

/* The whole frames that are there. What is none is passed over byte by byte. 0, or -1: let the page go */
static int take(fpvos_companion *c) {
    size_t at = 0;
    int gone = 0;
    while (!gone && c->have - at >= HEADER) {
        const uint8_t *p = c->in + at;
        const uint32_t n = get32(p + 20);
        if (memcmp(p, "OTRA", 4) || n > TEXT_MAX) { at++; continue; }
        if (c->have - at < HEADER + n) break;
        if (at) memmove(c->in, p, c->have -= at), at = 0, p = c->in;
        if (get32(p + 32) != frame_crc(p, HEADER + n) || p[6] != 1 || p[7]) { at++; continue; }
        switch (get32(p + 12)) {
            case FIND_DEVICE: gone = find_device(c); break;
            case GET_CONFIG: gone = get_config(c); break;
            case SET_CONFIG: gone = set_config(c, p + HEADER, n); break;
            default: gone = answer(c, UNKNOWN, 0);
        }
        at = HEADER + n;
    }
    memmove(c->in, c->in + at, c->have -= at);
    return gone;
}

static void let_go(fpvos_companion *c) {
    if (c->client >= 0) close(c->client);
    c->client = -1;
    c->have = 0;
}

static void *companion_thread(void *arg) {
    fpvos_companion *c = arg;
    for (;;) {
        struct pollfd p[3] = { { c->stop[0], POLLIN, 0 }, { c->listen, POLLIN, 0 }, { c->client, POLLIN, 0 } }; /* -1 is passed over */
        if (poll(p, 3, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (p[0].revents) break;
        if (p[2].revents) {
            const ssize_t n = recv(c->client, c->in + c->have, sizeof c->in - c->have, MSG_DONTWAIT);
            if (n > 0) c->have += (size_t)n;
            if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR) || take(c) != 0) let_go(c);
        }
        if (p[1].revents & (POLLERR | POLLNVAL)) break;
        if (p[1].revents) { /* the newest page: one that was closed without a word is still here */
            const int fd = tg_stream_accept(c->listen, 0);
            if (fd >= 0) let_go(c), c->client = fd;
        }
    }
    let_go(c);
    return NULL;
}

int fpvos_companion_dir(const char *run_root, char *out, size_t n) {
    for (int whole = 0; whole < 2; whole++) {
        const int k = snprintf(out, n, "%s/fpvos%s", run_root, whole ? "/companion" : "");
        if (k < 0 || (size_t)k >= n || (mkdir(out, 0755) && errno != EEXIST)) return -1;
    }
    return 0;
}

fpvos_companion *fpvos_companion_start(const char *run_root, const char *version) {
    fpvos_companion *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->client = -1;
    snprintf(c->version, sizeof c->version, "%.*s", (int)strcspn(version, " "), version);
    if (fpvos_companion_dir(run_root, c->dir, sizeof c->dir) || pipe2(c->stop, O_CLOEXEC)) {
        free(c);
        return NULL;
    }
    c->listen = tg_stream_listen("fpvos");
    if (c->listen < 0 || pthread_create(&c->thread, NULL, companion_thread, c)) {
        printf("join: companion: no connection for the Companion's page: %s\n", strerror(errno));
        if (c->listen >= 0) close(c->listen);
        close(c->stop[0]), close(c->stop[1]);
        free(c);
        return NULL;
    }
    return c;
}

void fpvos_companion_stop(fpvos_companion *c) {
    if (!c) return;
    while (write(c->stop[1], "", 1) < 0 && errno == EINTR) {}
    pthread_join(c->thread, NULL);
    close(c->stop[0]), close(c->stop[1]);
    close(c->listen);
    free(c);
}
