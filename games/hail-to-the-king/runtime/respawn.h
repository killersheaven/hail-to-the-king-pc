/* Optional cap on the game's endless enemy waves (respawn.c). */
#ifndef RESPAWN_H
#define RESPAWN_H
#include <stddef.h>
#include <stdint.h>
extern int respawn_limit;                       /* 0 (default): the original game; 1: endless enemy waves get a total */
int respawn_patch(uint8_t *p, size_t len);      /* call on each disc read once it is in RAM; how many places changed */
#endif
