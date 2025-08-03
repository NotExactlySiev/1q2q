#pragma once
#include <stdint.h>
#include <stdbool.h>
// fixed point code borrowed from my playstation stuff and modified
// 9 magnitude bits is more than enough
#define PREC     (12)
#define ONE      (1 << PREC)

typedef struct {
    int64_t v;  // don't directly access
} fx;

typedef struct {
    fx x, y;
} Vec;

// these should always inline. ONLY USE WITH COMPILE TIME CONSTANTS!!!
static const fx FXi(const int     v) { return (fx) { v * ONE }; }
static const fx FXf(const float   v) { return (fx) { v * ONE }; }
static const fx FX(const int64_t v) { return (fx) { v }; }

fx itofx(int i);
int fxtoi(fx v);
fx fx_add(fx a, fx b);
fx fx_sub(fx a, fx b);
fx fx_mul(fx a, fx b);
fx fx_div(fx a, fx b);
fx fx_neg(fx v);
int fx_sgn(fx v);
//fx fx_clamp(fx x, fx a, fx b);
bool fx_gt(fx a, fx b);
bool fx_ge(fx a, fx b);
Vec vec_add(Vec a, Vec b);
Vec vec_sub(Vec a, Vec b);
fx vec_dot(Vec a, Vec b);
Vec vec_mul(Vec a, Vec b);
fx vec_mag2(Vec a);
Vec vec_scale(Vec v, fx s);
Vec vec_neg(Vec v);
Vec vec_zero(void);