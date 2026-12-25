/* On-screen touch controls (see touch.h).
 *
 * Laid out like the Dreamcast controller, in units of s = the window's shorter side:
 *   analog stick upper left; a finger that lands on it moves the stick until lifted
 *   d-pad        below the stick; a finger that lands on it keeps steering it until
 *                lifted, even if it slides off (8 directions, small dead zone)
 *   A B X Y      right, as a diamond in the Dreamcast pad's positions
 *                (bottom = A, right = B, left = X, top = Y); a finger presses whichever
 *                button it is nearest to, and sliding across them works
 *   L / R        the top corners (the analog triggers, fully pressed)
 *   Start        bottom centre, as on the pad
 * These are the standard places; the player can move and resize each control (touch_edit).
 * On a wide screen with the 4:3 picture, most of this sits in the black side bars.
 * The game shows the Dreamcast pad's labels and colours (touch_set_style can draw the others).
 *
 * The overlay is drawn here on the CPU (antialiased shapes, Courier Prime labels from
 * hdfont.c) into a premultiplied RGBA image at up to half the window size, only when
 * something changes; render_gl_overlay() blends it over the picture.
 */
#include "touch.h"
#include "maple.h"
#include <math.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned char *hdfont_glyph(int codepoint, float px, int *w, int *h, int *xoff, int *yoff);
float hdfont_advance(int codepoint, float px);

enum { MAXF = 10 };
static struct { int used; int64_t id; float x, y; int on; } fing[MAXF];   /* on: 1 d-pad, 2 stick, 3 a control or button of the editor */
static int editing, mode = TOUCH_AUTO, style, shown, win_w = 1280, win_h = 720;

void touch_set_mode(int m) {
    /* OFF ignores release events, so discard contacts before hiding and before
     * re-enabling. Never resurrect a press from a previous overlay session. */
    if (mode != m && (mode == TOUCH_OFF || m == TOUCH_OFF)) memset(fing, 0, sizeof fing);
    mode = m;
}
void touch_set_style(int s) { style = s & 3; }
void touch_set_size(int w, int h) { if (w > 0 && h > 0) { win_w = w; win_h = h; } }
void touch_shown_at_start(int on) { shown = on; }
int touch_visible(void) { return editing || mode == TOUCH_ON || (mode == TOUCH_AUTO && shown); }
void touch_physical_input(void) {
    if (mode != TOUCH_AUTO || !shown) return;
    for (int i = 0; i < MAXF; i++) if (fing[i].used) return;   /* not while a finger is down */
    shown = 0;
}

/* ---- layout ---- */
enum { P_STICK, P_DPAD, P_A, P_B, P_X, P_Y, P_L, P_R, P_START, NPARTS };
static const char *part_name[NPARTS] = { "stick", "dpad", "a", "b", "x", "y", "l", "r", "start" };
typedef struct { int side; float x; int bottom; float y, size; } spot;   /* side: 0 left, 1 centre, 2 right */
static const spot standard[NPARTS] = {
    { 0, 0.215f, 1, 0.62f, 1 }, { 0, 0.255f, 1, 0.19f, 1 },
    { 2, 0.225f, 1, 0.295f, 1 }, { 2, 0.100f, 1, 0.42f, 1 }, { 2, 0.350f, 1, 0.42f, 1 }, { 2, 0.225f, 1, 0.545f, 1 },
    { 0, 0.160f, 0, 0.095f, 1 }, { 2, 0.160f, 0, 0.095f, 1 }, { 1, 0, 1, 0.0725f, 1 } };
static const float half_size[NPARTS][2] = { { 0.15f, 0.15f }, { 0.14f, 0.14f }, { 0.078f, 0.078f }, { 0.078f, 0.078f },
    { 0.078f, 0.078f }, { 0.078f, 0.078f }, { 0.12f, 0.065f }, { 0.12f, 0.065f }, { 0.095f, 0.0425f } };
