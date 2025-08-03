#include "anim.h"

void set_position(Thing *t, Vec pos)
{
    t->x.pos = pos.x;
    t->x.vel = FX(0);
    t->x.state = ANIM_STATE_IDLE;
    
    t->y.pos = pos.y;
    t->y.vel = FX(0);
    t->y.state = ANIM_STATE_IDLE;
}
// speedup for smooth

void speed_up_fx(ThingFx *t, fx dest, int time)
{
    fx dx = fx_sub(dest, t->pos);
    t->acc = fx_div(fx_mul(FXi(2), dx), itofx(time*time));
    t->t = time;
    t->dest = dest;
    t->state = ANIM_STATE_SPEEDUP_INF;
}


void go_to_fx(ThingFx *t, fx dest, int time) // and kind?
{
    fx dx = fx_sub(dest, t->pos);   // TODO: what if this is zero?
    if (t->vel.v == 0) { 
        t->acc = fx_div(fx_mul(FXi(4), dx), fx_mul(itofx(time), itofx(time)));
        t->t = time/2;
        t->dest = dest;
        t->state = ANIM_STATE_SPEEDUP;
        t->after = ANIM_STATE_TARGET;
    } else if (fx_sgn(dx) == fx_sgn(t->vel)) {
        // regular
        fx new_t = fx_div(fx_add(dx, dx), t->vel);
        t->t = fxtoi(new_t);
        // so many divides, yuck
        t->dest = dest;
        t->acc = fx_div(fx_neg(t->vel), new_t);
        t->state = ANIM_STATE_TARGET;
        t->after = ANIM_STATE_IDLE;
    } else {
        fx a0 = fx_neg(fx_div(fx_add(t->vel, t->vel), itofx(time)));
        t->acc = a0;
        t->t = time;
        t->dest = dest;
        t->state = ANIM_STATE_TURNAROUND;
        t->after = ANIM_STATE_TARGET;
    }
}

void speed_up(Thing *t, Vec dest, int time)
{
    speed_up_fx(&t->x, dest.x, time);
    speed_up_fx(&t->y, dest.y, time);
}

void go_to(Thing *t, Vec dest, int time)
{
    go_to_fx(&t->x, dest.x, time);
    go_to_fx(&t->y, dest.y, time);
}


void do_thing(ThingFx *t)
{
    if (t->state == ANIM_STATE_IDLE) {
        return;
    }

    t->vel = fx_add(t->vel, t->acc);
    t->pos = fx_add(t->pos, t->vel);

    switch (t->state) {
        case ANIM_STATE_SPEEDUP_INF: {
            if (--t->t <= 0) {
                t->acc = FX(0);
                t->state = ANIM_STATE_COAST;
            }
        } break;
        
        case ANIM_STATE_SPEEDUP: {
            if (--t->t <= 0) {
                go_to_fx(t, t->dest, -1);
            }
        } break;

        case ANIM_STATE_TURNAROUND: {
            if (--t->t <= 0) {
                // turnaround complete
                go_to_fx(t, t->dest, -1);
            }
        } break;

        case ANIM_STATE_TARGET: {
             if (--t->t <= 0) {
                t->acc = FX(0);
                t->vel = FX(0);
                t->pos = t->dest;
                t->state = ANIM_STATE_IDLE;
            }
        } break;
    }
}

Vec get_pos(Thing *t)
{
    return (Vec){
        .x = t->x.pos,
        .y = t->y.pos,
    };
}

void simulate_thing(Thing *t)
{
    do_thing(&t->x);
    do_thing(&t->y);
}

int draw_thing(Thing *t, int i)
{
    // point
    oam_mem[i++] = (OBJ_ATTR){
        .attr0 = ATTR0_Y(fxtoi(t->y.pos)) | ATTR0_TALL | ATTR0_8BPP,
        .attr1 = ATTR1_X(fxtoi(t->x.pos)) | ATTR1_SIZE_64,
        .attr2 = ATTR2_ID((72)*2) | ATTR2_PRIO(0),
    };

    return i;
};
