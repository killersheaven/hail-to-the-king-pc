/* Offline regression: synthesize reads; no game data or emulator needed. */
#include <stdio.h>
#include <string.h>
#include "saveany.h"
static uint32_t fail_at = UINT32_MAX;
static int calls;
static int mock_read(uint32_t fad, uint8_t *dst) {
    calls++;
    memset(dst, (uint8_t)fad, 2048);
    return fad != fail_at;
}
int main(void) {
    uint8_t ctx[5 * 2048];
    if (!saveany_read_context(ctx, 100, 3, mock_read) || calls != 5 || ctx[0] != 99 || ctx[2048] != 100 || ctx[8192] != 103) return 1;
    fail_at = 101; calls = 0;
    if (saveany_read_context(ctx, 100, 3, mock_read) || calls != 3) return 2;
    fail_at = 99; calls = 0;
    if (saveany_read_context(ctx, 100, 3, mock_read) || calls != 1) return 3;
    fail_at = 103; calls = 0;
    if (saveany_read_context(ctx, 100, 3, mock_read) || calls != 5) return 4;
    fail_at = UINT32_MAX; calls = 0;
    if (saveany_read_context(ctx, UINT32_MAX, 1, mock_read) || calls) return 5;
    puts("save-anywhere sector-read guard ok");
    return 0;
}
