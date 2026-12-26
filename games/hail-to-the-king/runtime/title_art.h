#pragma once
#include <stdint.h>
/* Exact title/menu texture identity confirmed on the supported USA player's
 * disc. Only an identity is stored; the image itself is never shipped. */
#define TITLE_ART_HASH 0x3BA3ED33C3D7FC12ull
static inline int title_art_factor(unsigned w,unsigned h,uint64_t hash,
                                   int hd,int ui,unsigned updates,int render_h,int mobile) {
    if(w!=512||h!=256||hash!=TITLE_ART_HASH||!hd||!ui||updates>3)return 0;
    return !mobile && render_h>960 ? 4 : 2;
}
