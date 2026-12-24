/* Save anywhere (cheat_save_anywhere_tape / cheat_save_anywhere_free in settings.ini, both off
 * by default).
 *
 * The inventory's SAVE button is there all the time, but the game's scripts (Java bytecode in
 * LEVELA.JDC / LEVELB.JDC) grey it out unless Ash is at a chest and has a save tape (object 112),
 * which a save uses up. The save screen itself doesn't care where Ash is. So, in the copy of the
 * scripts the game has just read into RAM:
 *   with a tape: the button no longer asks for a chest. The tape has to be on Ash; one lying in
 *                the chest still counts only at a chest.
 *   free:        the button asks for nothing, and no tape is taken (or given back if a save fails).
 *
 * A save keeps the room and the way Ash came into it, so loading puts him back at that entrance;
 * only the game's own chest rooms put him at the chest.
 *
 * Leaving the save screen normally opens the chest page, as a save was only possible at a chest. With
 * either cheat it goes back to the INV page instead, so saving isn't a way to reach the chest from
 * anywhere; at a chest, the CHEST tab is still there to pick.
 *
 * Each method is recognised by its size and a hash, so no game code is in this file, and anything
 * that doesn't match exactly is left as it is. */
#include "saveany.h"
#include <string.h>

int save_anywhere;

int saveany_read_context(uint8_t *b, uint32_t first, uint32_t count, int (*read_sector)(uint32_t, uint8_t *)) {
    if (!b || !read_sector || !count || (size_t)count > SIZE_MAX / 2048 - 2 || first > UINT32_MAX - count) return 0;
    if (first) {
        if (!read_sector(first - 1, b)) return 0;
    } else memset(b, 0, 2048);
    for (uint32_t k = 0; k < count; k++)
        if (!read_sector(first + k, b + ((size_t)k + 1) * 2048)) return 0;
    return read_sector(first + count, b + ((size_t)count + 1) * 2048) != 0;
}

#define MAXEDIT 5

typedef struct { uint16_t at; uint8_t n, free_only, b[20]; } edit;
static const struct { uint16_t size; uint32_t hash; uint8_t first[4]; edit e[MAXEDIT]; } method[] = {
    /* InterfaceInventory.setMode: "at a chest?" goes on to the next test either way */
    { 451, 0xBA7E389Cu, { 0x1B, 0x05, 0x7E, 0x99 }, { { 111, 2, 0, { 0x00, 0x03 } } } },
    /* InterfaceInventory.hasSaveTape. Tape: look in the chest only when at one (static field 0xBE), in
     * place of a look in a place tapes are never taken from. Free: always yes. */
    { 64, 0xF3641483u, { 0xB2, 0x01, 0x20, 0x4C }, {
        { 34, 9, 0, { 0xB2, 0x00, 0xBE, 0x99, 0x00, 0x17, 0xA7, 0x00, 0x07 } },
        { 0, 2, 1, { 0x04, 0xAC } } } },
    /* MenSaveLoad.itemUse: skip taking the tape, for a new save and for one that replaces another */
    { 798, 0x28939041u, { 0xB8, 0x00, 0xBE, 0x04 }, {
        { 208, 3, 1, { 0xA7, 0x00, 0x64 } }, { 620, 3, 1, { 0xA7, 0x00, 0x64 } },
        /* and leave for the INV tab and page: tab 0 (not 4), mode 44 (not 13) */
        { 535, 1, 0, { 0x03 } }, { 557, 1, 0, { 0x03 } }, { 572, 1, 0, { 0x2C } } } },
    /* MenSaveLoad.sysCancel: the same way out */
    { 194, 0x38E5DD40u, { 0x04, 0xB3, 0x01, 0x44 }, {
        { 139, 1, 0, { 0x03 } }, { 161, 1, 0, { 0x03 } }, { 176, 1, 0, { 0x2C } } } },
    /* MenSaveLoad.setMode, screen closed: give the tabs the focus with INV as the tab to pick, in place
     * of the chest page */
    { 493, 0xDB5BB03Du, { 0x12, 0x7A, 0x1B, 0xB8 }, {
        { 272, 17, 0, { 0x03, 0xB3, 0x01, 0x4A, 0xB2, 0x01, 0x4E, 0xB4, 0x00, 0xDA, 0xB8, 0x00, 0xDD,
                        0x00, 0x00, 0x00, 0x00 } } } },
    /* MenSaveLoad.saveGameError: skip giving it back */
    { 143, 0x083EDC99u, { 0x12, 0xFD, 0xB8, 0x00 }, { { 8, 3, 1, { 0xA7, 0x00, 0x57 } } } },
};

int saveany_patch(uint8_t *p, size_t len) {
    int done = 0;
    if (save_anywhere != SAVE_ANYWHERE_TAPE && save_anywhere != SAVE_ANYWHERE_FREE) return 0;
    for (size_t m = 0; m < sizeof method / sizeof *method; m++) {
        const size_t size = method[m].size;
        if (len < size) continue;
        for (uint8_t *q = p, *last = p + len - size; q <= last; q++) {
            q = memchr(q, method[m].first[0], (size_t)(last - q) + 1);
            if (!q) break;
            if (memcmp(q, method[m].first, sizeof method[m].first)) continue;
            uint32_t h = 0x811C9DC5u;
            for (size_t k = 0; k < size; k++) h = (h ^ q[k]) * 0x01000193u;
            if (h != method[m].hash) continue;
            for (int i = 0; i < MAXEDIT; i++) {
                const edit *e = &method[m].e[i];
                if (!e->n || (e->free_only && save_anywhere != SAVE_ANYWHERE_FREE)) continue;
                memcpy(q + e->at, e->b, e->n); done++;
            }
        }
    }
    return done;
}
