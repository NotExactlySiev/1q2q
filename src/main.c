#include <tonc.h>
#include "ball.h"
#include "anim.h"
/*
TODO:

X bring the actual fixed point stuff
- set up hand position constants properly
- have a formula for adjusting gravity without touching the curve

- why aren't things fully symmetric?
- what is the jitter?
- backgroundf
- tutorial messages

*/

u32 dispcnt;

enum {
    HAND_IDLE,
    HAND_GRAB,  // animation, locked
    HAND_MISSED,
    HAND_HOLDING,
    HAND_SHORT_THROW,
    HAND_SHORT_RECOVER,
    HAND_LONG_THROW,
    HAND_LONG_RECOVER,
    // etc...
};

enum {
    DIR_LEFT,
    DIR_RIGHT,
};

typedef struct {
    // state etc
    int state;
    int frame;
    int t;
    // input buffering etc
    bool right;
    Ball *held_ball;    // don't love this

    Thing anim;
} Hand;

#define RADIUS  FX(19*ONE/2)

#define NBALLS  32

enum {
    STATE_MENU,
    STATE_PLAY,
};

struct {
    Ball balls[NBALLS];
    Hand left_hand;
    Hand right_hand;
    int state;
} g;


Ball *new_ball()
{
    for_balls {
        if (b->state == BALL_INACTIVE)
            return b;
    }
    // shouldn't happen?
    return NULL;
}

// TODO: should take fixed
void draw_ball(Ball *ball, int i)
{
    // offset and round
    int x = fxtoi(fx_sub(ball->pos.x, RADIUS));
    int y = fxtoi(fx_sub(ball->pos.y, RADIUS));
    oam_mem[i] = (OBJ_ATTR){
        .attr0 = ATTR0_Y(y & ATTR0_Y_MASK) | ATTR0_SQUARE | ATTR0_8BPP,
        .attr1 = ATTR1_X(x & ATTR1_X_MASK) | ATTR1_SIZE_32,
        .attr2 = ATTR2_ID(0),
    };
};

Ball *get_ball_at_point(Vec point)
{
    for_balls {
        if (b->state != BALL_AIRBORNE) continue;
        fx mag2 = vec_mag2(vec_sub(b->pos, point));
        if (!fx_gt(mag2, FXi(20*20)/*fx_mul(RADIUS, RADIUS)*/)) {
            return b;
        }
    }
    return NULL;
}

int draw_balls(int oam_index)
{
    for (int i = 0; i < NBALLS; i++) {
        Ball *b = &g.balls[i];
        if (b->state != BALL_INACTIVE)
            draw_ball(b, oam_index++);
    }
    return oam_index;
}

// 0.1  4.5     8-9
// 0.2  6.5     6-7
// 0.25 7.2     6 just about right!
// 0.244 7.2    perfect?

// wait, I'm trying to vary a parabola while fixing 3 of its points
// that's literally impossible

// 2 * v0 / G = 60
// v0 = 60 * G / 2
#define G  (0.21)  // adjust this
#define V0  (75.0*G/2.0)

#define ITERS       2

#define GRAVITY     FXf(G/(ITERS*ITERS))
#define MAX_DY      FX(100*ONE)

#define DX_DECAY           FXf(0.055/(ITERS*ITERS))
#define MAX_DX             FXf(1.0/(ITERS))

#define THROW_FORCE_V      FXf(V0/(ITERS))
#define THROW_FORCE_H      FXf(4.05/(ITERS))

// these need more adjusting
#define SHORT_THROW_FORCE_V      FXf(2.75/(ITERS))
#define SHORT_THROW_FORCE_H      FXf(6.0/(ITERS))

// X has to be mirrored for right hand
#define HAND_POINT(x, y)    ((Vec){ hand->right ? FXi(240 - x - 1) : FXi(x), FXi(y) })

#define SPAWN_X         35

