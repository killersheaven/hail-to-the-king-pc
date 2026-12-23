/* Duck TrueMotion 2X (.AVI, fourcc TM2X) decoding for the launcher's cutscene viewer.
 *
 * Written for this project from a description of the format and checked against the
 * disc's files; the block-shape table below is the one the game's own decoder uses
 * (1ST_READ.BIN, file offset 0xAFDF8). See TECHNICAL_NOTES.md, section 14.
 *
 * A frame is a run of chunks: be32 tag 0xA00001tt, be32 size, payload. Chunk 0x06 comes
 * first and holds the coded picture; its size seeds a 4-byte XOR key for the small set-up
 * chunks after it. The picture is a string of codebook indices, one byte each, and every
 * codebook entry stands for up to 8 symbols. Symbols are block types, motion vectors, or
 * indices into the delta tables. Pixels are predicted from the row above plus a running
 * horizontal sum of deltas.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tm2x.h"

struct tm2x_t {
    uint8_t *data; size_t len, pos, end;       /* the whole .AVI; the frame list being walked */
    int w, h; double fps;
    uint8_t *pl[2][3]; int cur;                /* Y, U, V at full size, with one row of 0x80 on top */
    int16_t delta[2][256];                     /* 0 = chroma, 1 = luma */
    uint8_t cb_n[256], cb[256][8]; int have_cb, esc;
    int tile;                                  /* tile width in 8-pixel blocks */
    uint8_t shape[25], shape_ok[25];
};

/* block shapes: { luma step code, luma line step, chroma step code, chroma line step }.
 * Luma code 0-3 = a delta every 1, 2, 4, 8 pixels; chroma code 1-3 = every 2, 4, 8. */
static const uint8_t SHAPES[25][4] = {
    {0,0,0,0},{0,1,1,1},{0,1,1,2},{0,1,2,4},{1,1,2,4},{0,2,2,4},{1,2,2,4},{2,2,2,4},{1,4,2,4},
    {2,4,2,4},{2,8,3,8},{3,4,3,8},{3,8,3,8},{0,1,1,4},{0,1,2,2},{0,2,1,4},{1,1,2,2},{1,4,2,8},
    {2,2,3,4},{2,4,3,8},{0,1,3,8},{1,2,3,8},{2,4,2,4},{2,4,3,8},{3,8,3,8},
};

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int be16(const uint8_t *p) { return p[0] << 8 | p[1]; }

/* ---- the symbol reader ---- */
typedef struct { const tm2x_t *t; const uint8_t *p, *end; int entry, k, bad; } syms;
static int sym(syms *s) {
    while (s->k >= s->t->cb_n[s->entry]) {
        if (s->p >= s->end) { s->bad = 1; return 0; }
        s->entry = *s->p++; s->k = 0;
        if (!s->t->cb_n[s->entry]) { s->bad = 1; return 0; }
    }
    return s->t->cb[s->entry][s->k++];
}
/* a signed number: one symbol, or an escape and base-`esc` digits */
static int num(syms *s) {
    int esc = s->t->esc, v = sym(s);
    if (v == esc - 1) {
        int n = 0;
        do { v = sym(s); n++; } while (v == esc - 1 && n < 4 && !s->bad);
        while (n-- > 0) v = (v * esc + sym(s)) & 0xFFFF;
    }
    return v & 1 ? -1 - (v >> 1) : v >> 1;
}

