/* Self-test for saveany.c. Needs a room-script file from your own disc.
 * cc -I ../runtime saveany_test.c ../runtime/saveany.c -o saveany_test
 * ./saveany_test LEVELA.JDC */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "saveany.h"
static int bad;
static void check(const char *what, int ok) { if (!ok) { printf("FAIL %s\n", what); bad++; } }
static size_t changed(const uint8_t *a, const uint8_t *b, size_t n) { size_t k = 0; for (size_t i = 0; i < n; i++) k += a[i] != b[i]; return k; }
int main(int argc, char **argv) {
    if (argc != 2) { printf("usage: saveany_test <LEVELA.JDC or LEVELB.JDC>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f);
    uint8_t *a = malloc(n), *b = malloc(n), *c = malloc(n);
    if (!a || !b || !c || fread(a, 1, n, f) != n) return 2;
    fclose(f);
    memcpy(b, a, n);
    check("off by default", save_anywhere == SAVE_AT_CHESTS && saveany_patch(b, n) == 0 && !memcmp(a, b, n));
    for (save_anywhere = SAVE_ANYWHERE_TAPE; save_anywhere <= SAVE_ANYWHERE_FREE; save_anywhere++) {
        const int want = save_anywhere == SAVE_ANYWHERE_TAPE ? 9 : 13;
        memcpy(b, a, n);
        check("number of edits", saveany_patch(b, n) == want);
        check("only a few bytes change", changed(a, b, n) > 0 && changed(a, b, n) <= 45);
        check("a second read changes nothing more", saveany_patch(b, n) == 0);
        /* a sector at a time with its neighbours, keeping only the middle one, as bios_hle.c does */
        uint8_t *ram = calloc(1, n + 6144), w[6144]; if (!ram) return 2;
        for (size_t i = 0; i < n; i += 2048) {
            memset(w, 0, sizeof w);
            for (size_t k = 0; k < sizeof w; k++) if (i + k >= 2048 && i + k - 2048 < n) w[k] = a[i + k - 2048];
            saveany_patch(w, sizeof w); memcpy(ram + i, w + 2048, 2048);
        }
        check("sector by sector gives the same", !memcmp(ram, b, n));
        free(ram);
        /* any other code there is left alone */
        size_t at = 0; while (a[at] == b[at]) at++;
        memcpy(c, a, n); c[at] ^= 1;
        check("a changed method is left alone", saveany_patch(c, n) < want);
        check("tiny buffers", saveany_patch(c, 0) == 0 && saveany_patch(c, 63) == 0);
    }
    puts(bad ? "saveany: FAILED" : "saveany: all checks passed");
    return bad != 0;
}
