/* Self-test for the touch controls (touch.c): hit tests on a 16:9 phone screen and a 4:3
 * window, auto show/hide, and a picture of the overlay in every prompt style.
 * cc -I ../runtime touch_test.c ../runtime/touch.c ../runtime/hdfont.c ../runtime/upscale.c ../runtime/png.c -lm && ./a.out
 * Writes touch_<style>.png (the overlay on grey, as it would cover the picture). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "touch.h"
#include "maple.h"
maple_pad_t maple_pad;
int png_write(const char *path, const uint8_t *rgba, int w, int h, int bottom_up);

static int bad;
static void expect(const char *what, uint16_t got, uint16_t want, uint8_t lt, uint8_t wlt, uint8_t rt, uint8_t wrt) {
    if (got != want || lt != wlt || rt != wrt) { printf("FAIL %s: buttons %04X (want %04X) L %d (%d) R %d (%d)\n", what, got, want, lt, wlt, rt, wrt); bad++; }
}
/* press one finger at pixel (x, y) of a w x h screen, read the pad, lift it */
static void tap(const char *what, int w, int h, float x, float y, uint16_t want, int wl, int wr) {
    touch_finger(1, 1, x / w, y / h);
    uint8_t lt = 0, rt = 0; uint16_t b = touch_buttons(&lt, &rt);
    expect(what, b, want, lt, wl ? 255 : 0, rt, wr ? 255 : 0);
    touch_finger(1, 0, 0, 0);
}
int main(void) {
    touch_set_mode(TOUCH_ON); touch_set_style(0);
    const int W = 2400, H = 1080; float s = H;          /* a 20:9 phone */
    touch_set_size(W, H);
    /* Dreamcast layout: stick upper left, d-pad below it, A B X Y right, Start bottom centre */
    float ax = 0.215f * s, ay = H - 0.62f * s, ar = 0.15f * s;
    float dx = 0.255f * s, dy = H - 0.19f * s, r = 0.14f * s;
    tap("dpad centre (dead zone)", W, H, dx, dy, 0, 0, 0);
    tap("dpad up", W, H, dx, dy - 0.7f * r, MAPLE_UP, 0, 0);
    tap("dpad down", W, H, dx, dy + 0.7f * r, MAPLE_DOWN, 0, 0);
    tap("dpad left", W, H, dx - 0.7f * r, dy, MAPLE_LEFT, 0, 0);
    tap("dpad right", W, H, dx + 0.7f * r, dy, MAPLE_RIGHT, 0, 0);
    tap("dpad up-right", W, H, dx + 0.5f * r, dy - 0.5f * r, MAPLE_UP | MAPLE_RIGHT, 0, 0);
    /* a finger that starts on the d-pad keeps it while sliding far away */
    touch_finger(7, 1, dx / W, dy / H);
    touch_finger(7, 1, (dx + 3 * r) / W, dy / H);
    { uint8_t l = 0, rr = 0; expect("dpad slide off", touch_buttons(&l, &rr), MAPLE_RIGHT, l, 0, rr, 0); }
    touch_finger(7, 0, 0, 0);
    /* face diamond: centre 0.225 s in from the right, 0.42 s up from the bottom, 0.125 s apart */
    float cx = W - 0.225f * s, cy = H - 0.42f * s, o = 0.125f * s;
    tap("A (bottom)", W, H, cx, cy + o, MAPLE_A, 0, 0);
    tap("B (right)", W, H, cx + o, cy, MAPLE_B, 0, 0);
    tap("X (left)", W, H, cx - o, cy, MAPLE_X, 0, 0);
    tap("Y (top)", W, H, cx, cy - o, MAPLE_Y, 0, 0);
    tap("middle of the diamond", W, H, cx, cy, 0, 0, 0);
    tap("L", W, H, 0.16f * s, 0.095f * s, 0, 1, 0);
    tap("R", W, H, W - 0.16f * s, 0.095f * s, 0, 0, 1);
    tap("Start", W, H, W / 2.0f, H - 0.0725f * s, MAPLE_START, 0, 0);
    tap("game picture centre", W, H, W / 2.0f, H / 2.0f, 0, 0, 0);
    /* the stick: centre reads 128, full right/up reads 255/0, buttons stay clear */
    {   uint8_t jx = 0, jy = 0, l = 0, rr = 0;
        touch_finger(5, 1, ax / W, ay / H);
        if (!touch_stick(&jx, &jy) || jx != 128 || jy != 128) { printf("FAIL stick centre %d %d\n", jx, jy); bad++; }
        touch_finger(5, 1, (ax + 2 * ar) / W, (ay - 0.01f) / H);
        if (!touch_stick(&jx, &jy) || jx != 255 || jy > 130) { printf("FAIL stick right %d %d\n", jx, jy); bad++; }
        touch_finger(5, 1, ax / W, (ay - ar) / H);
        if (!touch_stick(&jx, &jy) || jy != 1 || jx != 128) { printf("FAIL stick up %d %d\n", jx, jy); bad++; }
        expect("stick sets no buttons", touch_buttons(&l, &rr), 0, l, 0, rr, 0);
        touch_finger(5, 0, 0, 0);
        if (touch_stick(&jx, &jy)) { printf("FAIL stick released\n"); bad++; }
    }
    /* two fingers: d-pad and A together */
    touch_finger(1, 1, (dx + 0.7f * r) / W, dy / H); touch_finger(2, 1, cx / W, (cy + o) / H);
    { uint8_t l = 0, rr = 0; expect("two fingers", touch_buttons(&l, &rr), MAPLE_RIGHT | MAPLE_A, l, 0, rr, 0); }
    touch_finger(1, 0, 0, 0); touch_finger(2, 0, 0, 0);
    /* auto: hidden until touched, pad buttons hide it again, not while a finger is down */
    touch_set_mode(TOUCH_AUTO); touch_shown_at_start(0);
    if (touch_visible()) { printf("FAIL auto starts hidden\n"); bad++; }
    touch_finger(3, 1, cx / W, (cy + o) / H);
    if (!touch_visible()) { printf("FAIL auto shows on touch\n"); bad++; }
    { uint8_t l = 0, rr = 0; expect("auto: first touch presses", touch_buttons(&l, &rr), MAPLE_A, l, 0, rr, 0); }
    touch_physical_input();
    if (!touch_visible()) { printf("FAIL auto hid with a finger down\n"); bad++; }
    touch_finger(3, 0, 0, 0); touch_physical_input();
    if (touch_visible()) { printf("FAIL auto hides after a pad button\n"); bad++; }
    { uint8_t l = 0, rr = 0; expect("hidden: no buttons", touch_buttons(&l, &rr), 0, l, 0, rr, 0); }
    touch_set_mode(TOUCH_OFF);
    touch_finger(4, 1, cx / W, (cy + o) / H);
    { uint8_t l = 0, rr = 0; expect("off: ignored", touch_buttons(&l, &rr), 0, l, 0, rr, 0); }
    touch_finger(4, 0, 0, 0);

    /* pictures: each style on a 1280x720 screen (full-size overlay) with A and right held */
    touch_set_mode(TOUCH_ON); touch_set_size(1280, 720);
    static const char *names[4] = { "dreamcast", "xbox", "playstation", "switch" };
    for (int st = 0; st < 4; st++) {
        touch_set_style(st);
        float S = 720, ddx = 0.255f * S, ddy = 720 - 0.19f * S;
        touch_finger(1, 1, (ddx + 0.08f * S) / 1280, ddy / 720);
        touch_finger(2, 1, (1280 - 0.225f * S) / 1280, (720 - 0.42f * S + 0.125f * S) / 720);
        touch_finger(3, 1, (0.215f * S + 0.06f * S) / 1280, (720 - 0.62f * S - 0.04f * S) / 720);
        int w, h, dirty; const uint8_t *img = touch_image(&w, &h, &dirty);
        if (!img || !dirty) { printf("FAIL no overlay for %s\n", names[st]); bad++; continue; }
        uint8_t *out = malloc((size_t)w * h * 4);
        for (size_t i = 0; i < (size_t)w * h; i++) {         /* over a mid grey and a 4:3 dark picture area */
            int x = (int)(i % w); int inpic = x >= (w - h * 4 / 3) / 2 && x < (w + h * 4 / 3) / 2;
            int bg = inpic ? 90 : 0;
            for (int c = 0; c < 3; c++) out[i * 4 + c] = (uint8_t)(img[i * 4 + c] + bg * (255 - img[i * 4 + 3]) / 255);
            out[i * 4 + 3] = 255;
        }
        char p[64]; snprintf(p, sizeof p, "touch_%s.png", names[st]);
        png_write(p, out, w, h, 0); free(out);
        int w2, h2, d2; touch_image(&w2, &h2, &d2);
        if (d2) { printf("FAIL overlay redrawn with nothing changed\n"); bad++; }
        touch_finger(1, 0, 0, 0); touch_finger(2, 0, 0, 0); touch_finger(3, 0, 0, 0);
    }
    /* the layout editor, on a 4:3 handheld and a wide phone */
    static const int size[2][2] = { { 1280, 960 }, { 2400, 1080 } };
    for (int z = 0; z < 2; z++) {
        const int w = size[z][0], h = size[z][1]; char l[96], keep[16][96]; int n = 0;
        #define OK(x) do { if (!(x)) { printf("FAIL %dx%d line %d: %s\n", w, h, __LINE__, #x); bad++; } } while (0)
        #define DRAG(x0, y0, x1, y1) (touch_finger(1, 1, (x0) / (float)w, (y0) / (float)h), touch_finger(1, 1, (x1) / (float)w, (y1) / (float)h), touch_finger(1, 0, 0, 0))
        #define TAP(x, y) DRAG(x, y, x, y)
        touch_set_mode(TOUCH_AUTO); touch_shown_at_start(0); touch_set_style(0); touch_set_size(w, h); touch_layout_reset();
        OK(!touch_layout_line(0, l, sizeof l));
        touch_edit(1); OK(touch_editing() && touch_visible());
        float bx = w - 0.225f * h, by = h - 0.295f * h, tx = w / 2.0f + 0.19f * h, ty = h / 2.0f;
        DRAG(bx + 9, by, w * 0.6f + 9, h * 0.15f);                   /* A: stays under the finger where it was taken */
        { uint8_t a = 0, b = 0; OK(!touch_buttons(&a, &b) && !a && !b); }
        TAP(tx, ty - 0.09f * h); TAP(tx, ty - 0.09f * h);             /* bigger, twice */
        TAP(tx - 0.38f * h, ty + 0.04f * h);                          /* fainter */
        OK(touch_layout_line(0, l, sizeof l) && !strcmp(l, "touch_opacity = 0.6"));
        OK(touch_layout_line(1, l, sizeof l) && !strncmp(l, "touch_a = ", 10) && strstr(l, " top 0.1500 1.2"));
        OK(!touch_layout_line(2, l, sizeof l));
        DRAG(0.16f * h, 0.095f * h, w / 2.0f, ty);                    /* L onto the editor's buttons: put beside them */
        DRAG(0.255f * h, h - 0.19f * h, -500, 5 * h);                 /* the d-pad off the screen: stays on it */
        { int iw, ih, dirty; const uint8_t *img = touch_image(&iw, &ih, &dirty); OK(img && dirty);
          uint8_t *out = malloc((size_t)iw * ih * 4);
          for (size_t i = 0; i < (size_t)iw * ih; i++) { for (int c = 0; c < 3; c++) out[i * 4 + c] = (uint8_t)(img[i * 4 + c] + 50 * (255 - img[i * 4 + 3]) / 255); out[i * 4 + 3] = 255; }
          char p[64]; snprintf(p, sizeof p, "touch_editor_%d.png", w); png_write(p, out, iw, ih, 0); free(out); }
        while (n < 16 && touch_layout_line(n, keep[n], sizeof keep[n])) n++;
        OK(n == 4);
        touch_finger(1, 1, tx / w, (ty + 0.17f * h) / h); OK(touch_editing()); touch_finger(1, 0, 0, 0); OK(!touch_editing());
        touch_set_mode(TOUCH_ON);
        tap("moved A", w, h, w * 0.6f, h * 0.15f, MAPLE_A, 0, 0);
        tap("A's old place", w, h, bx, by, 0, 0, 0);
        tap("moved L", w, h, w / 2.0f, ty + 0.24f * h, 0, 1, 0);
        tap("moved d-pad, right", w, h, 0.24f * h, h - 0.14f * h, MAPLE_RIGHT, 0, 0);
        /* written and read back */
        touch_layout_reset(); OK(!touch_layout_line(0, l, sizeof l));
        for (int i = 0; i < n; i++) { char k[32], v[64]; OK(sscanf(keep[i], "%31[^= ] = %63[^\n]", k, v) == 2 && touch_layout_set(k, v)); }
        for (int i = 0; i < n; i++) OK(touch_layout_line(i, l, sizeof l) && !strcmp(l, keep[i]));
        static const char *no[] = { "", "right", "right 0.1 bottom 0.2", "right 0.1 bottom 0.2 0", "up 0.1 bottom 0.2 1", "right nan bottom 0.2 1", "right 0.1 bottom 0.2 1 x" };
        for (int i = 0; i < 7; i++) OK(!touch_layout_set("touch_a", no[i]));
        OK(!touch_layout_set("touch_controls", "auto") && !touch_layout_set("respawn", "limited"));
        /* sizes stop at 0.6 and 2; reset */
        touch_edit(1);
        for (int i = 0; i < 30; i++) TAP(tx, ty - 0.09f * h);
        OK(touch_layout_line(2, l, sizeof l) && !strncmp(l, "touch_a ", 8) && strstr(l, " 2.0"));
        for (int i = 0; i < 30; i++) TAP(tx - 0.38f * h, ty - 0.09f * h);
        OK(touch_layout_line(2, l, sizeof l) && strstr(l, " 0.6"));
        TAP(tx - 0.38f * h, ty + 0.17f * h); OK(!touch_layout_line(0, l, sizeof l));
        touch_edit(0);
    }
    printf(bad ? "%d FAILED\n" : "touch: all checks passed\n", bad);
    return bad != 0;
}