/* ---- one picture ---- */
static int picture(tm2x_t *t, const uint8_t *p, const uint8_t *end, int intra) {
    int w = t->w, bw = w / 8, bh = t->h / 8, tile = t->tile;
    uint8_t *type = malloc((size_t)tile); int *mv = malloc((size_t)tile * 2 * sizeof *mv);
    syms s = { t, p, end, 0, 8, 0 };
    uint8_t **cur = t->pl[t->cur], **ref = t->pl[!t->cur];
    int ok = type && mv;
    for (int by = 0; ok && by < bh; by++)
        for (int tx = 0; ok && tx < bw; tx += tile) {
            int n = bw - tx < tile ? bw - tx : tile, mx = 0, my = 0;
            for (int b = 0; b < n; b++) {
                int ty = sym(&s);
                if (ty > 24 || !t->shape_ok[ty]) s.bad = 1; else type[b] = t->shape[ty];
                if (sym(&s) > 0) { mx = num(&s); my = num(&s); }
                mv[b * 2] = mx; mv[b * 2 + 1] = my;
                if (s.bad) break;
            }
            if (s.bad) { ok = 0; break; }
            for (int line = 0; line < 8; line++) {
                int run[3] = { 0, 0, 0 };                    /* horizontal sums: Y, U, V */
                size_t row = (size_t)(by * 8 + line + 1) * w;
                for (int b = 0; b < n; b++) {
                    const uint8_t *sh = SHAPES[type[b]];
                    int x = (tx + b) * 8;
                    if (!type[b]) {                          /* copied from the previous picture */
                        int sx = x + mv[b * 2], sy = by * 8 + line + mv[b * 2 + 1];
                        if (intra || sx < 0 || sx > w - 8 || sy < 0 || sy >= t->h) { ok = 0; goto out; }
                        for (int c = 0; c < 3; c++) {
                            uint8_t *d = cur[c] + row + x;
                            memcpy(d, ref[c] + (size_t)(sy + 1) * w + sx, 8);
                            run[c] = d[7] - d[7 - w];
                        }
                        continue;
                    }
                    int luma = line % sh[1] == 0, chroma = luma && line % sh[3] == 0;
                    int ystep = 1 << sh[0], cstep = 1 << sh[2];
                    for (int i = 0; i < 8; i++) {
                        for (int c = 1; c < 3; c++) {
                            uint8_t *d = cur[c] + row + x + i;
                            if (!chroma) { *d = d[-w]; run[c] = 0; }
                            else if (i % cstep == 0) { run[c] += t->delta[0][sym(&s)]; *d = (uint8_t)(d[-w] + run[c]); }
                            else *d = d[-1];
                        }
                        uint8_t *d = cur[0] + row + x + i;
                        if (!luma) { *d = d[-w]; run[0] = 0; }
                        else if (i % ystep == 0) { run[0] += t->delta[1][sym(&s)]; *d = (uint8_t)(d[-w] + run[0]); }
                        else *d = d[-1];
                    }
                    if (s.bad) { ok = 0; goto out; }
                }
            }
        }
out:
    free(type); free(mv);
    return ok;
}

/* ---- one frame's chunks ---- */
static int frame(tm2x_t *t, const uint8_t *p, size_t n) {
    const uint8_t *pic = NULL, *pic_end = NULL; uint8_t key[4] = { 0 }, c[1024];
    int intra = 0, init = 0;
    memset(t->shape_ok, 0, sizeof t->shape_ok);
    for (size_t o = 0; o + 8 <= n; ) {
        uint32_t tag = be32(p + o), len = be32(p + o + 4); const uint8_t *q = p + o + 8;
        if (tag >> 8 != 0xA00001 || len > n - o - 8) return 0;
        o += 8 + len; tag &= 0xFF;
        if (tag == 0x06) {
            if (len < 4 || be32(q) != len - 4) return 0;
            uint32_t k = len - 4;
            for (int i = 0; i < 3; i++) k = k << 1 | ((k >> 31 ^ k >> 21 ^ k >> 1 ^ ~k) & 1);
            for (int i = 0; i < 4; i++) key[i] = (uint8_t)(k >> (24 - 8 * i));
            pic = q + 4; pic_end = q + len;
            continue;
        }
        if (!pic) return 0;
        if (tag == 0x0A) {                                   /* codebook: not scrambled */
            if (len < 8 || q[0] < 2 || be16(q + 5) != 256) return 0;
            const uint8_t *e = q + 8, *qe = q + len;
            for (int i = 0; i < 256; i++) {
                if (e >= qe || *e > 8 || *e > qe - e - 1) return 0;
                t->cb_n[i] = *e; memcpy(t->cb[i], e + 1, *e); e += 1 + *e;
            }
            t->esc = q[0]; t->have_cb = 1;
            continue;
        }
        if (len > sizeof c) return 0;
        for (uint32_t i = 0; i < len; i++) c[i] = q[i] ^ key[i & 3];
        if (tag == 0x15) {                                   /* picture header */
            if (len < 9 || be16(c) != t->h || be16(c + 2) != t->w) return 0;
            intra = c[8] == 0; init = 1;
        } else if (tag == 0x09) {
            if (len < 3 || c[0] != 8 || !c[1] || c[2] != 1) return 0;
            t->tile = c[1];
        } else if (tag == 0x02) {
            if (len < 2 || c[0] > 1 || len != 2u + 2u * c[1]) return 0;
            memset(t->delta[c[0]], 0, sizeof t->delta[0]);
            for (int i = 0; i < c[1]; i++) t->delta[c[0]][i] = (int16_t)be16(c + 2 + 2 * i);
        } else if (tag == 0x0B) {
            if (len != 4 || c[0] > 24 || c[3] > 24) return 0;
            t->shape[c[3]] = c[0]; t->shape_ok[c[3]] = 1;
        } else return 0;
    }
    if (!pic || !init || !t->tile || !t->have_cb) return 0;
    t->cur ^= 1;
    if (picture(t, pic, pic_end, intra)) return 1;
    t->cur ^= 1;                                             /* damaged: keep showing the last good picture */
    return 0;
}