#define SMALLEST 0.6f
#define LARGEST 2.0f
#define OPACITY 0.7f
static spot plan[NPARTS]; static float opacity = OPACITY; static int have_plan;
static uint32_t changes;                              /* counts layout changes, so the overlay is drawn again */
void touch_layout_reset(void) { memcpy(plan, standard, sizeof plan); opacity = OPACITY; have_plan = 1; changes++; }
static float limit(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a control in pixels: its middle, and half its width and height */
typedef struct { float x, y, w, h; } place;
static place where(int i) {
    if (!have_plan) touch_layout_reset();
    float W = (float)win_w, H = (float)win_h, s = W < H ? W : H; const spot *p = &plan[i];
    place o = { p->side == 0 ? p->x * s : p->side == 1 ? W / 2 + p->x * s : W - p->x * s, p->bottom ? H - p->y * s : p->y * s,
                half_size[i][0] * p->size * s, half_size[i][1] * p->size * s };
    /* all of it on the screen, whatever screen it was made for */
    o.x = o.w * 2 > W ? W / 2 : limit(o.x, o.w, W - o.w);
    o.y = o.h * 2 > H ? H / 2 : limit(o.y, o.h, H - o.h);
    return o;
}
static void put(int i, float x, float y) {            /* pixels -> from the nearest side */
    float W = (float)win_w, H = (float)win_h, s = W < H ? W : H; spot *p = &plan[i];
    p->side = fabsf(x - W / 2) < 0.12f * s ? 1 : x > W / 2 ? 2 : 0;
    p->x = (p->side == 0 ? x : p->side == 1 ? x - W / 2 : W - x) / s;
    p->bottom = y > H / 2; p->y = (p->bottom ? H - y : y) / s;
    changes++;
}
/* Parse complete whitespace-delimited tokens, not partial scanf conversions.
 * Reject non-finite/overflowing numbers before clamping or touching the active layout. */
static const char *layout_space(const char *p) {
    while (*p && isspace((unsigned char)*p)) p++;
    return p;
}
static int layout_word(const char **input, char *word, size_t size) {
    const char *p = layout_space(*input), *start = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    size_t len = (size_t)(p - start);
    if (!len || len >= size) return 0;
    memcpy(word, start, len); word[len] = 0; *input = p; return 1;
}
static int layout_number(const char **input, float *value) {
    const char *p = layout_space(*input);
    char *end;
    errno = 0;
    float f = strtof(p, &end);
    if (end == p || errno == ERANGE || !isfinite(f) || (*end && !isspace((unsigned char)*end))) return 0;
    *input = end; *value = f; return 1;
}
int touch_layout_set(const char *key, const char *value) {
    if (!key || !value || strncmp(key, "touch_", 6)) return 0;
    float x, y, z; char h[8], v[8]; const char *p = value;
    if (!strcmp(key + 6, "opacity")) {
        if (!layout_number(&p, &x) || *layout_space(p)) return 0;
        if (!have_plan) touch_layout_reset();
        opacity = limit(x, 0.2f, 1); changes++; return 1;
    }
    for (int i = 0; i < NPARTS; i++) if (!strcmp(key + 6, part_name[i])) {
        if (!layout_word(&p, h, sizeof h) || !layout_number(&p, &x) ||
            !layout_word(&p, v, sizeof v) || !layout_number(&p, &y) ||
            !layout_number(&p, &z) || *layout_space(p)) return 0;
        int side = !strcmp(h, "left") ? 0 : !strcmp(h, "centre") ? 1 : !strcmp(h, "right") ? 2 : -1, bottom = !strcmp(v, "bottom");
        if (side < 0 || (!bottom && strcmp(v, "top")) || fabsf(x) > 4 || fabsf(y) > 4 || z <= 0) return 0;
        if (!have_plan) touch_layout_reset();
        spot pos = { side, x, bottom, y, limit(z, SMALLEST, LARGEST) }; plan[i] = pos; changes++; return 1;
    }
    return 0;
}
/* Preserve normal editor tenths in the existing format; retain more precise
 * user-entered finite values instead of silently rounding to the nearest tenth. */
static void layout_scalar(float f, char *out, size_t n) {
    if (f == roundf(f * 10) / 10) snprintf(out, n, "%.1f", f);
    else snprintf(out, n, "%.9g", f);
}
int touch_layout_line(int want, char *out, size_t n) {
    static const char *sides[3] = { "left", "centre", "right" };
    if (!out || !n || want < 0) return 0;
    out[0] = 0;
    if (!have_plan) touch_layout_reset();
    char scalar[32];
    int written;
    if (opacity != OPACITY && want-- == 0) {
        layout_scalar(opacity, scalar, sizeof scalar);
        written = snprintf(out, n, "touch_opacity = %s", scalar);
        if (written < 0 || (size_t)written >= n) { out[0] = 0; return 0; }
        return 1;
    }
    for (int i = 0; i < NPARTS; i++) {
        const spot *p = &plan[i], *d = &standard[i];
        if (p->side == d->side && p->x == d->x && p->bottom == d->bottom && p->y == d->y && p->size == d->size) continue;
        if (want-- == 0) {
            layout_scalar(p->size, scalar, sizeof scalar);
            written = snprintf(out, n, "touch_%s = %s %.4f %s %.4f %s", part_name[i], sides[p->side], p->x, p->bottom ? "bottom" : "top", p->y, scalar);
            if (written < 0 || (size_t)written >= n) { out[0] = 0; return 0; }
            return 1;
        }
    }
    return 0;
}
typedef struct { float dx, dy, dr;            /* d-pad centre and radius */
                 float ax, ay, ar; } layout;  /* analog stick centre and radius */
static layout lay(void) {
    place a = where(P_STICK), d = where(P_DPAD);
    layout L = { d.x, d.y, d.w, a.x, a.y, a.w };
    return L;
}
static const uint16_t face_bit[4] = { MAPLE_A, MAPLE_B, MAPLE_X, MAPLE_Y };

static uint16_t dpad_dir(const layout *L, float x, float y) {
    float dx = x - L->dx, dy = y - L->dy, d = sqrtf(dx * dx + dy * dy);
    if (d < 0.22f * L->dr) return 0;                  /* dead zone */
    uint16_t b = 0; const float k = 0.3827f;          /* sin 22.5 deg: 8 equal sectors */
    if (dx >  k * d) b |= MAPLE_RIGHT;
    if (dx < -k * d) b |= MAPLE_LEFT;
    if (dy >  k * d) b |= MAPLE_DOWN;
    if (dy < -k * d) b |= MAPLE_UP;
    return b;
}
/* how far (x, y) is from the middle of a control: 1 at its edge */
static float reach(int i, float x, float y) {
    place p = where(i); float dx = fabsf(x - p.x) / p.w, dy = fabsf(y - p.y) / p.h;
    return i < P_L ? sqrtf(dx * dx + dy * dy) : dx > dy ? dx : dy;
}
/* the buttons the fingers hold; bit 12 = L, bit 13 = R in the returned mask for drawing */
static uint32_t pressed(void) {
    static const uint32_t bit[NPARTS] = { 0, 0, MAPLE_A, MAPLE_B, MAPLE_X, MAPLE_Y, 1u << 12, 1u << 13, MAPLE_START };
    if (!touch_visible() || editing) return 0;
    layout L = lay(); uint32_t b = 0;
    for (int i = 0; i < MAXF; i++) {
        if (!fing[i].used) continue;
        float x = fing[i].x * win_w, y = fing[i].y * win_h, best = 1.3f; int hit = -1;
        if (fing[i].on == 1) { b |= dpad_dir(&L, x, y); continue; }
        if (fing[i].on == 2) continue;                /* the stick: touch_stick() */
        for (int k = P_A; k < NPARTS; k++) { float d = reach(k, x, y); if (d < best) { best = d; hit = k; } }
        if (hit >= 0) b |= bit[hit];
    }
    return b;
}

/* ---- the editor: drag a control to move it, tap it to choose it; its own buttons in the middle ---- */
enum { E_SMALLER, E_BIGGER, E_FAINTER, E_CLEARER, E_RESET, E_DONE, NTOOLS };
static const char *tool_text[NTOOLS] = { "SMALLER", "BIGGER", "FAINTER", "CLEARER", "RESET", "DONE" };
static int chosen = P_A, held = -1, tool = -1; static float grab_x, grab_y;   /* held: the control being dragged */
static place tool_place(int i) {
    float s = win_w < win_h ? (float)win_w : (float)win_h;
    place p = { win_w / 2.0f + (i % 2 ? 0.19f : -0.19f) * s, win_h / 2.0f + (i / 2 * 0.13f - 0.09f) * s, 0.18f * s, 0.055f * s };
    return p;
}
void touch_edit(int on) {
    if (!have_plan) touch_layout_reset();
    editing = on; chosen = P_A; held = tool = -1; changes++;
    memset(fing, 0, sizeof fing);
}
int touch_editing(void) { return editing; }
static void edit_down(float x, float y) {
    held = tool = -1;
    for (int i = 0; i < NTOOLS; i++) { place p = tool_place(i); if (fabsf(x - p.x) <= p.w && fabsf(y - p.y) <= p.h) tool = i; }
    if (tool < 0) {
        float best = 1.25f;
        for (int i = 0; i < NPARTS; i++) { float d = reach(i, x, y); if (d < best) { best = d; held = i; } }
        if (held >= 0) { place p = where(held); chosen = held; grab_x = p.x - x; grab_y = p.y - y; }
    }
    float *z = &plan[chosen].size;
    if (tool == E_SMALLER || tool == E_BIGGER) *z = limit(roundf(*z * 10 + (tool == E_BIGGER ? 1 : -1)) / 10, SMALLEST, LARGEST);
    if (tool == E_FAINTER || tool == E_CLEARER) opacity = limit(roundf(opacity * 10 + (tool == E_CLEARER ? 1 : -1)) / 10, 0.2f, 1);
    if (tool == E_RESET) touch_layout_reset();
    changes++;
}
static void edit_move(float x, float y) {
    if (held < 0) return;
    float s = win_w < win_h ? (float)win_w : (float)win_h, cx = win_w / 2.0f, cy = win_h / 2.0f;
    place p = where(held);
    x = limit(x + grab_x, p.w, win_w - p.w); y = limit(y + grab_y, p.h, win_h - p.h);
    /* not under the editor's buttons, where it couldn't be picked up again */
    if (fabsf(x - cx) < 0.38f * s && y > cy - 0.25f * s && y < cy + 0.24f * s) y = y < cy ? cy - 0.25f * s : cy + 0.24f * s;
    put(held, x, y);
}
static void edit_finger(int64_t id, int down, float x, float y) {   /* one finger at a time */
    int one = fing[0].used && fing[0].id == id;
    if (!down) {
        if (!one) return;
        fing[0].used = 0; held = -1; changes++;
        if (tool == E_DONE) touch_edit(0);
        tool = -1;
    } else if (one) edit_move(x * win_w, y * win_h);
    else if (!fing[0].used) { fing[0].used = 1; fing[0].id = id; fing[0].on = 3; edit_down(x * win_w, y * win_h); }
}
void touch_finger(int64_t id, int down, float x, float y) {
    if (editing) { edit_finger(id, down, x, y); return; }
    if (mode == TOUCH_OFF) return;
    int slot = -1, freeslot = -1;
    for (int i = 0; i < MAXF; i++) { if (fing[i].used && fing[i].id == id) slot = i; if (!fing[i].used && freeslot < 0) freeslot = i; }
    if (!down) { if (slot >= 0) fing[slot].used = 0; return; }
    if (slot < 0) {                                   /* a new finger */
        if (freeslot < 0) return;
        slot = freeslot; fing[slot].used = 1; fing[slot].id = id;
        float px = x * win_w, py = y * win_h, ds = reach(P_STICK, px, py), dd = reach(P_DPAD, px, py), other = 1;
        for (int k = P_A; k < NPARTS; k++) { float d = reach(k, px, py); if (d < other) other = d; }
        fing[slot].on = 0;
        /* a little past the edge still counts, unless the finger is on another control */
        if (ds <= 1.4f && ds <= dd && (ds <= other || other >= 1)) fing[slot].on = 2;
        else if (dd <= 1.4f && (dd <= other || other >= 1)) fing[slot].on = 1;
        shown = 1;
    }
    fing[slot].x = x; fing[slot].y = y;
}
/* the analog stick: 1 and the axes (0..255, 128 = centre) while a finger holds it */
static int stick(float *ox, float *oy) {
    if (!touch_visible() || editing) return 0;
    layout L = lay();
    for (int i = 0; i < MAXF; i++) if (fing[i].used && fing[i].on == 2) {
        float x = (fing[i].x * win_w - L.ax) / L.ar, y = (fing[i].y * win_h - L.ay) / L.ar, d = sqrtf(x * x + y * y);
        if (d > 1) { x /= d; y /= d; }
        *ox = x; *oy = y; return 1;
    }
    return 0;
}
int touch_stick(uint8_t *jx, uint8_t *jy) {
    float x, y; if (!stick(&x, &y)) return 0;
    int ix = (int)lroundf(128 + x * 127), iy = (int)lroundf(128 + y * 127);
    *jx = (uint8_t)(ix < 0 ? 0 : ix > 255 ? 255 : ix); *jy = (uint8_t)(iy < 0 ? 0 : iy > 255 ? 255 : iy);
    return 1;
}
uint16_t touch_buttons(uint8_t *ltrig, uint8_t *rtrig) {
    uint32_t b = pressed();
    if (b & 1u << 12) *ltrig = 255;
    if (b & 1u << 13) *rtrig = 255;
    return (uint16_t)(b & 0x0FFF);
}

/* ---- drawing ---- */
static uint8_t *img; static int iw, ih, isc;
static uint32_t last_key[7]; static int have_img;

static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void blend(int x, int y, float r, float g, float b, float a) {   /* premultiplied "over" */
    if (x < 0 || y < 0 || x >= iw || y >= ih || a <= 0) return;
    uint8_t *p = img + ((size_t)y * iw + x) * 4; float ia = 1 - a;
    p[0] = (uint8_t)(r * a * 255 + p[0] * ia + 0.5f);
    p[1] = (uint8_t)(g * a * 255 + p[1] * ia + 0.5f);
    p[2] = (uint8_t)(b * a * 255 + p[2] * ia + 0.5f);
    p[3] = (uint8_t)(a * 255 + p[3] * ia + 0.5f);
}
typedef struct { float r, g, b, a; } col;
static col rgb(uint32_t c, float a) { col o = { (c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, a }; return o; }
/* signed distance shapes, in image pixels; fill colour inside, ring of width rw at the edge */
static float sd_box(float x, float y, float cx, float cy, float hw, float hh, float rad) {
    float qx = fabsf(x - cx) - hw + rad, qy = fabsf(y - cy) - hh + rad;
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    return sqrtf(ox * ox + oy * oy) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - rad;
}
static void shape(float cx, float cy, float hw, float hh, float rad, col fill, col ring, float rw) {
    int x0 = (int)(cx - hw - 2), x1 = (int)(cx + hw + 2), y0 = (int)(cy - hh - 2), y1 = (int)(cy + hh + 2);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float d = sd_box(x + 0.5f, y + 0.5f, cx, cy, hw, hh, rad);
        float in = clamp01(0.5f - d);
        if (in <= 0) continue;
        float r = clamp01(0.5f - fabsf(d + rw / 2) + rw / 2);   /* the band -rw..0 */
        blend(x, y, fill.r, fill.g, fill.b, fill.a * in);
        blend(x, y, ring.r, ring.g, ring.b, ring.a * r * in);
    }
}
static void disc(float cx, float cy, float r, col fill, col ring, float rw) { shape(cx, cy, r, r, r, fill, ring, rw); }
/* a filled triangle pointing from its centre (cx, cy) in direction (ux, uy) */
static void arrow(float cx, float cy, float ux, float uy, float size, col c) {
    float px = -uy, py = ux;
    float ax = cx + ux * size, ay = cy + uy * size;
    float bx = cx - ux * size * 0.5f + px * size * 0.8f, by = cy - uy * size * 0.5f + py * size * 0.8f;
    float qx = cx - ux * size * 0.5f - px * size * 0.8f, qy = cy - uy * size * 0.5f - py * size * 0.8f;
    float V[3][2] = { { ax, ay }, { bx, by }, { qx, qy } };
    int x0 = (int)(cx - size - 2), x1 = (int)(cx + size + 2), y0 = (int)(cy - size - 2), y1 = (int)(cy + size + 2);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float m = 1e9f;
        for (int e = 0; e < 3; e++) {   /* distance inside each edge (vertices are counter-clockwise or not: take sign from the centroid) */
            float ex = V[(e + 1) % 3][0] - V[e][0], ey = V[(e + 1) % 3][1] - V[e][1], l = sqrtf(ex * ex + ey * ey);
            float nx = -ey / l, ny = ex / l;
            float sc = (cx - V[e][0]) * nx + (cy - V[e][1]) * ny < 0 ? -1.f : 1.f;
            float d = ((x + 0.5f - V[e][0]) * nx + (y + 0.5f - V[e][1]) * ny) * sc;
            if (d < m) m = d;
        }
        float a = clamp01(m + 0.5f);
        if (a > 0) blend(x, y, c.r, c.g, c.b, c.a * a);
    }
}
static void text(const char *s, float cx, float cy, float px, col c) {
    float w = 0; for (const char *p = s; *p; p++) w += hdfont_advance((unsigned char)*p, px);
    float pen = cx - w / 2, base = cy + px * 0.30f;
    for (const char *p = s; *p; p++) {
        int gw, gh, gx, gy; unsigned char *bm = hdfont_glyph((unsigned char)*p, px, &gw, &gh, &gx, &gy);
        if (bm) {
            for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++)
                if (bm[y * gw + x]) blend((int)(pen + gx) + x, (int)(base + gy) + y, c.r, c.g, c.b, c.a * bm[y * gw + x] / 255.f);
            free(bm);
        }
        pen += hdfont_advance((unsigned char)*p, px);
    }
}
/* PlayStation's shapes instead of letters */
static void ps_symbol(int k, float cx, float cy, float r, col c) {
    float t = r * 0.16f;
    col none = { 0, 0, 0, 0 };
    if (k == 0) {          /* cross */
        for (int y = (int)(cy - r); y <= (int)(cy + r); y++) for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            if (fabsf(dx) > r * 0.6f || fabsf(dy) > r * 0.6f) continue;
            float d = fminf(fabsf(dx - dy), fabsf(dx + dy)) * 0.7071f;
            float a = clamp01(t / 2 + 0.5f - d);
            if (a > 0) blend(x, y, c.r, c.g, c.b, c.a * a);
        }
    } else if (k == 1) disc(cx, cy, r * 0.55f, none, c, t);                          /* circle */
    else if (k == 2) shape(cx, cy, r * 0.48f, r * 0.48f, r * 0.04f, none, c, t);     /* square */
    else {                                                                           /* triangle outline */
        for (int y = (int)(cy - r); y <= (int)(cy + r); y++) for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
            float V[3][2] = { { cx, cy - r * 0.62f }, { cx + r * 0.62f, cy + r * 0.42f }, { cx - r * 0.62f, cy + r * 0.42f } };
            float m = 1e9f;
            for (int e = 0; e < 3; e++) {
                float ex = V[(e + 1) % 3][0] - V[e][0], ey = V[(e + 1) % 3][1] - V[e][1], l = sqrtf(ex * ex + ey * ey);
                float nx = ey / l, ny = -ex / l;
                float sc = (cx - V[e][0]) * nx + (cy - V[e][1]) * ny < 0 ? -1.f : 1.f;
                float d = ((x + 0.5f - V[e][0]) * nx + (y + 0.5f - V[e][1]) * ny) * sc;
                if (d < m) m = d;
            }
            float a = clamp01(0.5f - fabsf(m - t / 2) + t / 2);
            if (a > 0) blend(x, y, c.r, c.g, c.b, c.a * a);
        }
    }
}

