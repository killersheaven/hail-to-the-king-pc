#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "legal_credit.h"
int main(void) {
    assert(legal_credit_probe(512,256,99)&&!legal_credit_probe(256,256,99)&&legal_credit_probe(256,256,3));
    assert(legal_credit_exact(512,256,LEGAL_SHEET_HASH)&&!legal_credit_exact(256,512,LEGAL_SHEET_HASH)&&!legal_credit_exact(512,256,0));
    uint32_t *p=malloc(512*256*sizeof *p);
    assert(p);
    for(int i=0;i<512*256;i++)p[i]=0xff101010;
    /* Synthetic original rights rows in the upper part of the visible image. */
    for(int y=43;y<200;y++)for(int x=40;x<280;x++)if((x+y)%7==0)p[y*512+x]=0xffeeeeee;
    uint32_t *saved=malloc(512*256*sizeof *p);assert(saved);memcpy(saved,p,512*256*sizeof *p);
    int shift;uint32_t *out=legal_credit_build(p,512,256,&shift);assert(out&&shift==0);
    assert(!memcmp(saved,p,512*256*sizeof *p));
    unsigned changed=0;
    for(int y=0;y<1024;y++)for(int x=0;x<2048;x++){
        uint32_t orig=p[(y/4)*512+x/4];uint32_t now=out[y*2048+x];
        if(now!=orig){
            assert(x>=LEGAL_CREDIT_X&&x<LEGAL_CREDIT_X+LEGAL_CREDIT_W&&y>=LEGAL_CREDIT_Y&&y<LEGAL_CREDIT_Y+LEGAL_CREDIT_H);
            assert((now>>24)==(orig>>24));changed++;
        }
    }
    assert(changed>0);free(out);
    p[204*512+100]=0xffeeeeee;out=legal_credit_build(p,512,256,&shift);assert(out&&shift==8);free(out);
    for(int y=201;y<240;y++)for(int x=40;x<280;x++)p[y*512+x]=0xffeeeeee;
    assert(!legal_credit_build(p,512,256,&shift)&&shift==-1);
    assert(!legal_credit_build(p,320,240,&shift));
    uint32_t *footer=legal_credit_footer();assert(footer);
    unsigned ink=0;for(int i=0;i<LEGAL_FOOTER_W*LEGAL_FOOTER_H;i++){assert((footer[i]>>24)==255);ink+=footer[i]!=0xff101010;}
    assert(ink>0);free(footer);free(saved);free(p);
    puts("legal credit: input preserved, exact placement, guarded fallback shift, blocked strip, separate footer PASS");
}
