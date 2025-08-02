#include <tonc.h>
#include "ball.h"
/*
TODO:

X bring the actual fixed point stuff
- set up hand position constants properly
- have a formula for adjusting gravity without touching the curve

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
    int direction;
    //Fixed x, y;
    int t;
    // input buffering etc
    bool right;
    Ball *held_ball;    // don't love this
} Hand;

#define RADIUS  FX(19*ONE/2)

#define NBALLS  32

struct {
    Ball balls[NBALLS];
    Hand left_hand;
    Hand right_hand;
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

POINT32 hand_offs[] = {
    // TODO: keyframes instead of frame by frame
    { 0, 0 }, { 0, 0 }, { 0, 0 }
};




bool point_in_ball(Ball *b, Vec point)
{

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
#define G  (0.244)  // adjust this
#define V0  (60.0*G/2.0)

#define ITERS       2

#define GRAVITY     FXf(G/(ITERS*ITERS))
#define MAX_DY      FX(100*ONE)

#define THROW_FORCE_V      FXf(V0/(ITERS))
#define DX_DECAY           FXf(0.055/(ITERS*ITERS))
#define MAX_DX             FXf(1.0/(ITERS))
#define THROW_FORCE_H      FXf(5/(ITERS))

// X has to be mirrored for right hand
#define CATCH_POINT_X      28
#define CATCH_POINT_Y      FXi(137)

#define THROW_POINT_X      62
#define THROW_POINT_Y      FXi(128)

#define IDLE_POINT_X       38
#define IDLE_POINT_Y       FXi(130)

#define CATCH_DELAY         9
#define WHIFF_DELAY         11
#define SHORT_THROW_WINDOW  8
#define LONG_THROW_DELAY    15
#define SHORT_THROW_DELAY   10


fx fx_ratio(int a, int b)
{
    return fx_div(itofx(a), itofx(b));
}

Vec vec_lerp(Vec a, Vec b, fx factor)
{
    return vec_add(a, vec_scale(vec_sub(b, a), factor));
}

Vec hand_pos(Hand *hand)
{
    Vec idle_point = (Vec){ FXi(hand->right ? (240 - IDLE_POINT_X) : IDLE_POINT_X), IDLE_POINT_Y };
    Vec catch_point = (Vec){ FXi(hand->right ? (240 - CATCH_POINT_X) : CATCH_POINT_X), CATCH_POINT_Y };
    Vec throw_point = (Vec){ FXi(hand->right ? (240 - THROW_POINT_X) : THROW_POINT_X), THROW_POINT_Y };

    switch (hand->state)
    {
        case HAND_IDLE: {
            return idle_point;
        } break;

        case HAND_GRAB: {
            return vec_lerp(idle_point, catch_point, fx_ratio(hand->t, CATCH_DELAY));
        } break;

        case HAND_MISSED: {
            // TODO
            return vec_lerp(catch_point, idle_point, fx_ratio(hand->t, WHIFF_DELAY));
        } break;

        case HAND_HOLDING: {
            // TODO
            return idle_point;
        } break;

        case HAND_LONG_THROW: {
            return vec_lerp(catch_point, throw_point, fx_ratio(hand->t, LONG_THROW_DELAY));
        } break;
    }
}

int draw_hand(Hand *hand, int i)
{
    // not fixed point
    Vec pos = hand_pos(hand);

    oam_mem[i] = (OBJ_ATTR){
        .attr0 = ATTR0_Y(fxtoi(pos.y)) | ATTR0_TALL | ATTR0_8BPP,
        .attr1 = ATTR1_X(fxtoi(pos.x)) | ATTR1_SIZE_64,
        .attr2 = ATTR2_ID(64+32) | ATTR2_PRIO(0),
    };
    return i + 1;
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
            if (n.vel.x.v > MAX_DX.v) {
                n.vel.x = fx_sub(n.vel.x, DX_DECAY);
            }

            n.pos = vec_add(n.pos, n.vel);
            if (fx_gt(n.pos.x, FXi(250))
             || !fx_gt(n.pos.x, FXi(-10))
             || fx_gt(n.pos.y, FXi(170))
             || !fx_gt(n.pos.y, FXi(-10))
            ) {
                n.state = BALL_INACTIVE;
            }
        } break;

        case BALL_HELD_LEFT: {
            n.pos = hand_pos(&g.left_hand);
            //n.pos.x = FXi(HAND_X);  // constants
            //n.pos.y = FXi(HAND_Y);  // some offset based on hand t
        } break;
    }

    return n;
}

Ball *get_ball_at_point(Vec point)
{
    for_balls {
        if (b->state != BALL_AIRBORNE) continue;
        fx mag2 = vec_mag2(vec_sub(b->pos, point));
        if (!fx_gt(mag2, FXi(10*10)/*fx_mul(RADIUS, RADIUS)*/)) {
            return b;
        }
    }
    return NULL;
}

