/* Duck TrueMotion 2X movies in .AVI files (tm2x.c). */
#ifndef TM2X_H
#define TM2X_H
#include <stddef.h>
#include <stdint.h>
typedef struct tm2x_t tm2x_t;
tm2x_t *tm2x_open(uint8_t *avi, size_t n);         /* takes over the malloc'ed file; NULL (file still yours) if it isn't TM2X */
int tm2x_next(tm2x_t *t);                          /* 1 = next picture ready, -1 = damaged frame (last picture kept), 0 = end */
void tm2x_rgba(const tm2x_t *t, uint8_t *out);     /* the current picture, width * height * 4 bytes */
int tm2x_width(const tm2x_t *t);
int tm2x_height(const tm2x_t *t);
double tm2x_fps(const tm2x_t *t);
void tm2x_close(tm2x_t *t);
#endif