#define IDLE_POINT      HAND_POINT(41, 138)
#define CATCH_POINT     HAND_POINT(SPAWN_X, 143)      
#define FAR_POINT       HAND_POINT(14, 148)
#define HOLD_POINT      HAND_POINT(47, 155)
#define SHORT_POINT     HAND_POINT(58, 143)
#define LONG_POINT      HAND_POINT(57, 141)

#define CATCH_DELAY         5
#define WHIFF_DELAY         9
#define SHORT_THROW_WINDOW  8
#define LONG_THROW_DELAY    5
#define SHORT_THROW_DELAY   5
#define LONG_RECOVER_TIME   2
#define SHORT_RECOVER_TIME  8

fx fx_ratio(int a, int b)
{
    return fx_div(itofx(a), itofx(b));
}

Vec vec_lerp(Vec a, Vec b, fx factor)
{
    return vec_add(a, vec_scale(vec_sub(b, a), factor));
}

int draw_hand(Hand *hand, int i)
{
    Vec pos = get_pos(&hand->anim);

    int frame = (hand->state == HAND_HOLDING)
             || (hand->state == HAND_GRAB)
             || (hand->state == HAND_LONG_THROW)
             || (hand->state == HAND_SHORT_THROW)
             || (hand->state == HAND_LONG_RECOVER)
             || (hand->state == HAND_SHORT_RECOVER);
    
    frame = 1 - frame;
    Vec adjust = frame == 0 
        ? (Vec){ hand->right ? FXi(31-16) : FXi(16), FXi(34) }
        : (Vec){ hand->right ? FXi(31-16) : FXi(16), FXi(31) };
    Vec sprite_pos = vec_sub(pos, adjust);

    int flip = hand->right ? ATTR1_HFLIP : 0;
    oam_mem[i++] = (OBJ_ATTR){
        .attr0 = ATTR0_Y(fxtoi(sprite_pos.y) & ATTR0_Y_MASK) | ATTR0_TALL | ATTR0_8BPP,
        .attr1 = ATTR1_X(fxtoi(sprite_pos.x) & ATTR1_X_MASK) | ATTR1_SIZE_64 | flip,
        .attr2 = ATTR2_ID(64*2 + 8 * frame) | ATTR2_PRIO(1),
    };
    
    // point
    //oam_mem[i++] = (OBJ_ATTR){
    //    .attr0 = ATTR0_Y(fxtoi(pos.y)) | ATTR0_TALL | ATTR0_8BPP,
    //    .attr1 = ATTR1_X(fxtoi(pos.x)) | ATTR1_SIZE_64,
    //    .attr2 = ATTR2_ID((72)*2) | ATTR2_PRIO(0),
    //};

    return i;
};

// also have forces for short throws
// and a lookup table for all possible forces for the up throw

// we can simulate more times to get better accuracy
Ball simulate_ball(Ball b)
{
    Ball n = b;
    switch (n.state) {
        case BALL_AIRBORNE: {
            n.vel.y = fx_add(b.vel.y, GRAVITY);
            if (n.vel.y.v > MAX_DY.v) {
                n.vel.y = MAX_DY;
            }

            n.vel.x = b.vel.x;
            if (fx_gt(n.vel.x, MAX_DX)) {
                n.vel.x = fx_sub(n.vel.x, DX_DECAY);
            } else if (!fx_gt(n.vel.x, fx_neg(MAX_DX))) {
                n.vel.x = fx_add(n.vel.x, DX_DECAY);
            }

            n.pos = vec_add(n.pos, n.vel);
            if (fx_gt(n.pos.x, FXi(240 + 20))
             || !fx_gt(n.pos.x, FXi(-20))
             || fx_gt(n.pos.y, FXi(180 + 20))
             || !fx_gt(n.pos.y, FXi(-20))
            ) {
                n.state = BALL_INACTIVE;
            }
        } break;

        case BALL_HELD_LEFT: {
            n.pos = get_pos(&g.left_hand.anim);
        } break;


        case BALL_HELD_RIGHT: {
            n.pos = get_pos(&g.right_hand.anim);
        } break;
    }

    return n;
}

