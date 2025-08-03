#pragma once
#include <tonc_core.h>
#include "math.h"
// TODO: maybe I should also lerp at the end?
enum {
    ANIM_STATE_IDLE,
    ANIM_STATE_TURNAROUND,
    ANIM_STATE_SPEEDUP,
    ANIM_STATE_TARGET,
    ANIM_STATE_SPEEDUP_INF,
    ANIM_STATE_COAST,
};

typedef struct {
    int duration;
    fx val; // union?
} Keyframe;

typedef struct {    
    //Keyframe *keyframes;
    fx dest;
    int state;
    int after;
    fx pos, vel, acc;
    int t;
} ThingFx;

typedef struct {
    ThingFx x;
    ThingFx y;
} Thing;

void set_position(Thing *t, Vec pos);
//void play_thing(Thing *t, Keyframe keyframes_x[], Keyframe keyframes_y[]);
Vec get_pos(Thing *t);
void go_to(Thing *t, Vec dest, int time);
void simulate_thing(Thing *t);
int draw_thing(Thing *t, int i);
void speed_up(Thing *t, Vec dest, int time);