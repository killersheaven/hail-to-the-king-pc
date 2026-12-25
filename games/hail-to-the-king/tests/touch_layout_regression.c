/* Headless touch state/persistence regression, no rendering, game or SDL. */
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "touch.h"
#include "maple.h"
/* Draw routines not used in this test; satisfy linker without font/assets. */
unsigned char *hdfont_glyph(int cp,float px,int*w,int*h,int*x,int*y){
    (void)cp;(void)px;*w=*h=*x=*y=0;return NULL;
}
float hdfont_advance(int cp,float px){(void)cp;(void)px;return 0;}
static int failures,checks;
#define CHECK(x) do { checks++;if(!(x)){printf("FAIL %d: %s\n",__LINE__,#x);failures++;} } while(0)
static uint16_t buttons(void){uint8_t l=0,r=0;return touch_buttons(&l,&r);}
static void a_down(int id){touch_finger(id,1,(2400.0f-0.225f*1080)/2400,(1080.0f-0.295f*1080)/1080);}
int main(void){
    touch_set_size(2400,1080);touch_layout_reset();touch_set_mode(TOUCH_ON);
    a_down(10);CHECK(buttons()&MAPLE_A);
    touch_set_mode(TOUCH_OFF);CHECK(!buttons());
    touch_finger(10,0,0,0);touch_set_mode(TOUCH_ON);CHECK(!buttons());
    a_down(11);CHECK(buttons()&MAPLE_A);touch_finger(11,0,0,0);CHECK(!buttons());
    /* A stick still held when disabled must not resume after enabling. */
    touch_finger(12,1,(0.215f*1080)/2400,1-0.62f);
    uint8_t x,y;CHECK(touch_stick(&x,&y));touch_set_mode(TOUCH_OFF);
    touch_set_mode(TOUCH_AUTO);touch_shown_at_start(1);CHECK(!touch_stick(&x,&y));CHECK(!buttons());
    touch_layout_reset();
    /* Invalid config must not mutate previous defaults. */
    const char *bad_opacity[]={"inf","-inf","nan","1e9999","2e-9999","0.5 trailing","0.5x",""," "};
    char line[128];
    for(size_t i=0;i<sizeof bad_opacity/sizeof bad_opacity[0];i++){
        CHECK(!touch_layout_set("touch_opacity",bad_opacity[i]));CHECK(!touch_layout_line(0,line,sizeof line));
    }
    const char *bad_parts[]={"right 0.5 bottom 0.5 inf","right 0.5 bottom 0.5 -inf","right 0.5 bottom 0.5 nan",
        "right 0.5 bottom 0.5 1e9999","right 0.5 bottom 0.5 2e-9999","right 0.5 bottom 0.5 1x",
        "right 0.5bottom 0.5 1","right 5 bottom 0.5 1","right 0.5 bottom -5 1",
        "right 0.5 bottom 0.5 -1","right 0.5 middle 0.5 1","right 0.5 bottom 0.5 1 extra"};
    touch_layout_reset();
    for(size_t i=0;i<sizeof bad_parts/sizeof bad_parts[0];i++){
        CHECK(!touch_layout_set("touch_a",bad_parts[i]));CHECK(!touch_layout_line(0,line,sizeof line));
    }
    touch_layout_reset();
    CHECK(touch_layout_set("touch_opacity"," \t0.25 \t"));
    CHECK(touch_layout_set("touch_a","right 0.1250 bottom 0.3750 1.25"));
    CHECK(touch_layout_line(0,line,sizeof line)&&!strcmp(line,"touch_opacity = 0.25"));
    char save[128];CHECK(touch_layout_line(1,save,sizeof save)&&!strcmp(save,"touch_a = right 0.1250 bottom 0.3750 1.25"));
    touch_layout_reset();CHECK(touch_layout_set("touch_opacity","0.25"));
    CHECK(touch_layout_set("touch_a",save+10));
    CHECK(touch_layout_line(1,line,sizeof line)&&!strcmp(line,save));
    char tiny[4]="bad";CHECK(!touch_layout_line(0,tiny,sizeof tiny)&&tiny[0]==0);
    char tiny2[4]="bad";CHECK(!touch_layout_line(1,tiny2,sizeof tiny2)&&tiny2[0]==0);
    CHECK(!touch_layout_line(-1,line,sizeof line));CHECK(!touch_layout_line(2,line,sizeof line));
    /* Preserve ordinary tenths and finite clamping behavior. */
    CHECK(touch_layout_set("touch_opacity","0.6"));
    CHECK(touch_layout_set("touch_a","right 0.125 bottom 0.375 1.2"));
    CHECK(touch_layout_line(0,line,sizeof line)&&!strcmp(line,"touch_opacity = 0.6"));
    CHECK(touch_layout_line(1,line,sizeof line)&&!strcmp(line,"touch_a = right 0.1250 bottom 0.3750 1.2"));
    CHECK(touch_layout_set("touch_opacity","9"));
    CHECK(touch_layout_line(0,line,sizeof line)&&!strcmp(line,"touch_opacity = 1.0"));
    CHECK(touch_layout_set("touch_a","right 0.125 bottom 0.375 0.1"));
    CHECK(touch_layout_line(1,line,sizeof line)&&!strcmp(line,"touch_a = right 0.1250 bottom 0.3750 0.6"));
    printf("touch regression: %d checks, %d failures\n",checks,failures);
    return failures!=0;
}
