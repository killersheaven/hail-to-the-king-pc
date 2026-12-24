/* The two "save anywhere" cheats (saveany.c). */
#ifndef SAVEANY_H
#define SAVEANY_H
#include <stddef.h>
#include <stdint.h>
enum { SAVE_AT_CHESTS, SAVE_ANYWHERE_TAPE, SAVE_ANYWHERE_FREE };
extern int save_anywhere;                       /* SAVE_AT_CHESTS (default): the original game */
/* Read optional patch context; returns 0 on any failed read. Caller must not copy the buffer back on failure. */
int saveany_read_context(uint8_t *b, uint32_t first, uint32_t count, int (*read_sector)(uint32_t, uint8_t *));
int saveany_patch(uint8_t *p, size_t len);      /* call on each disc read once it is in RAM; how many places changed */
#endif
