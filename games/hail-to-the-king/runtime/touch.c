/* On-screen touch controls (see touch.h).
 *
 * Laid out like the Dreamcast controller, in units of s = the window's shorter side:
 *   analog stick upper left; a finger that lands on it moves the stick until lifted
 *   d-pad        below the stick; a finger that lands on it keeps steering it until
 *                lifted, even if it slides off (8 directions, small dead zone)
 *   A B X Y      right, as a diamond in the Dreamcast pad's positions
 *                (bottom = A, right = B, left = X, top = Y); a finger presses whichever
 *                button it is on, and sliding across them works
 *   L / R        the top corners (the analog triggers, fully pressed)
 *   Start        bottom centre, as on the pad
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
#include <stdlib.h>
#include <string.h>

unsigned char *hdfont_glyph(int codepoint, float px, int *w, int *h, int *xoff, int *yoff);
float hdfont_advance(int codepoint, float px);

enum { MAXF = 10 };
static struct { int used; int64_t id; float x, y; int on; } fing[MAXF];   /* on: 1 d-pad, 2 stick */
static int mode = TOUCH_AUTO, style, shown, win_w = 1280, win_h = 720;

void touch_set_mode(int m) { mode = m; }
void touch_set_style(int s) { style = s & 3; }
void touch_set_size(int w, int h) { if (w > 0 && h > 0) { win_w = w; win_h = h; } }
void touch_shown_at_start(int on) { shown = on; }
int touch_visible(void) { return mode == TOUCH_ON || (mode == TOUCH_AUTO && shown); }
void touch_physical_input(void) {
    if (mode != TOUCH_AUTO || !shown) return;
    for (int i = 0; i < MAXF; i++) if (fing[i].used) return;   /* not while a finger is down */
    shown = 0;
}

/* ---- layout (pixels) ---- */
typedef struct { float dx, dy, dr;            /* d-pad centre and radius */
                 float ax, ay, ar;            /* analog stick centre and radius */
                 float fx[4], fy[4], fr;      /* face buttons: 0 bottom (A), 1 right (B), 2 left (X), 3 top (Y) */
                 float lx, ly, rx, ry, tw, th;   /* L and R centres; trigger size */
                 float sx, sy, sw, sh; } layout;  /* Start */
