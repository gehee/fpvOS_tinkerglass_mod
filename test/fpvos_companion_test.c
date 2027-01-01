/* service/fpvos_companion.c with a made-up page and a made-up UI: who it is, the settings read, a change taken and refused, what is not
 * asked for and what is no frame, in pieces; a second page takes over from the first; stopping does not wait.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#undef NDEBUG
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "fpvos_companion.h"

static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t crc(const uint8_t *p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) c = c & 1u ? c >> 1 ^ 0xedb88320u : c >> 1;
    }
    return ~c;
}
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static int page(void) {
    struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = "./fpvos/stream.sock" };
    const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    assert(fd >= 0 && connect(fd, (struct sockaddr *)&a, sizeof a) == 0);
    const struct timeval t = { 6, 0 };
    assert(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t) == 0);
    return fd;
}
static size_t frame(uint8_t *f, uint32_t command, uint32_t seq, const char *text) {
    const size_t n = strlen(text);
    memset(f, 0, 36);
    memcpy(f, "OTRA", 4);
    f[4] = 0xdc, f[5] = 0x0c, f[6] = 1, f[10] = 0xcd, f[11] = 0xab;
    put32(f + 12, command), f[16] = 2, put32(f + 20, (uint32_t)n), put32(f + 24, seq);
    memcpy(f + 36, text, n);
    put32(f + 32, crc(f, 36 + n));
    return 36 + n;
}
static void give(int fd, const void *d, size_t n) { assert(send(fd, d, n, MSG_NOSIGNAL) == (ssize_t)n); }
static uint8_t g_in[8192];
static size_t answer(int fd, uint32_t command, uint32_t seq) { /* its payload is at g_in + 36 */
    assert(recv(fd, g_in, 36, MSG_WAITALL) == 36 && !memcmp(g_in, "OTRA", 4) && g_in[6] == 2);
    const uint32_t n = get32(g_in + 20), sum = get32(g_in + 32);
    assert(n <= sizeof g_in - 37 && (!n || recv(fd, g_in + 36, n, MSG_WAITALL) == (ssize_t)n));
    put32(g_in + 32, 0);
    assert(crc(g_in, 36 + n) == sum && get32(g_in + 12) == command && get32(g_in + 24) == seq);
    g_in[36 + n] = 0;
    return n;
}
static size_t ask(int fd, uint32_t command, uint32_t seq, const char *text) {
    static uint8_t f[8192];
    give(fd, f, frame(f, command, seq, text));
    return answer(fd, command, seq);
}
static const char *said(void) { return (const char *)g_in + 40; }
static int status(void) { return (int)get32(g_in + 36); }

static void put(const char *name, const char *text) {
    FILE *f = fopen("new", "w");
    assert(f && fputs(text, f) >= 0 && fclose(f) == 0 && rename("new", name) == 0);
}
static int g_refuse, g_done; /* atomic */
static char g_taken[5000];
static void *ui(void *arg) {
    (void)arg;
    while (!__atomic_load_n(&g_done, __ATOMIC_ACQUIRE)) {
        usleep(20000);
        FILE *f = fopen("fpvos/companion/set", "r");
        if (!f) continue;
        g_taken[fread(g_taken, 1, sizeof g_taken - 1, f)] = 0;
        fclose(f);
        unlink("fpvos/companion/set");
        put("fpvos/companion/result", __atomic_load_n(&g_refuse, __ATOMIC_ACQUIRE) ? "error: canopy_left_big does not take cell\n" : "ok\n");
    }
    return NULL;
}

