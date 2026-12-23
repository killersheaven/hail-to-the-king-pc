/* Self-test for respawn.c. Needs a room-script file from your own disc; respawn_sim.py takes it
 * from there, runs this and then plays the waves.
 * cc -I ../runtime respawn_test.c ../runtime/respawn.c -o respawn_test
 * ./respawn_test LEVELA.JDC patched.JDC */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "respawn.h"
static int bad;
static void check(const char *what, int ok) { if (!ok) { printf("FAIL %s\n", what); bad++; } }
int main(int argc, char **argv) {
    if (argc != 3) { printf("usage: respawn_test <LEVELA.JDC or LEVELB.JDC> <patched copy>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f);
    uint8_t *a = malloc(n), *b = malloc(n), *c = malloc(n);
    if (!a || !b || !c || fread(a, 1, n, f) != n) return 2;
    fclose(f);
    memcpy(b, a, n);
    check("off by default", respawn_limit == 0 && respawn_patch(b, n) == 0 && !memcmp(a, b, n));
    respawn_limit = 1;
    check("one place changes", respawn_patch(b, n) == 1);
    size_t first = n, last = 0, i;
    for (i = 0; i < n; i++) if (a[i] != b[i]) { if (first == n) first = i; last = i; }
    check("only the block changes", first < n && last - first < 85);
    check("a second read changes nothing more", respawn_patch(b, n) == 0);
    /* the game may read the file a few sectors at a time: the block lies inside one sector */
    memcpy(c, a, n); int k = 0;
    for (i = 0; i < n; i += 2048) k += respawn_patch(c + i, n - i < 2048 ? n - i : 2048);
    check("sector by sector gives the same", k == 1 && !memcmp(b, c, n));
    /* any other code there is left alone */
    memcpy(c, a, n); c[last] ^= 1;
    check("a changed block is left alone", respawn_patch(c, n) == 0);
    /* buffer edges: cut just before, at, and just after the end of the block */
    for (i = 0; i < 200 && last + i < n; i++) { memcpy(c, a, n); (void)respawn_patch(c, last - 60 + i); }
    check("tiny buffers", respawn_patch(c, 0) == 0 && respawn_patch(c, 84) == 0);
    f = fopen(argv[2], "wb"); if (!f || fwrite(b, 1, n, f) != n || fclose(f)) return 2;
    puts(bad ? "respawn: FAILED" : "respawn: patch checks passed");
    return bad != 0;
}
