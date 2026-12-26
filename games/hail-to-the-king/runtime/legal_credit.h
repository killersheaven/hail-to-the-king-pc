#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "legal_credit_mask.h"
#include "legal_redraw_mask.h"
#define LEGAL_SHEET_HASH 0x33522E637940C0F6ull
static inline int legal_credit_probe(unsigned w,unsigned h,unsigned updates) { return updates<=3||(w==512&&h==256); }
static inline int legal_credit_exact(unsigned w,unsigned h,uint64_t hash) { return w==512&&h==256&&hash==LEGAL_SHEET_HASH; }
/* Only called for exact recognized original legal texture. Check a complete
 * rectangle plus one source-pixel margin for exact background equality.
 * No original nonbackground pixels can be overwritten. Blank texture must
 * be opaque enough to show ink with unchanged source alpha. */
static inline int legal_credit_blank(const uint32_t *px,int w,int h,int shift) {
    if (!px||w!=512||h!=256||shift<0)return 0;
    int x0=LEGAL_CREDIT_X/4-1,x1=(LEGAL_CREDIT_X+LEGAL_CREDIT_W+3)/4+1;
    int y0=LEGAL_CREDIT_Y/4+shift-1,y1=(LEGAL_CREDIT_Y+LEGAL_CREDIT_H+3)/4+shift+1;
    if(x0<0||x1>320||y0<0||y1>240)return 0;
    uint32_t bg=px[5*w+5];
    if((bg>>24)!=255)return 0;
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)if(px[y*w+x]!=bg)return 0;
    return 1;
}
static inline uint32_t legal_credit_blend(uint32_t bg,unsigned a) {
    unsigned r=((bg&255)*(255-a)+200*a+127)/255;
    unsigned g=(((bg>>8)&255)*(255-a)+24*a+127)/255;
    unsigned b=(((bg>>16)&255)*(255-a)+20*a+127)/255;
    return (bg&0xff000000u)|(b<<16)|(g<<8)|r;
}
static inline uint32_t *legal_credit_build(const uint32_t *px,int w,int h,int *used_shift) {
    static const int shifts[]={0,8,12,16};
    int shift=-1;
    if(used_shift)*used_shift=-1;
    for(unsigned i=0;i<sizeof shifts/sizeof shifts[0];i++)if(legal_credit_blank(px,w,h,shifts[i])){shift=shifts[i];break;}
    if(shift<0)return NULL;
    size_t ww=(size_t)w*4,hh=(size_t)h*4;
    uint32_t *out=malloc(ww*hh*sizeof *out);
    if(!out)return NULL;
    for(size_t y=0;y<hh;y++)for(size_t x=0;x<ww;x++)out[y*ww+x]=px[(y/4)*w+x/4];
    for(int y=0;y<LEGAL_CREDIT_H;y++)for(int x=0;x<LEGAL_CREDIT_W;x++){
        unsigned a=legal_credit_alpha[y*LEGAL_CREDIT_W+x];
        if(a){size_t i=(LEGAL_CREDIT_Y+shift*4+y)*ww+LEGAL_CREDIT_X+x;out[i]=legal_credit_blend(out[i],a);}
    }
    if(used_shift)*used_shift=shift;
    return out;
}
/* Prior HD rights-screen layout, produced entirely from licensed font glyphs.
 * Only the exact recognized USA disc image is eligible; the underlying alpha
 * and every pixel outside the visible 320x240 image are retained. */
static inline uint32_t *legal_redraw_build(const uint32_t *px,int w,int h,uint64_t hash) {
    if (!px || !legal_credit_exact(w,h,hash)) return NULL;
    uint32_t bg=px[5*w+5];
    if ((bg>>24)!=255) return NULL;
    size_t ww=(size_t)w*4, hh=(size_t)h*4;
    uint32_t *out=malloc(ww*hh*sizeof *out);
    if(!out)return NULL;
    for(size_t y=0;y<hh;y++)for(size_t x=0;x<ww;x++)out[y*ww+x]=px[(y/4)*w+x/4];
    size_t pos=0;
    for(size_t r=0;r<sizeof legal_redraw_runs/sizeof legal_redraw_runs[0];r++){
        uint32_t run=legal_redraw_runs[r], count=run>>9, a=run&255u, red=(run>>8)&1u;
        if(!count || count>LEGAL_REDRAW_W*(size_t)LEGAL_REDRAW_H-pos){free(out);return NULL;}
        unsigned ir=red?200u:232u,ig=red?24u:232u,ib=red?20u:228u;
        unsigned rr=((bg&255)*(255-a)+ir*a+127)/255;
        unsigned gg=(((bg>>8)&255)*(255-a)+ig*a+127)/255;
        unsigned bb=(((bg>>16)&255)*(255-a)+ib*a+127)/255;
        uint32_t rgb=rr|(gg<<8)|(bb<<16);
        while(count--){size_t i=(pos/LEGAL_REDRAW_W)*ww+pos%LEGAL_REDRAW_W;out[i]=(out[i]&0xff000000u)|rgb;pos++;}
    }
    if(pos!=LEGAL_REDRAW_W*(size_t)LEGAL_REDRAW_H){free(out);return NULL;}
    return out;
}

/* Dedicated text-only fallback footer outside original framebuffer. */
enum { LEGAL_FOOTER_W=1280, LEGAL_FOOTER_H=48 };
static inline uint32_t *legal_credit_footer(void) {
    uint32_t *p=malloc((size_t)LEGAL_FOOTER_W*LEGAL_FOOTER_H*sizeof *p);
    if(!p)return NULL;
    for(size_t i=0;i<(size_t)LEGAL_FOOTER_W*LEGAL_FOOTER_H;i++)p[i]=0xff101010u;
    int y0=(LEGAL_FOOTER_H-LEGAL_CREDIT_H)/2;
    for(int y=0;y<LEGAL_CREDIT_H;y++)for(int x=0;x<LEGAL_CREDIT_W;x++){
        unsigned a=legal_credit_alpha[y*LEGAL_CREDIT_W+x];
        if(a){size_t i=(y0+y)*LEGAL_FOOTER_W+LEGAL_CREDIT_X+x;p[i]=legal_credit_blend(p[i],a);}
    }
    return p;
}