void hand_init(Hand *hand, bool right)
{
    hand->state = HAND_IDLE;
    hand->right = right;
    set_position(&hand->anim, IDLE_POINT);
}

void simulate_hand(Hand *hand)
{
    uint button = 1 << (hand->right ? KI_R : KI_L);

    switch (hand->state)
    {
        case HAND_IDLE: {
            if (key_hit(button)) {
                speed_up(&hand->anim, CATCH_POINT, CATCH_DELAY);
                //go_to(&hand->anim, FAR_POINT, 4);
                hand->state = HAND_GRAB;
                hand->t = 0;
            }
            // if the button is still being held after, long throw
        } break;

        case HAND_GRAB: {
            if (hand->t++ >= CATCH_DELAY) {
                //go_to(&hand->anim, FAR_POINT, 2);
                Ball *caught = get_ball_at_point(CATCH_POINT);
                if (caught) {
                    go_to(&hand->anim, FAR_POINT, 3);
                    caught->state = hand->right ? BALL_HELD_RIGHT : BALL_HELD_LEFT;
                    hand->held_ball = caught;
                    hand->state = HAND_HOLDING;
                    hand->t = 0;
                } else {
                    go_to(&hand->anim, IDLE_POINT, 6);
                    hand->state = HAND_MISSED;
                    hand->t = 0;
                }
            }
        } break;

        case HAND_MISSED: {
            if (hand->t++ >= WHIFF_DELAY) {
                hand->state = HAND_IDLE;
                hand->t = 0;
            }
        } break;

        case HAND_HOLDING: {
            if (hand->t++ == 2) {
                go_to(&hand->anim, HOLD_POINT, 10);
            }
            if (key_released(button)) {
                if (hand->t < SHORT_THROW_WINDOW) {
                    goto short_throw;
                    
                } else {
                    speed_up(&hand->anim, LONG_POINT, 10);
                    hand->state = HAND_LONG_THROW;
                    hand->t = 0;
                }
            } else if (key_is_up(button)) {
                short_throw:
                speed_up(&hand->anim, SHORT_POINT, SHORT_THROW_DELAY);
                hand->state = HAND_SHORT_THROW;
                hand->t = 0;
            }
        } break;

        case HAND_LONG_THROW: {
            // anim and then let go and do physics
            if (hand->t++ >= LONG_THROW_DELAY) {
                Ball *held = hand->held_ball;   // this should never be NULL
                if (held) {
                    held->state = BALL_AIRBORNE;
                    held->vel.x = hand->right ? fx_neg(THROW_FORCE_H) : THROW_FORCE_H;
                    held->vel.y = fx_neg(THROW_FORCE_V);
                }
                hand->held_ball = NULL;
                hand->state = HAND_LONG_RECOVER;  // TODO: actually go to recover
                hand->t = 0;
            }
        } break;

        case HAND_LONG_RECOVER: {
            // anim and then let go and do physics
            if (hand->t++ >= LONG_RECOVER_TIME) {
                go_to(&hand->anim, IDLE_POINT, 2);
                hand->state = HAND_IDLE;
                hand->t = 0;
            }
        } break;

        case HAND_SHORT_THROW: {
            // anim and then let go and do physics
            if (hand->t++ >= SHORT_THROW_DELAY) {
                Ball *held = hand->held_ball;   // this should never be NULL
                if (held) {
                    held->state = BALL_AIRBORNE;
                    held->vel.x = hand->right ? fx_neg(SHORT_THROW_FORCE_H) : SHORT_THROW_FORCE_H;
                    held->vel.y = fx_neg(SHORT_THROW_FORCE_V);
                }
                hand->held_ball = NULL;
                hand->state = HAND_SHORT_RECOVER;  // TODO: actually go to recover
                hand->t = 0;
                go_to(&hand->anim, IDLE_POINT, 2);
            }
        } break;

        case HAND_SHORT_RECOVER: {
            // anim and then let go and do physics
            if (hand->t++ >= SHORT_RECOVER_TIME) {
                go_to(&hand->anim, IDLE_POINT, 2);
                hand->state = HAND_IDLE;
                hand->t = 0;
            }
        } break;
    }

    simulate_thing(&hand->anim);
}

