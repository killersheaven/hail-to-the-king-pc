#include <assert.h>
#include <stdio.h>
#include "reset_policy.h"
#include "overlay_settings.h"
int main(void) {
    reset_save_guard_t g={0}; assert(reset_save_allowed(&g,0));
    reset_save_begin(&g); assert(!reset_save_allowed(&g,9999999999ull));
    reset_save_end(&g,100); assert(!reset_save_allowed(&g,99));
    assert(!reset_save_allowed(&g,100)); assert(!reset_save_allowed(&g,100+RESET_SAVE_QUIET_NS-1));
    assert(reset_save_allowed(&g,100+RESET_SAVE_QUIET_NS));
    reset_save_begin(&g); assert(!reset_save_allowed(&g,100+RESET_SAVE_QUIET_NS));
    reset_save_end(&g,100+RESET_SAVE_QUIET_NS); assert(!reset_save_allowed(&g,100+RESET_SAVE_QUIET_NS));
    int pending=-1; assert(os_risky(OS_RESET_GAME)); assert(!os_restart(OS_RESET_GAME));
    assert(os_confirm_step(OS_RESET_GAME,&pending,1)==0); assert(os_confirm_step(OS_RESET_GAME,&pending,0)==-1);
    assert(os_confirm_step(OS_RESET_GAME,&pending,1)==1&&pending==-1);
    puts("Reset confirmation and VMU recent/in-progress guard PASS");
}
