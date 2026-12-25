/* PAL Weapons of Justice GAMEGYRO, ordinary digital gunship slide.
 * The disc uses signed integer division toward zero at each of these stages. */
#ifndef GP_STRAFE_MOTION_H
#define GP_STRAFE_MOTION_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static inline int gp_strafe_approach(int value, int target, int step) {
    if (value < target) return (int64_t)target - value > step ? value + step : target;
    return (int64_t)value - target > step ? value - step : target;
}

static inline int gp_strafe_bank(int command) {
    return 3078 * command / 400;
}

static inline int gp_strafe_damp(int value, int divisor) {
    value -= value / divisor;
    return value > -divisor && value < divisor ? 0 : value;
}

static inline void gp_strafe_tick(int *command, int direction, int thrust,
                                  int16_t base_bank, int32_t local[3]) {
    *command = direction ? gp_strafe_approach(*command, -400 * direction, 20)
                         : 95 * *command / 100;
    const int bank = gp_strafe_bank(*command);
    const int magnitude = abs(5000 * bank / 3078);
    const int angle = (int16_t)(base_bank + bank);
    /* All 1,025 PAL quarter-wave entries equal round(4096*sin(i*pi/2048)).
       The game takes the absolute angle before it drops its four low bits. */
    const double radians = (abs(angle) >> 4) * (6.28318530717958647692 / 4096);
    const int cosine = (int)lround(4096 * cos(radians));
    const int sine = (int)lround(4096 * sin(radians));
    const int target_side = (angle < 0 ? magnitude : -magnitude) * cosine / 4096;
    const int target_up = magnitude * sine / 4096;
    local[0] = gp_strafe_damp(local[0], thrust ? 8 : 32);
    if (thrust) local[1] = gp_strafe_damp(local[1], 16);
    else local[2] = gp_strafe_damp(local[2], 32);
    local[0] = gp_strafe_approach(local[0], target_side, abs(*command));
    local[1] = gp_strafe_approach(local[1], target_up, abs(*command));
}
#endif
#ifndef GP_STRAFE_BINDING_POLICY_H
#define GP_STRAFE_BINDING_POLICY_H
/* OEM editor stores 0xff when displacing a mapping. C055 codec persists this
   as KEY_NONE, because native UNAVAILABLE serialization resets the whole map. */
#define GP_KEY_UNBOUND 0xffu
static inline unsigned gp_strafe_sanitize_keys(unsigned *keys,unsigned left,unsigned right) {
    static const unsigned masks[14]={0x400,0x1000,1,2,0x10,0x100,0x20,4,0x80,0x40,8,0x2000,0x8000,0x10000};
    unsigned removed=0;
    for(unsigned i=0;i<14;++i) {
        if((left && left!=GP_KEY_UNBOUND && keys[i]==left) ||
           (right && right!=GP_KEY_UNBOUND && keys[i]==right)) {
            keys[i]=GP_KEY_UNBOUND;removed|=masks[i];
        }
    }
    return removed;
}
/* A fresh ordinary-flight sample seeds blocks; held menu/pause inputs require
   release. Poll failures suppress mouse only and cannot unblock held buttons. */
struct gp_strafe_binding_gate { unsigned blocked_keys,blocked_mouse; int rearm,mouse_rearm; };
static inline int gp_strafe_gate_step(struct gp_strafe_binding_gate *s,
        unsigned keys,unsigned mouse,int valid,int allowed) {
    if(!allowed) {s->rearm=s->mouse_rearm=1;return 0;}
    if(s->rearm) {
        s->blocked_keys=keys;s->blocked_mouse=valid?mouse:0;
        s->mouse_rearm=!valid;s->rearm=0;return 0;
    }
    s->blocked_keys&=keys;
    if(valid) {
        if(s->mouse_rearm) {s->blocked_mouse=mouse;s->mouse_rearm=0;}
        else s->blocked_mouse&=mouse;
    }
    unsigned held=(keys&~s->blocked_keys)|(valid?(mouse&~s->blocked_mouse):0);
    return !!(held&2)-!!(held&1);
}
#endif