int main(void) {
    char dir[] = "/tmp/fpvos_companion.XXXXXX", where[256];
    static uint8_t f[8192], many[16384];
    assert(mkdtemp(dir) && chdir(dir) == 0 && setenv("TG_RUN_ROOT", ".", 1) == 0);
    assert(fpvos_companion_dir(".", where, sizeof where) == 0 && !strcmp(where, "./fpvos/companion"));
    assert(fpvos_companion_dir(".", where, 12) == -1);
    fpvos_companion *c = fpvos_companion_start(".", "2027.1.beta1 (0123abcd)");
    assert(c);

    int fd = page();
    assert(ask(fd, 60, 7, "") == 300);
    assert(!strcmp((char *)g_in + 36 + 4, "2027.1.beta1") && !strcmp((char *)g_in + 36 + 36, "fpvOS mod") && !strcmp((char *)g_in + 36 + 200, "DJI_GOGGLES_3") &&
           get32(g_in + 36 + 232) == 0);
    /* no UI yet */
    assert(ask(fd, 203, 8, "") == 68 && status() == -1 && strstr(said(), "not running"));
    assert(ask(fd, 204, 9, "a: b\n") == 68 && status() == -1 && strstr(said(), "not running") && access("fpvos/companion/set", F_OK) != 0);

    put("fpvos/companion/current", "format: 1\ncanopy_left_big: voltage\n");
    assert(ask(fd, 203, 10, "") == 4 + 35 && status() == 0 && !strcmp(said(), "format: 1\ncanopy_left_big: voltage\n"));

    /* a UI that stands still: said after a while, and the change is not left for later */
    double t = now();
    assert(ask(fd, 204, 11, "canopy_left_big: speed\n") == 68 && status() == -1 && strstr(said(), "did not answer") && now() - t < 4.0);
    assert(access("fpvos/companion/set", F_OK) != 0);

    pthread_t thr;
    assert(pthread_create(&thr, NULL, ui, NULL) == 0);
    assert(ask(fd, 204, 12, "format: 1\ncanopy_left_big: speed\n") == 68 && status() == 0 && !strcmp(said(), "OK"));
    assert(!strcmp(g_taken, "format: 1\ncanopy_left_big: speed\n"));
    __atomic_store_n(&g_refuse, 1, __ATOMIC_RELEASE);
    assert(ask(fd, 204, 13, "canopy_left_big: cell\n") == 68 && status() == -1 && !strcmp(said(), "canopy_left_big does not take cell"));
    g_taken[0] = 0;
    assert(ask(fd, 204, 14, "canopy_left_big: \x1b[2J\n") == 68 && status() == -1 && !strcmp(said(), "invalid settings") && !g_taken[0]);
    assert(ask(fd, 204, 15, "") == 68 && status() == -1);

    /* every other request of fpvOS's receivers (an install, a restart, a file) is not known here */
    static const uint32_t others[] = { 0, 1, 58, 59, 61, 112, 115, 116, 117, 118, 200, 201, 205, 206, 207, 208, 209, 210, 211, 0xffffffffu };
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        give(fd, f, frame(f, others[i], 100u + (uint32_t)i, "anything"));
        assert(answer(fd, 0, 100u + (uint32_t)i) == 0);
    }

    /* other bytes before a frame, a broken frame, two at once, and one byte after the other */
    size_t n = 0;
    memcpy(many, "AT\r\nOTOTRA", 10), n = 10;
    size_t k = frame(many + n, 60, 20, "x");
    many[n + 36] ^= 1, n += k;
    n += frame(many + n, 60, 21, "");
    n += frame(many + n, 203, 22, "");
    give(fd, many, n);
    assert(answer(fd, 60, 21) == 300 && answer(fd, 203, 22) == 39);
    for (size_t i = 0; i < n; i++) give(fd, many + i, 1);
    assert(answer(fd, 60, 21) == 300 && answer(fd, 203, 22) == 39);
    /* a length that is none, and noise for longer than there is room */
    k = frame(f, 60, 23, "");
    put32(f + 20, 0x7fffffffu);
    give(fd, f, k);
    memset(many, 'O', sizeof many);
    give(fd, many, sizeof many);
    assert(ask(fd, 60, 24, "") == 300);
    /* the longest settings */
    memset(many, 'a', 4000), many[4000] = 0;
    __atomic_store_n(&g_refuse, 0, __ATOMIC_RELEASE);
    assert(ask(fd, 204, 25, (char *)many) == 68 && status() == 0 && strlen(g_taken) == 4000);

    /* another page: the first is let go, also in the middle of a frame */
    give(fd, f, 20);
    const int second = page();
    assert(ask(second, 60, 1, "") == 300);
    assert(recv(fd, g_in, 1, 0) == 0);
    close(fd);
    close(second);
    fd = page();
    assert(ask(fd, 60, 2, "") == 300);

    /* stopped while a change waits for the UI */
    __atomic_store_n(&g_done, 1, __ATOMIC_RELEASE);
    pthread_join(thr, NULL);
    give(fd, f, frame(f, 204, 3, "canopy_left_big: speed\n"));
    usleep(300000);
    t = now();
    fpvos_companion_stop(c);
    assert(now() - t < 0.5 && recv(fd, g_in, 1, 0) <= 0);
    close(fd);
    /* and the next receiver's takes the same place */
    c = fpvos_companion_start(".", "x");
    assert(c);
    fd = page();
    assert(ask(fd, 60, 4, "") == 300);
    close(fd);
    fpvos_companion_stop(c);
    fpvos_companion_stop(NULL);
    assert(setenv("TG_RUN_ROOT", "./nowhere", 1) == 0 && !fpvos_companion_start(".", "x"));
    printf("fpvos_companion_test: ok\n");
    return 0;
}
