/* Optional cap on the game's endless enemy waves (respawn = limited in settings.ini,
 * off by default; GitHub issue 8).
 *
 * The room scripts are Java bytecode in LEVELA.JDC / LEVELB.JDC. Their SpawnCommander class
 * runs up to six waves a room: slots 0-2 are items, 3-5 enemies. A wave has a most-alive-at-once
 * number and, only if the room's script sets one, a total. Waves without a total refill for as
 * long as the player stays, which is how the forest paths were designed (TECHNICAL_NOTES.md,
 * section 16).
 *
 * The per-frame method has a stretch of leftover debug code that does nothing. This rewrites
 * that stretch, in the copy the game has just read into RAM, as:
 *     if (alive >= most at once) skip;                                  (as before)
 *     if (the wave has a total) { if (spawned >= total) skip; }         (as before)
 *     else if (enemy slot && the wave has a spawn interval &&
 *              spawned in this wave >= 2 * most at once) skip;          (new)
 * The interval test leaves the one endless boss-fight wave alone (its interval is 0). The
 * "spawned in this wave" count is the game's own and is stored with the room, so nothing new
 * goes into a save, and turning the option off brings the original behaviour straight back.
 *
 * The block is recognised by a hash, so no game code is in this file, and anything that
 * doesn't match exactly is left as it is. */
#include "respawn.h"
#include <string.h>

int respawn_limit;

enum { BLOCK = 85, PROBE = 31 };        /* the block's size; where the probe bytes are in it */
#define BLOCK_HASH 0x67F795D0u          /* FNV-1a; the same in both level files (USA disc) */

/* Written at PROBE. Branches are relative to their own opcode. Static fields are numbers in
 * the class's constant pool: 0x36 most at once (already in local 3 here), 0x42 spawned in
 * this room, 0x45 total, 0x51 interval, 0x6F spawned in this wave.
 * Locals: 0 = slot, 1 = the wave's flags, 2 = alive, 3 = most at once. */
static const uint8_t code[BLOCK - PROBE] = {
    0x1C, 0x1D, 0xA2, 0x00, 0xDA,                       /* alive >= most at once: next slot */
    /* +5, also reached from the branch at the start of the block */
    0x1B, 0x11, 0x04, 0x00, 0x7E, 0x99, 0x00, 0x13,     /* no total (flag 0x400)? go to +29 */
    0xB2, 0x00, 0x42, 0x1A, 0x2E, 0xB2, 0x00, 0x45, 0x1A, 0x2E,
    0xA2, 0x00, 0xC5,                                   /* spawned in this room >= total: next slot */
    0xA7, 0x00, 0x1C,                                   /* carry on with the original code */
    /* +29 */
    0x1A, 0x10, 0x03, 0xA1, 0x00, 0x16,                 /* slot < 3 (items): carry on */
    0xB2, 0x00, 0x51, 0x1A, 0x2E, 0x99, 0x00, 0x0E,     /* no interval: carry on */
    0xB2, 0x00, 0x6F, 0x1A, 0x2E, 0x1D, 0x05, 0x68,
    0xA2, 0x00, 0xA9,                                   /* spawned in this wave >= 2 * most at once: next slot */
};

int respawn_patch(uint8_t *p, size_t len) {
    static const uint8_t probe[5] = { 0x1C, 0x1D, 0xA1, 0x00, 0x10 };
    int n = 0;
    if (!respawn_limit || len < BLOCK) return 0;
    for (size_t i = 0; i + BLOCK <= len; i++) {
        const uint8_t *q = memchr(p + i + PROBE, probe[0], len - BLOCK - i + 1);
        if (!q) break;
        i = (size_t)(q - p) - PROBE;
        if (memcmp(q, probe, sizeof probe)) continue;
        uint32_t h = 0x811C9DC5u;
        for (int k = 0; k < BLOCK; k++) h = (h ^ p[i + k]) * 0x01000193u;
        if (h != BLOCK_HASH) continue;
        p[i + 2] = 0x24;                                /* "no most-at-once set" now lands on +5 */
        memcpy(p + i + PROBE, code, sizeof code);
        n++;
    }
    return n;
}
