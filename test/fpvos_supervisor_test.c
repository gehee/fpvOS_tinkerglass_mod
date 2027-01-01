/*
 * fpvos_supervisor_test.c — cmd_session() with a stand-in for the receiver and the radio (Linux only: /proc/self/exe).
 *
 * This program is also the receiver: started as `join --session ...` it takes the next step of $TEST_STEPS, one letter
 * per start: L the air unit is lost, C crash, R the radio does not start, V no 1080p,
 * P run until the UI's word on pairing, M the air unit was told to go to CH 24, N nothing heard, S run until SIGTERM.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#define _GNU_SOURCE
#undef NDEBUG
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "fpvos_channels.h"
#include "fpvos_session.h"
#include "fpvos_view_internal.h"
#include "tg_fpvos_contract.h"

volatile sig_atomic_t g_stop;
static void on_signal(int s) { (void)s; g_stop = 1; }
const char *fpvos_run_root(void) { return getenv("TG_RUN_ROOT"); }

static void note(char c) {
    char p[200];
    snprintf(p, sizeof p, "%s/events", fpvos_run_root());
    const int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0644);
    assert(fd >= 0 && write(fd, &c, 1) == 1);
    close(fd);
}

static const char *events(void) {
    static char b[200];
    char p[200];
    snprintf(p, sizeof p, "%s/events", fpvos_run_root());
    const int fd = open(p, O_RDONLY);
    const ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    return b;
}

/* the radio: l loaded, s stock again */
int s2_radio_load_volatile(const s2_load_plan *p, const volatile int *stop) { (void)p; (void)stop; note('l'); return 0; }
int s2_radio_stock(int wait) { (void)wait; note('s'); return 0; }

static int receiver(void) {
    const char *steps = getenv("TEST_STEPS"), *e = events();
    size_t n = 0;
    for (; *e; e++) n += *e == 'l';
    const char step = n < strlen(steps) ? steps[n] : 'S';
    note(getenv("TEST_BIND") ? 'b' : getenv("FPVOS_BIND_OVER") ? 'o' : 'j');
    if (step == 'R') return FPVOS_END_RADIO;
    assert(fpvos_radio_load(NULL, &g_stop) == 0);
    if (step == 'C') { signal(SIGSEGV, SIG_DFL); raise(SIGSEGV); }
    char asked[200];
    assert(fpvos_run_file(asked, sizeof asked, TG_FPVOS_PAIR_FILE) == 0);
    while (step == 'P' && access(asked, F_OK) != 0) usleep(1000);
    while (step == 'S' && !g_stop) usleep(1000);
    assert(fpvos_radio_stock() == 0);
    if (step == 'M') {
        char to[200];
        assert(fpvos_run_file(to, sizeof to, TG_FPVOS_CHANNEL_FILE) == 0);
        fpvos_ch_note(to, 24);
        return FPVOS_END_LOST;
    }
    if (step == 'N') return FPVOS_END_NO_AIR_UNIT;
    if (step == 'P') return FPVOS_END_SETTING;
    return step == 'L' ? FPVOS_END_LOST : step == 'V' ? FPVOS_END_NO_MODE : FPVOS_END_STOPPED;
}

static void put(const char *path, const char *text) { /* whole at once, for who looks for it */
    char tmp[220];
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE *f = fopen(tmp, "w");
    assert(f && fputs(text, f) >= 0 && fclose(f) == 0 && rename(tmp, path) == 0);
}

static int has(const char *name) {
    char p[200];
    return fpvos_run_file(p, sizeof p, name) == 0 && access(p, F_OK) == 0;
}

static int locked(void) {
    char p[200];
    return fpvos_run_file(p, sizeof p, TG_FPVOS_LOCK_FILE) == 0 && fpvos_lock_held(p);
}

static int g_pair;
static pid_t start(const char *steps) {
    char p[200];
    snprintf(p, sizeof p, "%s/events", fpvos_run_root());
    unlink(p);
    setenv("TEST_STEPS", steps, 1);
    const pid_t pid = fork();
    if (pid == 0) {
        char *av[] = { (char *)"x", (char *)"session", (char *)"--pair", NULL };
        _exit(cmd_session(g_pair ? 3 : 2, av));
    }
    return pid;
}

static void until(const char *want) {
    for (int i = 0; i < 500 && strcmp(events(), want); i++) usleep(10000);
    if (strcmp(events(), want)) { fprintf(stderr, "events %s, not %s\n", events(), want); abort(); }
}

static int end(pid_t pid) {
    int st;
    assert(waitpid(pid, &st, 0) == pid && WIFEXITED(st));
    return WEXITSTATUS(st);
}

