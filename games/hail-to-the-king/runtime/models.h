#pragma once
#include <stdint.h>
typedef struct { char file[16]; uint32_t type; } model_ent;
typedef struct { float p[3], n[3], uv[2]; float bp[3], bn[3]; uint16_t bone; } model_vert;   /* p, n: posed; bp, bn: relative to the bone */
typedef struct { int nv, nt, primary; uint16_t bone0; model_vert *v; uint16_t *idx; } model_part;   /* primary: first part for its bones (alternates follow) */
#define MODEL_MAXPARTS 32
typedef struct { int frames; const float *curve; } model_clip;   /* curve: into model_t.anim */
typedef struct {
    int nparts, body;
    model_part parts[MODEL_MAXPARTS];
    float center[3], radius, height;
    uint32_t *tex; int tw, th;      /* RGBA, or NULL */
    int nbones; float (*rest)[16]; int *parent;      /* the skeleton: rest-pose local matrices */
    int nclips; model_clip *clips; uint8_t *anim;    /* the character's animations (0 if it has none) */
} model_t;
int models_scan(model_ent *out, int max);   /* characters on the disc */
model_t *model_load(const model_ent *e);
void model_pose(model_t *m, int clip, float frame);   /* poses the vertices; clip < 0: the rest pose */
void model_free(model_t *m);