static layout lay(void) {
    layout L; float W = (float)win_w, H = (float)win_h, s = W < H ? W : H;
    L.ar = 0.13f * s; L.ax = 0.04f * s + L.ar * 1.15f; L.ay = H - 0.62f * s;
    L.dr = 0.13f * s; L.dx = L.ax + 0.06f * s;          L.dy = H - 0.21f * s;
    L.fr = 0.058f * s; float cx = W - 0.05f * s - 0.17f * s, cy = H - 0.42f * s, o = 0.105f * s;
    L.fx[0] = cx;     L.fy[0] = cy + o;
    L.fx[1] = cx + o; L.fy[1] = cy;
    L.fx[2] = cx - o; L.fy[2] = cy;
    L.fx[3] = cx;     L.fy[3] = cy - o;
    L.tw = 0.22f * s; L.th = 0.09f * s;
    L.lx = 0.04f * s + L.tw / 2; L.ly = 0.04f * s + L.th / 2;
    L.rx = W - L.lx;             L.ry = L.ly;
    L.sw = 0.17f * s; L.sh = 0.065f * s; L.sx = W / 2; L.sy = H - 0.03f * s - L.sh / 2;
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
static int in_box(float x, float y, float cx, float cy, float w, float h, float m) {
    return fabsf(x - cx) <= w / 2 + m && fabsf(y - cy) <= h / 2 + m;
}
/* the buttons the fingers hold; bit 12 = L, bit 13 = R in the returned mask for drawing */
static uint32_t pressed(void) {
    if (!touch_visible()) return 0;
    layout L = lay(); uint32_t b = 0; float s = win_w < win_h ? (float)win_w : (float)win_h;
    for (int i = 0; i < MAXF; i++) {
        if (!fing[i].used) continue;
        float x = fing[i].x * win_w, y = fing[i].y * win_h;
        if (fing[i].on == 1) { b |= dpad_dir(&L, x, y); continue; }
        if (fing[i].on == 2) continue;                /* the stick: touch_stick() */
        for (int k = 0; k < 4; k++) {
            float dx = x - L.fx[k], dy = y - L.fy[k];
            if (dx * dx + dy * dy <= (L.fr * 1.35f) * (L.fr * 1.35f)) b |= face_bit[k];
        }
        if (in_box(x, y, L.lx, L.ly, L.tw, L.th, 0.03f * s)) b |= 1u << 12;
        if (in_box(x, y, L.rx, L.ry, L.tw, L.th, 0.03f * s)) b |= 1u << 13;
        if (in_box(x, y, L.sx, L.sy, L.sw, L.sh, 0.025f * s)) b |= MAPLE_START;
    }
    return b;
}
void touch_finger(int64_t id, int down, float x, float y) {
    if (mode == TOUCH_OFF) return;
    int slot = -1, freeslot = -1;
    for (int i = 0; i < MAXF; i++) { if (fing[i].used && fing[i].id == id) slot = i; if (!fing[i].used && freeslot < 0) freeslot = i; }
    if (!down) { if (slot >= 0) fing[slot].used = 0; return; }
    if (slot < 0) {                                   /* a new finger */
        if (freeslot < 0) return;
        slot = freeslot; fing[slot].used = 1; fing[slot].id = id;
        layout L = lay(); float dx = x * win_w - L.dx, dy = y * win_h - L.dy, sx = x * win_w - L.ax, sy = y * win_h - L.ay;
        float dd = dx * dx + dy * dy, ds = sx * sx + sy * sy;
        fing[slot].on = 0;
        if (ds <= (L.ar * 1.4f) * (L.ar * 1.4f) && ds <= dd) fing[slot].on = 2;
        else if (dd <= (L.dr * 1.4f) * (L.dr * 1.4f)) fing[slot].on = 1;
        shown = 1;
    }
    fing[slot].x = x; fing[slot].y = y;
}
/* the analog stick: 1 and the axes (0..255, 128 = centre) while a finger holds it */
static int stick(float *ox, float *oy) {
    if (!touch_visible()) return 0;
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
static uint32_t last_key[6]; static int have_img;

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
    uint32_t b = pressed(), key[6] = { (uint32_t)touch_visible(), (uint32_t)win_w, (uint32_t)win_h, (uint32_t)style, b,
                                       st ? 1u + ((uint32_t)(int)(kx * 50 + 64) << 8) + ((uint32_t)(int)(ky * 50 + 64) << 16) : 0 };
    *dirty = !have_img || memcmp(key, last_key, sizeof key) != 0;
    if (!*dirty) { *w = iw; *h = ih; return touch_visible() ? img : NULL; }
    memcpy(last_key, key, sizeof key); have_img = 1;
    if (!touch_visible()) { *w = iw; *h = ih; return NULL; }
    isc = win_h > 800 || win_w > 1400 ? 2 : 1;          /* half resolution on big screens; blended with smoothing */
    int nw = win_w / isc, nh = win_h / isc;
    if (nw != iw || nh != ih || !img) { free(img); iw = nw; ih = nh; img = malloc((size_t)iw * ih * 4); if (!img) { iw = ih = 0; return NULL; } }
    memset(img, 0, (size_t)iw * ih * 4);
    layout L = lay(); float q = 1.0f / isc, s = (win_w < win_h ? win_w : win_h) * q;
    col base = { 0, 0, 0, 0.30f }, edge = { 1, 1, 1, 0.45f }, lit = { 1, 1, 1, 0.35f }, white = { 1, 1, 1, 0.85f }, bright = { 1, 1, 1, 1 };
    float rw = 0.008f * s;
    /* analog stick: a well and a knob that follows the finger */
    disc(L.ax * q, L.ay * q, L.ar * q, base, edge, rw);
    disc((L.ax + kx * L.ar * 0.55f) * q, (L.ay + ky * L.ar * 0.55f) * q, L.ar * q * 0.45f,
         st ? lit : (col){ 1, 1, 1, 0.18f }, st ? bright : white, rw * 1.2f);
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
        col ring = rgb(face_rgb[style][k], on ? 1.0f : 0.75f), fill = on ? rgb(face_rgb[style][k], 0.55f) : base;
        float cx = L.fx[k] * q, cy = L.fy[k] * q, r = L.fr * q;
        disc(cx, cy, r, fill, ring, rw * 1.4f);
        if (style == 2) ps_symbol(k, cx, cy, r, on ? bright : rgb(face_rgb[2][k], 0.95f));
        else text(face_txt[style][k], cx, cy, r * 1.25f, on ? bright : white);
    }
    /* triggers and Start */
    struct { float x, y, w, h; uint32_t bit; const char *t; } bx[3] = {
        { L.lx, L.ly, L.tw, L.th, 1u << 12, "L" }, { L.rx, L.ry, L.tw, L.th, 1u << 13, "R" }, { L.sx, L.sy, L.sw, L.sh, MAPLE_START, "START" } };
    for (int k = 0; k < 3; k++) {
        int on = (b & bx[k].bit) != 0;
        shape(bx[k].x * q, bx[k].y * q, bx[k].w * q / 2, bx[k].h * q / 2, bx[k].h * q / 2, on ? lit : base, edge, rw);
        text(bx[k].t, bx[k].x * q, bx[k].y * q, bx[k].h * q * (k == 2 ? 0.62f : 0.75f), on ? bright : white);
    }
    *w = iw; *h = ih;
    return img;
}