int main(int argc, char **argv) {
    signal(SIGTERM, on_signal);
    if (argc > 1 && !strcmp(argv[1], "join")) {
        assert(!strcmp(argv[2], "--session"));
        if (!strcmp(argv[argc - 1], "--bind")) setenv("TEST_BIND", "1", 1);
        /* 1080p is asked for until the air unit was found not to send it */
        int full = 0, starts = 0;
        for (int i = 3; i < argc; i++) full |= !strcmp(argv[i], "--video=1920x1080@60");
        for (const char *e = events(); *e; e++) starts += *e == 'l';
        const char *none = strchr(getenv("TEST_STEPS"), 'V');
        assert(full == !(none && none - getenv("TEST_STEPS") < starts));
        int there = 0; /* where the last one left the link */
        for (const char *k = getenv("TEST_STEPS"); *k && starts--; k++) there |= *k == 'M';
        char noted[200];
        assert(!strcmp(argv[4], there ? "--channel=24" : "--channel=15"));
        assert(fpvos_run_file(noted, sizeof noted, TG_FPVOS_CHANNEL_FILE) == 0 && fpvos_ch_file(noted) == atoi(argv[4] + 10));
        return receiver();
    }
    char root[] = "/tmp/fpvos_super_XXXXXX", p[200];
    assert(mkdtemp(root));
    setenv("TG_RUN_ROOT", root, 1);
    char data[100];
    snprintf(data, sizeof data, "%s/data", root);
    assert(mkdir(data, 0755) == 0);
    setenv("TG_DATA_DIR", data, 1);

    /* no air unit was ever paired: it pairs, until that is called off; then never again by itself */
    char asked[200];
    assert(fpvos_run_file(asked, sizeof asked, TG_FPVOS_PAIR_FILE) == 0);
    for (int c = '0'; c <= '2'; c += 2) { /* by Bind, or as its time was over: the next receiver is told */
        pid_t p1 = start("PLS");
        until("bl");
        put(asked, c == '0' ? "0" : "2");
        until(c == '0' ? "blsjlsjl" : "blsolsjl");
        kill(p1, SIGTERM);
        assert(end(p1) == 0 && !has(TG_FPVOS_PAIR_FILE));
    }
    char settings[200], pair_file[200];
    snprintf(settings, sizeof settings, "%s/settings", root);
    setenv("FPVOS_SETTINGS", settings, 1);
    put(settings, TG_FPVOS_UI_KEY "=Reception HUD\n"); /* it has no Bind to call that off with */
    pid_t p2 = start("S");
    until("jl");
    kill(p2, SIGTERM);
    assert(end(p2) == 0);
    unlink(settings);
    unsetenv("FPVOS_SETTINGS");
    snprintf(pair_file, sizeof pair_file, "%s/data/pair", root);
    put(pair_file, "ground 01020304\nair 05060708\n");

    pid_t pid = start("LLS"); /* the air unit goes away twice, then the user ends it */
    until("jlsjlsjl");
    assert(locked() && has(TG_FPVOS_RADIO_FILE));
    kill(pid, SIGTERM);
    assert(end(pid) == 0 && !strcmp(events(), "jlsjlsjls"));
    assert(!locked() && !has(TG_FPVOS_RADIO_FILE) && !has("status"));

    put(asked, "1"); /* left by a session that was killed: not meant for this one */
    pid = start("LS");
    until("jlsjl");
    kill(pid, SIGTERM);
    assert(end(pid) == 0);

    pid = start("LVLS"); /* no 1080p: on without asking, also after the next loss */
    until("jlsjlsjlsjl");
    kill(pid, SIGTERM);
    assert(end(pid) == 0 && !strcmp(events(), "jlsjlsjlsjls"));

    pid = start("NMLNNS"); /* the link went to another channel: the next receiver looks there first */
    until("jlsjlsjlsjlsjlsjl");
    kill(pid, SIGTERM);
    assert(end(pid) == 0 && !strcmp(events(), "jlsjlsjlsjlsjlsjls"));
    assert(!has(TG_FPVOS_CHANNEL_FILE));

    pid = start("CCCC"); /* it crashes every time: gives up, and the radio is DJI's again */
    assert(end(pid) == 1 && !strcmp(events(), "jljljljls"));
    assert(!has(TG_FPVOS_RADIO_FILE) && has("status"));

    pid = start("RRRR"); /* never took the radio: nothing to put back */
    assert(end(pid) == 1 && !strcmp(events(), "jjjj"));

    /* pairing until the air unit was heard and lost, then as always; another aircraft chosen ends it */
    char leave[200];
    assert(fpvos_run_file(leave, sizeof leave, TG_FPVOS_LEAVE_FILE) == 0);
    close(open(leave, O_WRONLY | O_CREAT, 0644)); /* an old one does not count */
    snprintf(p, sizeof p, "%s/" TG_FPVOS_CONF_FILE, data);
    FILE *f = fopen(p, "w");
    assert(f && fputs("channel=24\n", f) >= 0 && fclose(f) == 0);
    g_pair = 1;
    pid = start("LS");
    until("blsjl");
    close(open(leave, O_WRONLY | O_CREAT, 0644));
    assert(end(pid) == 0 && !strcmp(events(), "blsjls") && !has(TG_FPVOS_LEAVE_FILE));
    g_pair = 0;

    pid = start("S"); /* the supervisor is killed: the receiver ends by itself, and the lock is held until then */
    until("jl");
    kill(pid, SIGKILL);
    int st;
    assert(waitpid(pid, &st, 0) == pid);
    until("jls");
    for (int i = 0; i < 500 && locked(); i++) usleep(10000);
    assert(!locked() && !has(TG_FPVOS_RADIO_FILE));

    snprintf(p, sizeof p, "rm -rf '%s'", root);
    assert(system(p) == 0);
    printf("fpvos_supervisor_test: OK\n");
    return 0;
}
