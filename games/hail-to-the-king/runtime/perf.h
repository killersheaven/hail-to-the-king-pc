#pragma once
#include <stdint.h>
/* Speed notes for log.txt (perf.c). Game thread only, apart from perf_now. */
enum { PERF_DRAW, PERF_TEXTURE, PERF_SHOW, PERF_SOUND, PERF_PARTS };
extern uint32_t perf_draws, perf_textures;
uint64_t perf_now(void);
void perf_use_fast_cores(void);
void perf_add(int part, uint64_t since);
void perf_missed(uint64_t fields);
void perf_pause(void);
void perf_shown(int w, int h);
