#pragma once
#include "maple.h"
/* The completed chord opens once. Hysteresis keeps a half-released trigger from
 * leaking Start or reopening the menu. Ordinary partial input is untouched. */
enum { OVERLAY_TRIGGER_ON = 192, OVERLAY_TRIGGER_OFF = 64 };
typedef struct { int latched; } overlay_chord_t;
static inline int overlay_chord_step(overlay_chord_t *c, maple_pad_t *p) {
    int open = !c->latched && p->ltrig >= OVERLAY_TRIGGER_ON &&
        p->rtrig >= OVERLAY_TRIGGER_ON && (p->buttons & MAPLE_START);
    if (open) c->latched = 1;
    if (c->latched) {
        if (p->ltrig <= OVERLAY_TRIGGER_OFF && p->rtrig <= OVERLAY_TRIGGER_OFF &&
            !(p->buttons & MAPLE_START)) c->latched = 0;
        p->buttons &= ~MAPLE_START; p->ltrig = p->rtrig = 0;
    }
    return open;
}

/* Host exit keys are consumed in the menu until KEYUP. Repeats never
 * become an exit request, and a new Back after release still works. */
static inline int overlay_exit_event(unsigned *held, unsigned bit, int down, int repeat, int modal) {
    if (!bit) return 0;
    if (!down) { *held &= ~bit; return 0; }
    if (repeat || (*held & bit)) return 0;
    if (modal) *held |= bit;
    return 1;
}
static inline int overlay_touch_fallback(int configured, int has_pad, int phone) {
    /* TOUCH_OFF=0, TOUCH_AUTO=2; saved preference is not modified. */
    return phone && !has_pad && configured == 0 ? 2 : configured;
}
