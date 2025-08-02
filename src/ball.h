#pragma once
#include "math.h"

enum {
    BALL_INACTIVE,
    BALL_HELD_LEFT,
    BALL_HELD_RIGHT,
    BALL_AIRBORNE,
    BALL_JUST_THROWN,   // no collision
};

typedef struct {
    int state;
    Vec pos;
    Vec vel;
    int palette;
} Ball;

#define for_balls   for (Ball *b = &g.balls[0]; b < &g.balls[NBALLS]; b++)