int main()
{
//0: RGB(81, 49, 77)
//1: RGB(104, 71, 100)
//2: RGB(81, 49, 77)
//3: RGB(126, 94, 122)
//4: RGB(150, 117, 146)

    dispcnt = DCNT_MODE2 | DCNT_BG2 | DCNT_OBJ;
    REG_DISPCNT = dispcnt;
    REG_BG2CNT = BG_8BPP | BG_SIZE3 | BG_PRIO(0) | BG_SBB(16) | BG_CBB(0);

    pal_obj_mem[0] = CLR_GREEN;
    pal_obj_mem[1] = RGB15(104/8, 71/8, 100/8);
    pal_obj_mem[2] = RGB15(81/8, 49/8, 77/8);
    pal_obj_mem[3] = RGB15(126/8, 94/8, 122/8);
    pal_obj_mem[4] = RGB15(150/8, 117/8, 146/8);
    
    
    pal_bg_mem[0xE0] = RGB15(171/8, 199/8, 157/8);
    pal_bg_mem[0xFF] = RGB15(173/8, 173/8, 165/8);

    
    // make the circle (probably should be a real texture)
    /*
    constexpr int bitmap_len = 32;
    u8 ball_bitmap[bitmap_len][bitmap_len] = {0};

    for (int j = 0; j < bitmap_len; j++) {
        for (int i = 0; i < bitmap_len; i++) {
            fx r2 = fx_mul(RADIUS, RADIUS);
            fx x = fx_add(fx_sub(RADIUS, FXi(i)), FX(ONE/2));
            fx y = fx_add(fx_sub(RADIUS, FXi(j)), FX(ONE/2));
            bool inside = fx_gt(r2, fx_add(fx_mul(x, x), fx_mul(y, y)));
            ball_bitmap[j][i] = inside ? 0x12 : 0x00;
        }
    }
    */

    upload_textures();

    oam_init(oam_mem, 256);
   
    Ball *b = new_ball();
    b->state = BALL_AIRBORNE;
    b->pos = (Vec){ FXi(210), FXi(120) };
    b->vel = (Vec){ FX(-2000), FX(-3000) };
    
    b = new_ball();
    b->state = BALL_AIRBORNE;
    b->pos = (Vec){ FXi(10), FXi(120) };
    b->vel = (Vec){ FX(2000), FX(-3000) };
    /*
    for (int i = 0; i < NBALLS-1; i++) {
        Ball b = g.balls[i];
        for (int k = 0; k < 12; k++) {
            b = simulate_ball(b);
        }
        g.balls[i+1] = b;
    }
    return;
    */

    g.left_hand.right = false;
    g.left_hand.state = HAND_IDLE;

    u16 scroll_x = 0;
    u16 scroll_y = 0;
    
    while (true) {
        vid_vsync();
        scroll_x += 3;
        REG_BG2PA = scroll_x;
        REG_BG2VOFS = scroll_y;

        // drawing
        oam_init(oam_mem, 256);
        int oam_next = 0;
        oam_next = draw_balls(oam_next);
        oam_next = draw_hand(&g.left_hand, oam_next);

        key_poll();

       
        Hand *hand = &g.left_hand;
        bool right = false;

        Vec idle_point = (Vec){ FXi(right ? (240 - IDLE_POINT_X) : IDLE_POINT_X), IDLE_POINT_Y };
        Vec catch_point = (Vec){ FXi(right ? (240 - CATCH_POINT_X) : CATCH_POINT_X), CATCH_POINT_Y };
        Vec throw_point = (Vec){ FXi(right ? (240 - THROW_POINT_X) : THROW_POINT_X), THROW_POINT_Y };
        switch (hand->state)
        {
            case HAND_IDLE: {
                if (key_hit(1 << KI_L)) {
                    hand->state = HAND_GRAB;
                    hand->t = 0;
                }
                // if the button is still being held after, long throw
            } break;

            case HAND_GRAB: {
                // TODO: the input window can be more generous than the animation
                // lerp to the catch position
                hand->t += 1;
                if (hand->t >= CATCH_DELAY) {
                    Ball *caught = get_ball_at_point(catch_point);
                    if (caught) {
                        b->state = BALL_HELD_LEFT;
                        hand->held_ball = b;
                        hand->state = HAND_HOLDING;
                        hand->t = 0;
                    } else {
                        hand->state = HAND_MISSED;
                        hand->t = 0;
                    }
                }
            } break;

            case HAND_MISSED: {
                hand->t += 1;
                if (hand->t >= WHIFF_DELAY) {
                    hand->state = HAND_IDLE;
                    hand->t = 0;
                }
            } break;

            case HAND_HOLDING: {
                hand->t += 1;
                
                if (key_released(1 << KI_L)) {
                    if (hand->t < SHORT_THROW_WINDOW) {
                        hand->state = HAND_SHORT_THROW;
                        hand->t = 0;
                    } else {
                        hand->state = HAND_LONG_THROW;
                        hand->t = 0;
                    }
                    //hand->state = HAND_LONG_THROW;
                } else if (key_is_up(1 << KI_L)) {
                    // already 
                    // TODO
                    hand->state = HAND_SHORT_THROW;
                    hand->t = 0;
                }
            } break;

            case HAND_LONG_THROW: {
                hand->t += 1;
                // anim and then let go and do physics
                if (hand->t >= LONG_THROW_DELAY) {
                    Ball *held = hand->held_ball;   // this should never be NULL
                    if (held) {
                        held->state = BALL_AIRBORNE;
                        held->vel.x = THROW_FORCE_H;
                        held->vel.y = fx_neg(THROW_FORCE_V);
                        hand->held_ball = NULL;
                        hand->state = HAND_IDLE;  // TODO: actually go to recover
                    }
                }
            } break;
        }
hand_done:

        if (key_hit(1 << KI_B)) {
            // spawn ball
            Ball *b = new_ball();
            if (b) {
                b->state = BALL_AIRBORNE;
                b->pos.x = itofx(CATCH_POINT_X);
                b->pos.y = itofx(-10);
                b->vel.x = FX(0);
                b->vel.y = FX(0);
            }
        }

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