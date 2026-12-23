/* The two "save anywhere" cheats (saveany.c). */
#ifndef SAVEANY_H
#define SAVEANY_H
#include <stddef.h>
#include <stdint.h>
enum { SAVE_AT_CHESTS, SAVE_ANYWHERE_TAPE, SAVE_ANYWHERE_FREE };
extern int save_anywhere;                       /* SAVE_AT_CHESTS (default): the original game */
int saveany_patch(uint8_t *p, size_t len);      /* call on each disc read once it is in RAM; how many places changed */
#endif
