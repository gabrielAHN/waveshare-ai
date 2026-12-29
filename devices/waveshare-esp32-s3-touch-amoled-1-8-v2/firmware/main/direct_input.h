#pragma once
#include "sparkles.h"
#include "adapter.h"
/* Shared only under the owner's mutex. Poller alone writes; renderer copies.
 * No render/DMA resources in the input clock. */
typedef struct {
 sparkles_state scene;
 int64_t stamp_us,max_interval_us;
 unsigned samples,errors,edges;
 bool down;
} direct_input;
/* CST816S at 100 Hz: mid-press the controller now and then answers one poll with no point, and it
 * reports no point at all on release. Unfiltered, a dropout ended the press: a slow page scroll became
 * two short drags plus a stray tap, and a button press re-armed. Up to TOUCH_HOLD_POLLS missing polls
 * keep the press at its last point (20 ms at 100 Hz, below any real lift-and-tap). */
#define TOUCH_HOLD_POLLS 2
typedef struct { bool down; int misses, x, y; } touch_debounce;
static inline bool touch_debounce_step(touch_debounce *d, bool contact, int x, int y, int *out_x, int *out_y) {
 if (contact) { d->down = true; d->misses = 0; d->x = x; d->y = y; }
 else if (d->down && ++d->misses > TOUCH_HOLD_POLLS) d->down = false;
 *out_x = d->x; *out_y = d->y;
 return d->down;
}
static inline void direct_sample(direct_input *s,int64_t now,bool contact,unsigned x,unsigned y){
 if(now<s->stamp_us)return;
 int64_t elapsed=now-s->stamp_us;
 if(s->samples&&elapsed>s->max_interval_us)s->max_interval_us=elapsed;
 bool down=contact&&x<SPARKLES_W&&y<SPARKLES_H;
 if(down!=s->down)++s->edges;
 float dt=elapsed/1000000.f,prior=s->scene.strength;
 sparkles_advance(&s->scene,dt,x*(2.f/(SPARKLES_W-1))-1,y*(2.f/(SPARKLES_H-1))-1,down);
 /* A finger's effect on what is near it comes in ~0.2 s and goes in ~0.36 s. */
 if(down)s->scene.strength=prior+(1-prior)*(1-expf(-dt*5));
 s->stamp_us=now;s->down=down;++s->samples;
}
