#pragma once
#include "option_rows.h"
enum { OS_SOUND = NROWS, OS_RESET_KEYS, OS_RESET_GAME, OS_KEY0, OS_KEY_LAST=OS_KEY0+10 };
enum { OS_MAX_ROWS=5, OS_PAGE_KEYS=3, OS_PREV=-2, OS_NEXT=-3, OS_RESUME=-4 };
typedef struct { const char *name; int count, id[OS_MAX_ROWS]; } os_page_t;
static const os_page_t os_pages[] = {
    {"Display 1",5,{R_DISPLAY,R_MONITOR,R_WINDOW,R_RENDER,R_ASPECT}},
    {"Display 2",3,{R_FILTER,R_HD,R_UI}},
    {"Controls",4,{R_KEYS,R_PROMPTS,R_TOUCH,R_LAYOUT}},
    {"Keyboard 1",5,{OS_KEY0,OS_KEY0+1,OS_KEY0+2,OS_KEY0+3,OS_KEY0+4}},
    {"Keyboard 2",5,{OS_KEY0+5,OS_KEY0+6,OS_KEY0+7,OS_KEY0+8,OS_KEY0+9}},
    {"Keyboard 3",2,{OS_KEY0+10,OS_RESET_KEYS}},
    {"Game / audio",4,{R_SLOTS,R_RESPAWN,OS_SOUND,OS_RESET_GAME}},
    {"Cheats",4,{R_IMMORTAL,R_AMMO,R_FUEL,R_BLADE}},
    {"Save anywhere",2,{R_SAVE_TAPE,R_SAVE_FREE}},
};
enum { OS_PAGE_COUNT=sizeof os_pages/sizeof os_pages[0] };
static inline int os_pc_only(int id) { return id==R_DISPLAY||id==R_MONITOR||id==R_WINDOW; }
static inline int os_restart(int id) {
    return os_pc_only(id)||id==R_FILTER||id==R_HD||id==R_UI||id==R_PROMPTS||
        id==R_SLOTS||id==R_RESPAWN||id==OS_SOUND||(id>=R_IMMORTAL&&id<=R_SAVE_FREE);
}
static inline int os_risky(int id) {
    return id==R_RESPAWN||id==R_SLOTS||(id>=R_IMMORTAL&&id<=R_SAVE_FREE)||id==OS_RESET_KEYS||id==OS_RESET_GAME;
}
/* 0 = show warning, -1 = still awaiting explicit A/tap, 1 = apply. */
static inline int os_confirm_step(int id,int *pending,int explicit_confirm) {
    if (!os_risky(id)) { *pending=-1;return 1; }
    if (*pending!=id) { *pending=id;return 0; }
    if (!explicit_confirm)return -1;
    *pending=-1;return 1;
}
static inline int os_move(int current,int delta,int count) { return (current+delta+count)%count; }
static inline int os_next_slots(int desired,int live) { return (desired?desired:live)>=3?2:6; }
static inline int os_save_cheat(int id) { return id==R_SAVE_TAPE||id==R_SAVE_FREE; }
static inline int os_change_cheat(int current,int id) {
    int bit=1<<(id-R_IMMORTAL);
    if (os_save_cheat(id)) { int on=!(current&bit); current &= ~(3<<(R_SAVE_TAPE-R_IMMORTAL)); return current|(on?bit:0); }
    return current^bit;
}
static inline int os_row_hit(float x,float y,int count) {
    if (y>=.83f&&y<=.91f) { if(x>=.05f&&x<=.30f)return OS_PREV; if(x>=.35f&&x<=.65f)return OS_RESUME; if(x>=.70f&&x<=.95f)return OS_NEXT; }
    if (x<.06f||x>.94f)return -1;
    for (int i=0;i<count;i++) { float dy=y-(.27f+.105f*i); if(dy>=-.047f&&dy<=.047f)return i; }
    return -1;
}
typedef struct {
    int page,selected,count,confirm,capture;
    char title[64], status[96], detail[96];
    char label[OS_MAX_ROWS][48], value[OS_MAX_ROWS][64];
    int disabled[OS_MAX_ROWS];
} os_view_t;
