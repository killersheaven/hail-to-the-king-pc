#include <assert.h>
#include <stdio.h>
#include "overlay_chord.h"
#include "touch.h"
maple_pad_t maple_pad;
static maple_pad_t input(int l,int r,int b) { return (maple_pad_t){b,r,l,128,128}; }
int main(void) {
    overlay_chord_t c={0}; maple_pad_t p=input(191,255,MAPLE_START|MAPLE_A);
    assert(!overlay_chord_step(&c,&p) && p.ltrig==191 && (p.buttons&MAPLE_START));
    p=input(192,192,MAPLE_START|MAPLE_A); assert(overlay_chord_step(&c,&p) && p.buttons==MAPLE_A && !p.ltrig && !p.rtrig);
    p=input(255,255,MAPLE_START); assert(!overlay_chord_step(&c,&p) && p.buttons==0);
    p=input(100,0,0); assert(!overlay_chord_step(&c,&p) && c.latched);
    p=input(64,64,0); assert(!overlay_chord_step(&c,&p) && !c.latched);
    p=input(255,255,0); assert(!overlay_chord_step(&c,&p) && p.ltrig==255);
    p=input(255,255,MAPLE_START); assert(overlay_chord_step(&c,&p));
    p=input(0,0,0); assert(!overlay_chord_step(&c,&p) && !c.latched);
    touch_set_size(2400,1080); touch_set_mode(TOUCH_ON);
    touch_finger(1,1,.160f*1080/2400,.095f);
    touch_finger(2,1,1-.160f*1080/2400,.095f);
    touch_finger(3,1,.5f,1-.0725f);
    p=input(0,0,0); p.buttons|=touch_buttons(&p.ltrig,&p.rtrig);
    assert(p.ltrig==255 && p.rtrig==255 && (p.buttons&MAPLE_START));
    assert(overlay_chord_step(&c,&p));
    touch_modal_clear(); assert(!touch_finger_known(1));
    p=input(0,0,0); p.buttons|=touch_buttons(&p.ltrig,&p.rtrig);
    assert(!p.buttons && !p.ltrig && !p.rtrig && !overlay_chord_step(&c,&p));
    assert(touch_menu_hit(.5f,.39f)==0 && touch_menu_hit(.5f,.53f)==1 && touch_menu_hit(.5f,.67f)==2);
    assert(touch_menu_hit(.1f,.39f)==-1 && touch_menu_hit(.5f,.2f)==-1);
    int w,h,d; assert(touch_menu_image(&w,&h,&d,0,0,TOUCH_ON) && d && w==1200 && h==540);
    assert(touch_menu_image(&w,&h,&d,0,0,TOUCH_ON) && !d);
    touch_modal_clear(); assert(touch_menu_image(&w,&h,&d,0,0,TOUCH_ON) && d);
    touch_modal_clear(); assert(touch_image(&w,&h,&d) && d);
    unsigned held=0;
    assert(overlay_exit_event(&held,1,1,0,1) && held==1);
    assert(!overlay_exit_event(&held,1,1,1,0));
    assert(!overlay_exit_event(&held,1,1,0,0));
    assert(!overlay_exit_event(&held,1,0,0,0) && held==0);
    assert(overlay_exit_event(&held,1,1,0,0));
    assert(overlay_exit_event(&held,2,1,0,1) && held==2);
    assert(!overlay_exit_event(&held,2,1,1,0));
    assert(!overlay_exit_event(&held,2,0,0,0) && held==0);
    assert(overlay_exit_event(&held,2,1,0,0));
    assert(overlay_touch_fallback(TOUCH_OFF,0,1)==TOUCH_AUTO);
    assert(overlay_touch_fallback(TOUCH_OFF,1,1)==TOUCH_OFF);
    assert(overlay_touch_fallback(TOUCH_OFF,0,0)==TOUCH_OFF);
    assert(overlay_touch_fallback(TOUCH_ON,0,1)==TOUCH_ON);
    touch_set_mode(TOUCH_OFF); touch_modal_clear();
    assert(touch_menu_image(&w,&h,&d,1,0,TOUCH_OFF) && d);
    touch_modal_clear(); assert(!touch_image(&w,&h,&d) && d);
    touch_set_mode(TOUCH_AUTO); touch_shown_at_start(1);
    assert(touch_image(&w,&h,&d) && d);
    puts("overlay chord / touch / menu cache: PASS");
}
