/* Speed notes for log.txt: every 10 seconds of play, how evenly pictures reached the screen and
 * where the slowest one spent its time. Also keeps the game off a phone's slowest cores. */
#ifdef __ANDROID__
#define _GNU_SOURCE
#include <sched.h>
#include <sys/resource.h>
#include <unistd.h>
#endif
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "perf.h"

uint64_t perf_now(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}
static uint64_t cpu_now(void) {      /* time this thread really ran */
    struct timespec t;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

#ifdef __ANDROID__
static int core_fast[64];
#endif
/* Call before other threads start: they inherit the choice. If the system refuses, nothing changes. */
void perf_use_fast_cores(void) {
#ifdef __ANDROID__
    long khz[64], slowest = 0; int n = 0, fast = 0;
    for (; n < 64; n++) {
        char p[96]; snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", n);
        FILE *f = fopen(p, "r"); if (!f) break;
        if (fscanf(f, "%ld", &khz[n]) != 1) khz[n] = 0;
        fclose(f);
        if (!n || khz[n] < slowest) slowest = khz[n];
    }
    cpu_set_t set; CPU_ZERO(&set);
    for (int i = 0; i < n; i++) if (khz[i] > slowest) { CPU_SET(i, &set); core_fast[i] = 1; fast++; }
    int kept = fast >= 3 && sched_setaffinity(0, sizeof set, &set) == 0;
    int ahead = setpriority(PRIO_PROCESS, (id_t)gettid(), -8) == 0;
    fprintf(stderr, "[speed] cores: %d, %d of them fast; %s%s\n", n, fast, kept ? "using only those" : "using all", ahead ? ", higher priority" : "");
#endif
}

static struct {
    uint64_t start, last, last_cpu, part[PERF_PARTS], sum[PERF_PARTS], lost;
    uint64_t worst, worst_part[PERF_PARTS], worst_cpu, total;
    uint32_t shown, over[3], pauses, draws, textures, slow_core;
} s;
uint32_t perf_draws, perf_textures;
uint64_t perf_show_total;

void perf_add(int part, uint64_t since) { s.part[part] += perf_now() - since; }
void perf_missed(uint64_t fields) { s.lost += fields; }
void perf_pause(void) { s.last = 0; memset(s.part, 0, sizeof s.part); }   /* a menu was open: don't count it */

void perf_shown(int w, int h) {      /* a picture has just gone to the screen */
    uint64_t now = perf_now(), cpu = cpu_now();
    perf_show_total++;
    if (!s.start) s.start = now;
    if (s.last) {
        uint64_t d = now - s.last;
        if (d > 500000000ull) s.pauses++;                    /* loading, or the app was away */
        else {
            s.shown++; s.total += d;
            if (d > 20000000ull) s.over[0]++;
            if (d > 37000000ull) s.over[1]++;
            if (d > 55000000ull) s.over[2]++;
            for (int i = 0; i < PERF_PARTS; i++) s.sum[i] += s.part[i];
            if (d > s.worst) { s.worst = d; s.worst_cpu = cpu - s.last_cpu; memcpy(s.worst_part, s.part, sizeof s.part); }
        }
    }
#ifdef __ANDROID__
    { int c = sched_getcpu(); if (c >= 0 && c < 64 && !core_fast[c]) s.slow_core++; }
#endif
    s.last = now; s.last_cpu = cpu; memset(s.part, 0, sizeof s.part);
    if (now - s.start < 10000000000ull) return;
    if (s.shown) {
        double n = s.shown * 1e6;
        fprintf(stderr, "[speed] %dx%d: %u pictures, %.1f a second; over 20/37/55 ms: %u/%u/%u; refreshes missed %llu; loads or pauses %u; on a slow core %u; "
                "average game %.1f, draw %.1f (textures %.1f), show %.1f (handover %.1f), sound wait %.2f ms, %u draws, %u textures; "
                "longest %.0f ms: running %.0f, idle %.1f, draw %.1f (textures %.1f), show %.1f, sound wait %.1f\n",
                w, h, s.shown, s.shown * 1e9 / (double)s.total, s.over[0], s.over[1], s.over[2], (unsigned long long)s.lost, s.pauses, s.slow_core,
                ((double)s.total - (double)(s.sum[PERF_IDLE] + s.sum[PERF_DRAW] + s.sum[PERF_SHOW] + s.sum[PERF_SOUND])) / n,   /* the game's own work: neither waiting for its timer or the screen, nor drawing */
                s.sum[PERF_DRAW] / n, s.sum[PERF_TEXTURE] / n, s.sum[PERF_SHOW] / n, s.sum[PERF_SWAP] / n, s.sum[PERF_SOUND] / n, perf_draws / s.shown, perf_textures / s.shown,
                s.worst / 1e6, s.worst_cpu / 1e6, s.worst_part[PERF_IDLE] / 1e6, s.worst_part[PERF_DRAW] / 1e6, s.worst_part[PERF_TEXTURE] / 1e6, s.worst_part[PERF_SHOW] / 1e6, s.worst_part[PERF_SOUND] / 1e6);
    }
    uint64_t last = s.last, lc = s.last_cpu; memset(&s, 0, sizeof s); s.start = now; s.last = last; s.last_cpu = lc;
    perf_draws = perf_textures = 0;
}
