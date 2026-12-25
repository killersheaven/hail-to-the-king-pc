#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "touch.h"
#include "overlay_settings.h"
#include "maple.h"
maple_pad_t maple_pad;
int png_write(const char *,const uint8_t *,int,int,int);
int main(void) {
    int seen[NROWS]={0}, keyseen[11]={0};
    for(int pg=0;pg<OS_PAGE_COUNT;pg++) {
        const os_page_t *p=&os_pages[pg]; assert(p->count>=1&&p->count<=5);
        for(int row=0;row<p->count;row++) {
            int id=p->id[row]; if(id<NROWS) ++seen[id];
            if(id>=OS_KEY0&&id<=OS_KEY_LAST)++keyseen[id-OS_KEY0];
            assert(os_row_hit(.5f,.27f+.105f*row,p->count)==row);
        }
        assert(os_row_hit(.01f,.27f,p->count)==-1);
        assert(os_row_hit(.17f,.87f,p->count)==OS_PREV);
        assert(os_row_hit(.5f,.87f,p->count)==OS_RESUME);
        assert(os_row_hit(.82f,.87f,p->count)==OS_NEXT);
    }
    for(int i=0;i<NROWS;i++)assert(seen[i]==1);
    for(int i=0;i<11;i++)assert(keyseen[i]==1);
    assert(os_move(0,-1,OS_PAGE_COUNT)==OS_PAGE_COUNT-1);
    assert(os_move(OS_PAGE_COUNT-1,1,OS_PAGE_COUNT)==0);
    assert(os_move(0,-1,3)==2&&os_move(2,1,3)==0);
    assert(os_pc_only(R_DISPLAY)&&os_pc_only(R_MONITOR)&&os_pc_only(R_WINDOW));
    assert(!os_pc_only(R_ASPECT)&&!os_restart(R_ASPECT)&&!os_restart(R_TOUCH));
    assert(os_restart(R_SLOTS)&&os_restart(OS_SOUND)&&os_restart(R_SAVE_FREE)&&os_restart(R_FILTER));
    int pending=-1;
    assert(os_confirm_step(R_SAVE_FREE,&pending,1)==0&&pending==R_SAVE_FREE);
    assert(os_confirm_step(R_SAVE_FREE,&pending,0)==-1&&pending==R_SAVE_FREE);
    assert(os_confirm_step(R_SAVE_FREE,&pending,1)==1&&pending==-1);
    assert(os_confirm_step(R_SLOTS,&pending,1)==0&&pending==R_SLOTS);
    assert(os_confirm_step(R_RESPAWN,&pending,1)==0&&pending==R_RESPAWN);
    assert(os_confirm_step(R_ASPECT,&pending,1)==1&&pending==-1);
    for(int c=0;c<64;c++) {
        int a=os_change_cheat(c,R_SAVE_TAPE), b=os_change_cheat(c,R_SAVE_FREE);
        assert((a&48)!=48&&(b&48)!=48);
        assert((a&15)==(c&15)&&(b&15)==(c&15));
    }
    assert(os_next_slots(0,2)==6&&os_next_slots(6,2)==2&&os_next_slots(0,6)==2);
    touch_set_size(2400,1080); touch_set_mode(TOUCH_ON);touch_modal_clear();
    os_view_t v={0};v.page=0;v.count=5;v.selected=0;
    strcpy(v.title,"PAUSED - Display 1 (1/9)");strcpy(v.status,"[NEXT] means restart required");
    strcpy(v.detail,"D-pad: rows / value   L/R: page   A: select   B: resume");
    const char *labels[]={"Display","Monitor","Window size","Render resolution","Aspect ratio"};
    const char *values[]={"PC only","PC only","PC only","Auto (match screen)","4:3 (original)"};
    for(int i=0;i<5;i++){strcpy(v.label[i],labels[i]);strcpy(v.value[i],values[i]);v.disabled[i]=i<3;}
    int w,h,d;const uint8_t *img=touch_settings_image(&w,&h,&d,&v);assert(img&&d&&w==1200&&h==540);
    assert(png_write("overlay_settings_synthetic.png",img,w,h,0));
    assert(touch_settings_image(&w,&h,&d,&v)&&!d);
    v.selected=3;assert(touch_settings_image(&w,&h,&d,&v)&&d);
    touch_modal_clear();assert(touch_image(&w,&h,&d)&&d);
    puts("overlay settings: 20 launcher rows, 11 bindings, paging/hit/cancel/confirm/slots/64 cheat masks/raster PASS");
}
