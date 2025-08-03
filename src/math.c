#include "math.h"

fx itofx(int i)
{
    return (fx) { i * ONE };
}

int fxtoi(fx v)
{
    // round to nearest
    return (v.v + ONE/2) / ONE;
}

fx fx_add(fx a, fx b)
{
    return (fx) { a.v + b.v };
}

fx fx_sub(fx a, fx b)
{
    return (fx) { a.v - b.v };
}

fx fx_mul(fx a, fx b)
{
    return (fx) { a.v * b.v / ONE };
}

fx fx_div(fx a, fx b)
{
    return (fx) { (a.v * ONE) / b.v };
}

fx fx_neg(fx x)
{
    return (fx) { -x.v };
}

fx fx_clamp(fx x, fx a, fx b)
{
    if (x.v < a.v) return a;
    if (x.v > b.v) return b;
    return x;
}

int fx_sgn(fx v)
{
    if (v.v > 0) return 1;
    if (v.v < 0) return -1;
    return 0;
}

bool fx_gt(fx a, fx b)
{
    return a.v > b.v;
}

bool fx_ge(fx a, fx b)
{
    return a.v >= b.v;
}

Vec vec_add(Vec a, Vec b)
{
    return (Vec) {
        .x = fx_add(a.x, b.x),
        .y = fx_add(a.y, b.y),
    };
}

Vec vec_sub(Vec a, Vec b)
{
    return (Vec) {
        .x = fx_sub(a.x, b.x),
        .y = fx_sub(a.y, b.y),
    };
}


fx vec_dot(Vec a, Vec b)
{
    return fx_add(fx_mul(a.x, b.x), fx_mul(a.y, b.y));
}

// ehh
Vec vec_mul(Vec a, Vec b)
{
    return (Vec) {
        .x = fx_mul(a.x, b.x),
        .y = fx_mul(a.y, b.y),
    };
}

fx vec_mag2(Vec a)
{
    return vec_dot(a, a);
}

Vec vec_scale(Vec v, fx s)
{
    return (Vec) {
        .x = fx_mul(v.x, s),
        .y = fx_mul(v.y, s),
    };
}

Vec vec_neg(Vec v)
{
    return (Vec) {
        .x = fx_neg(v.x),
        .y = fx_neg(v.y),
    };
}

Vec vec_zero(void)
{
    return (Vec) {
        .x = FX(0),
        .y = FX(0),
    };
}