/* by position: bottom, right, left, top (same order as face_bit) */
static const uint32_t face_rgb[4][4] = {
    { 0xE0333A, 0x2D7DD2, 0xF2C21B, 0x3FB54A },    /* Dreamcast: A red, B blue, X yellow, Y green */
    { 0x3FB54A, 0xE0333A, 0x2D7DD2, 0xF2C21B },    /* Xbox */
    { 0x6A8CE8, 0xE5505A, 0xD98ACB, 0x3BB89A },    /* PlayStation */
    { 0xE8E8E8, 0xE8E8E8, 0xE8E8E8, 0xE8E8E8 } };  /* Switch */
static const char *face_txt[4][4] = { { "A", "B", "X", "Y" }, { "A", "B", "X", "Y" }, { "", "", "", "" }, { "B", "A", "Y", "X" } };

const uint8_t *touch_image(int *w, int *h, int *dirty) {
    float kx = 0, ky = 0; int st = stick(&kx, &ky);
    uint32_t b = pressed(), key[7] = { (uint32_t)touch_visible(), (uint32_t)win_w, (uint32_t)win_h, (uint32_t)style, b,
                                       st ? 1u + ((uint32_t)(int)(kx * 50 + 64) << 8) + ((uint32_t)(int)(ky * 50 + 64) << 16) : 0, changes };
    *dirty = !have_img || memcmp(key, last_key, sizeof key) != 0;
    if (!*dirty) { *w = iw; *h = ih; return touch_visible() ? img : NULL; }
    memcpy(last_key, key, sizeof key); have_img = 1;
    if (!touch_visible()) { *w = iw; *h = ih; return NULL; }
    isc = win_h > 800 || win_w > 1400 ? 2 : 1;          /* half resolution on big screens; blended with smoothing */
    int nw = win_w / isc, nh = win_h / isc;
    if (nw != iw || nh != ih || !img) { free(img); iw = nw; ih = nh; img = malloc((size_t)iw * ih * 4); if (!img) { iw = ih = 0; return NULL; } }
    memset(img, 0, (size_t)iw * ih * 4);
    layout L = lay(); float q = 1.0f / isc, s = (win_w < win_h ? win_w : win_h) * q, o = opacity / OPACITY;
    col base = { 0, 0, 0, 0.30f * o }, edge = { 1, 1, 1, 0.45f * o }, lit = { 1, 1, 1, 0.35f * o }, white = { 1, 1, 1, clamp01(0.85f * o) }, bright = { 1, 1, 1, clamp01(1.2f * o) };
    float rw = 0.008f * s;
    /* analog stick: a well and a knob that follows the finger */
    disc(L.ax * q, L.ay * q, L.ar * q, base, edge, rw);
    disc((L.ax + kx * L.ar * 0.55f) * q, (L.ay + ky * L.ar * 0.55f) * q, L.ar * q * 0.45f,
         st ? lit : (col){ 1, 1, 1, 0.18f * o }, st ? bright : white, rw * 1.2f);
    /* d-pad */
    disc(L.dx * q, L.dy * q, L.dr * q, base, edge, rw);
    static const float dir[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
    static const uint16_t dbit[4] = { MAPLE_UP, MAPLE_DOWN, MAPLE_LEFT, MAPLE_RIGHT };
    for (int k = 0; k < 4; k++) {
        float ax = L.dx * q + dir[k][0] * L.dr * q * 0.62f, ay = L.dy * q + dir[k][1] * L.dr * q * 0.62f;
        if (b & dbit[k]) disc(ax, ay, L.dr * q * 0.30f, lit, (col){ 0, 0, 0, 0 }, 0);
        arrow(ax, ay, dir[k][0], dir[k][1], L.dr * q * 0.17f, b & dbit[k] ? bright : white);
    }
    /* face buttons */
    for (int k = 0; k < 4; k++) {
        int on = (b & face_bit[k]) != 0;
        col ring = rgb(face_rgb[style][k], clamp01((on ? 1.0f : 0.75f) * o)), fill = on ? rgb(face_rgb[style][k], 0.55f * o) : base;
        place p = where(P_A + k); float cx = p.x * q, cy = p.y * q, r = p.w * q;
        disc(cx, cy, r, fill, ring, rw * 1.4f);
        if (style == 2) ps_symbol(k, cx, cy, r, on ? bright : rgb(face_rgb[2][k], clamp01(0.95f * o)));
        else text(face_txt[style][k], cx, cy, r * 1.25f, on ? bright : white);
    }
    /* triggers and Start */
    static const uint32_t bx_bit[3] = { 1u << 12, 1u << 13, MAPLE_START }; static const char *bx_text[3] = { "L", "R", "START" };
    for (int k = 0; k < 3; k++) {
        int on = (b & bx_bit[k]) != 0; place p = where(P_L + k);
        shape(p.x * q, p.y * q, p.w * q, p.h * q, p.h * q, on ? lit : base, edge, rw);
        text(bx_text[k], p.x * q, p.y * q, p.h * 2 * q * (k == 2 ? 0.55f : 0.65f), on ? bright : white);
    }
    if (editing) {
        col gold = { 0.95f, 0.76f, 0.11f, 1 }, dark = { 0, 0, 0, 0.8f }, none = { 0, 0, 0, 0 }, full = { 1, 1, 1, 0.95f };
        place p = where(chosen);                      /* a gold line around the chosen one */
        float m = 0.014f * s, hw = p.w * q + m, hh = p.h * q + m;
        shape(p.x * q, p.y * q, hw, hh, hh, none, gold, rw);
        float cx = win_w * q / 2, cy = win_h * q / 2;
        shape(cx, cy - 0.195f * s, 0.37f * s, 0.032f * s, 0.01f * s, dark, none, 0);
        text("Drag to move. Tap one to resize it.", cx, cy - 0.195f * s, 0.033f * s, full);
        for (int k = 0; k < NTOOLS; k++) {
            place t = tool_place(k);
            shape(t.x * q, t.y * q, t.w * q, t.h * q, 0.01f * s, tool == k ? (col){ 0.4f, 0.4f, 0.4f, 0.9f } : dark, k == E_DONE ? gold : full, rw * 0.6f);
            text(tool_text[k], t.x * q, t.y * q, 0.05f * s, full);
        }
    }
    *w = iw; *h = ih;
    return img;
}

/* In-game host menu shares the CPU drawing primitives. Force the normal pad
 * image dirty on returning, because render_gl_overlay has one cached texture. */
static int menu_valid;
void touch_modal_clear(void) { memset(fing, 0, sizeof fing); have_img = menu_valid = 0; }
int touch_finger_known(int64_t id) {
    for (int i=0;i<MAXF;i++) if (fing[i].used && fing[i].id==id) return 1;
    return 0;
}
int touch_menu_hit(float x, float y) {
    if (x < 0.20f || x > 0.80f) return -1;
    for (int i = 0; i < 3; ++i) if (fabsf(y - (0.39f + i * 0.14f)) <= 0.055f) return i;
    return -1;
}
const uint8_t *touch_menu_image(int *w, int *h, int *dirty, int selected, int stretch, int touch_mode) {
    static int old_sel = -1, old_stretch = -1, old_mode = -1;
    int nw = win_w / 2, nh = win_h / 2;
    if (nw <= 0 || nh <= 0) { *w = *h = *dirty = 0; return NULL; }
    *dirty = !menu_valid || have_img || !img || nw != iw || nh != ih || old_sel != selected || old_stretch != stretch || old_mode != touch_mode;
    if (*dirty) {
        if (nw != iw || nh != ih || !img) {
            free(img); iw = nw; ih = nh; img = malloc((size_t)iw * ih * 4);
            if (!img) { iw = ih = 0; *w = *h = 0; return NULL; }
        }
        memset(img, 0, (size_t)iw * ih * 4);
        for (size_t i = 0; i < (size_t)iw * ih; ++i) img[i*4+3] = 144;
        old_sel = selected; old_stretch = stretch; old_mode = touch_mode; have_img = 0; menu_valid = 1;
        float scale = (float)(iw < ih ? iw : ih);
        col white = {1,1,1,1}, gold = {1,0.76f,0.28f,1}, base = {0.08f,0.09f,0.12f,0.96f};
        text("PAUSED - OPTIONS", iw * .5f, ih * .20f, scale * .075f, white);
        const char *rows[3] = {"Resume", stretch ? "Aspect: stretch" : "Aspect: original 4:3",
            touch_mode == TOUCH_OFF ? "Touch controls: off" : touch_mode == TOUCH_ON ? "Touch controls: on" : "Touch controls: auto"};
        for (int i = 0; i < 3; ++i) {
            float y = ih * (.39f + i * .14f);
            shape(iw * .5f, y, iw * .30f, ih * .055f, scale * .02f, base, i == selected ? gold : white, scale * .004f);
            text(rows[i], iw * .5f, y, scale * .052f, i == selected ? gold : white);
        }
        text("D-pad / A: select   B: resume   or tap", iw * .5f, ih * .87f, scale * .035f, white);
    }
    *w = iw; *h = ih; return img;
}

/* Host settings view, reuses the same premultiplied drawing cache as the pad. */
const uint8_t *touch_settings_image(int *w,int *h,int *dirty,const os_view_t *view) {
    static os_view_t old_view;
    int nw=win_w/2, nh=win_h/2;
    if (nw<=0||nh<=0) { *w=*h=*dirty=0; return NULL; }
    *dirty=!menu_valid||have_img||!img||nw!=iw||nh!=ih||memcmp(&old_view,view,sizeof old_view);
    if (*dirty) {
        if (nw!=iw||nh!=ih||!img) {
            free(img); iw=nw; ih=nh; img=malloc((size_t)iw*ih*4);
            if (!img) { iw=ih=0; *w=*h=0; return NULL; }
        }
        memset(img,0,(size_t)iw*ih*4);
        for (size_t i=0;i<(size_t)iw*ih;i++) img[i*4+3]=180;
        old_view=*view; have_img=0; menu_valid=1;
        float u=(float)(iw<ih?iw:ih);
        col white={1,1,1,1}, gold={1,.76f,.28f,1}, dim={.65f,.65f,.65f,1}, base={.08f,.09f,.12f,.98f};
        text(view->title,iw*.5f,ih*.078f,u*.067f,white);
        text("WARNING: settings untested during gameplay",iw*.5f,ih*.155f,u*.042f,gold);
        for (int i=0;i<view->count;i++) {
            float y=ih*(.27f+.105f*i);
            col c=view->disabled[i]?dim:(i==view->selected?gold:white);
            shape(iw*.5f,y,iw*.44f,ih*.047f,u*.014f,base,c,u*.004f);
            text(view->label[i],iw*.29f,y,u*.042f,c);
            text(view->value[i],iw*.73f,y,u*.037f,c);
        }
        const char *nav[3]={"< Page","Resume","Page >"};
        float nx[3]={.175f,.5f,.825f};
        for (int i=0;i<3;i++) { shape(iw*nx[i],ih*.87f,iw*.125f,ih*.04f,u*.012f,base,white,u*.003f); text(nav[i],iw*nx[i],ih*.87f,u*.045f,white); }
        text(view->status,iw*.5f,ih*.758f,u*.036f,view->confirm||view->capture?gold:white);
        text(view->detail,iw*.5f,ih*.955f,u*.032f,view->confirm||view->capture?gold:white);
    }
    *w=iw; *h=ih; return img;
}