/* ---- the .AVI around it ---- */
tm2x_t *tm2x_open(uint8_t *avi, size_t n) {
    if (n < 12 || memcmp(avi, "RIFF", 4) || memcmp(avi + 8, "AVI ", 4)) return NULL;
    tm2x_t *t = calloc(1, sizeof *t); if (!t) return NULL;
    t->data = avi; t->len = n; t->fps = 30;
    int tm2x = 0;
    for (size_t o = 12; o + 12 <= n; ) {                     /* walk into LISTs; stop at the frames */
        const uint8_t *p = avi + o; size_t l = le32(p + 4), room = n - o - 8;
        if (!memcmp(p, "LIST", 4)) {
            if (!memcmp(p + 8, "movi", 4)) { t->pos = o + 12; t->end = o + 8 + (l < room ? l : room); break; }
            o += 12; continue;
        }
        if (l > room) break;
        if (!memcmp(p, "avih", 4) && l >= 4 && le32(p + 8)) t->fps = 1e6 / le32(p + 8);
        if (!memcmp(p, "strf", 4) && l >= 20 && !memcmp(p + 8 + 16, "TM2X", 4)) {
            t->w = (int)le32(p + 12); t->h = (int)le32(p + 16); tm2x = 1;
        }
        o += 8 + l + (l & 1);
    }
    int ok = tm2x && t->pos && t->w >= 8 && t->h >= 8 && t->w <= 2048 && t->h <= 2048 && !(t->w & 7) && !(t->h & 7);
    for (int i = 0; ok && i < 6; i++) {
        size_t sz = (size_t)t->w * (t->h + 1);
        uint8_t *b = malloc(sz); if (!b) { ok = 0; break; }
        memset(b, 0x80, sz); t->pl[i / 3][i % 3] = b;
    }
    if (!ok) { t->data = NULL; tm2x_close(t); return NULL; }
    return t;
}
int tm2x_next(tm2x_t *t) {
    while (t->pos + 8 <= t->end) {
        const uint8_t *p = t->data + t->pos; size_t l = le32(p + 4), room = t->end - t->pos - 8;
        if (!memcmp(p, "LIST", 4)) { t->pos += 12; continue; }
        if (l > room) return 0;
        t->pos += 8 + l + (l & 1);
        if (p[2] != 'd' || (p[3] != 'c' && p[3] != 'b')) continue;
        return !l || frame(t, p + 8, l) ? 1 : -1;
    }
    return 0;
}
static uint8_t clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }
void tm2x_rgba(const tm2x_t *t, uint8_t *out) {
    uint8_t *const *pl = t->pl[t->cur]; size_t n = (size_t)t->w * t->h, o = (size_t)t->w;
    for (size_t i = 0; i < n; i++, out += 4) {               /* the PowerVR's own YUV conversion */
        int y = pl[0][o + i], u = pl[1][o + i] - 128, v = pl[2][o + i] - 128;
        out[0] = clamp8(y + 11 * v / 8); out[1] = clamp8(y - (11 * u + 22 * v) / 32);
        out[2] = clamp8(y + 55 * u / 32); out[3] = 255;
    }
}
int tm2x_width(const tm2x_t *t) { return t->w; }
int tm2x_height(const tm2x_t *t) { return t->h; }
double tm2x_fps(const tm2x_t *t) { return t->fps; }
void tm2x_close(tm2x_t *t) {
    if (!t) return;
    for (int i = 0; i < 6; i++) free(t->pl[i / 3][i % 3]);
    free(t->data); free(t);
}
