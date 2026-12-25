#pragma once
#include <stdint.h>
/* On-screen touch controls: a Dreamcast pad drawn over the picture (Android phones,
 * PC touch screens). touch.c holds the layout, the hit tests and the drawing; the
 * platform layer feeds it finger events and ORs its buttons into the pad. */
enum { TOUCH_OFF, TOUCH_ON, TOUCH_AUTO };
void touch_set_mode(int mode);              /* TOUCH_AUTO: shown after the last touch, hidden after a key or pad button */
void touch_set_style(int prompts);          /* 0 Dreamcast, 1 Xbox, 2 PlayStation, 3 Switch: labels and colours */
void touch_set_size(int w, int h);          /* window size in pixels */
void touch_finger(int64_t id, int down, float x, float y);   /* x, y 0..1 of the window; down: 1 down/move, 0 up */
void touch_physical_input(void);            /* a key or pad button was used: auto mode hides the overlay */
void touch_shown_at_start(int on);          /* auto mode: start visible (Android without a controller) */
int  touch_visible(void);
uint16_t touch_buttons(uint8_t *ltrig, uint8_t *rtrig);   /* MAPLE_* bits; triggers raised to 255 while held */
int  touch_stick(uint8_t *jx, uint8_t *jy);   /* 1 while a finger holds the analog stick; axes 0..255, 128 = centre */
/* The layout: every control has its place and size, which the player can change. Places count from
 * the nearest side of the window, so a layout made on one screen fits another. In settings.ini:
 *   touch_a = right 0.225 bottom 0.295 1.0      side and distance (1 = the shorter side of the
 *   touch_opacity = 0.7                         window), top/bottom and distance, then the size */
#include <stddef.h>
void touch_layout_reset(void);
int  touch_layout_set(const char *key, const char *value);   /* 1: a layout key, understood */
int  touch_layout_line(int i, char *out, size_t n);          /* the i-th changed line; 0 when there are no more */
void touch_edit(int on);                    /* the editor: fingers move the controls and press nothing */
int  touch_editing(void);                   /* 0 again once Done was tapped */
/* the overlay as premultiplied RGBA, top row first; *dirty is set when it changed since the last call */
const uint8_t *touch_image(int *w, int *h, int *dirty);

/* Host-only in-game menu: bypass the gameplay pad, including when touch is off. */
void touch_modal_clear(void);
const uint8_t *touch_menu_image(int *w, int *h, int *dirty, int selected, int stretch, int touch_mode);
int touch_menu_hit(float x, float y);
int touch_finger_known(int64_t id);

#include "overlay_settings.h"
const uint8_t *touch_settings_image(int *w,int *h,int *dirty,const os_view_t *view);