int main()
{
    dispcnt = DCNT_MODE0 | DCNT_OBJ | DCNT_BG0 | DCNT_BG1;
    REG_DISPCNT = dispcnt;
    REG_BG0CNT = BG_8BPP | BG_SIZE0 | BG_PRIO(3) | BG_SBB(16) | BG_CBB(0);
    REG_BG1CNT = BG_8BPP | BG_SIZE0 | BG_PRIO(2) | BG_SBB(17) | BG_CBB(0);


    upload_textures();

    // draw the background
    se_fill(se_mem[16], 1);
    for (int j = 0; j < 32; j += 2) {
        for (int i = 2*((j/2)%2); i < 32; i += 4) {
            se_mem[17][j * 32 + i] = 2;
            se_mem[17][j * 32 + i + 1] = 3;
            se_mem[17][j * 32 + 32 + i] = 4;
            se_mem[17][j * 32 + 32 + i + 1] = 5;
        }
    }

    se_mem[18][32 * 6 + 10] = 3;

    oam_init(oam_mem, 256);

    hand_init(&g.left_hand, false);
    hand_init(&g.right_hand, true);

    Vec scroll0 = (Vec){ FX(0), FX(0) };
    Vec dscroll0 = (Vec){ FXf(0.03), FXf(0.01) };
    Vec scroll1 = (Vec){ FX(0), FX(0) };
    Vec dscroll1 = (Vec){ FXf(0.1), FXf(0.15) };

    int test = -1;

    while (true) {
        vid_vsync();
        scroll0 = vec_add(scroll0, dscroll0);
        REG_BG0HOFS = fxtoi(scroll0.x);
        REG_BG0VOFS = fxtoi(scroll0.y);

        scroll1 = vec_add(scroll1, dscroll1);
        REG_BG1HOFS = fxtoi(scroll1.x);
        REG_BG1VOFS = fxtoi(scroll1.y);

        // drawing
        oam_init(oam_mem, 256);
        int oam_next = 0;
        oam_next = draw_balls(oam_next);
        oam_next = draw_hand(&g.left_hand, oam_next);
        oam_next = draw_hand(&g.right_hand, oam_next);

        key_poll();
       
        if (key_hit(1 << KI_B)) {
            // spawn ball
            Ball *b = new_ball();
            if (b) {
                b->state = BALL_AIRBORNE;
                b->pos.x = itofx(SPAWN_X);
                b->pos.y = itofx(-10);
                b->vel.x = FX(0);
                b->vel.y = FX(0);
            }
        }

        simulate_hand(&g.left_hand);
        simulate_hand(&g.right_hand);

        // physics
        for_balls {
            for (int k = 0; k < ITERS; k++) {
                *b = simulate_ball(*b);
            }
        }

        // collision
        fx min_dist = fx_mul(FXi(4), fx_mul(RADIUS, RADIUS));
        for (int i = 0; i < NBALLS - 1; i++) {
            Ball *a = &g.balls[i];
            if (a->state != BALL_AIRBORNE) continue;
            for (int j = i + 1; j < NBALLS; j++) {
                Ball *b = &g.balls[j];
                if (b->state != BALL_AIRBORNE) continue;
                // distance
                Vec dpos = vec_sub(a->pos, b->pos);
                fx mag2 = vec_mag2(dpos);
                if (!fx_gt(mag2, min_dist)) {
                    Vec dvel = vec_sub(a->vel, b->vel);
                    fx factor = fx_div(vec_dot(dpos, dvel), mag2);
                    Vec adjust = vec_scale(dpos, factor); 
                    a->vel = vec_sub(a->vel, adjust);
                    b->vel = vec_add(b->vel, adjust);
                }
            }
        }
    }
    while (1);
}