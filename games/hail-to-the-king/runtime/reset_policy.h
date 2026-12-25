#pragma once
#include <stdint.h>
/* The host-only reset button never writes the card. If a synchronous write was
 * observed recently, refuse until the player resumes and waits in the game. */
typedef struct { uint64_t last; int active, seen; } reset_save_guard_t;
#define RESET_SAVE_QUIET_NS 2000000000ull
static inline void reset_save_begin(reset_save_guard_t *g) { g->active=1; }
static inline void reset_save_end(reset_save_guard_t *g,uint64_t now) { g->last=now;g->seen=1;g->active=0; }
static inline int reset_save_allowed(const reset_save_guard_t *g,uint64_t now) {
    return !g->active&&(!g->seen||(now>=g->last&&now-g->last>=RESET_SAVE_QUIET_NS));
}
