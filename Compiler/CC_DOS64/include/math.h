#ifndef _MATH_H
#define _MATH_H
#define M_PI 3.14159265f
#define M_E 2.71828183f
#define HUGE_VAL 1e39f
float sqrt(float x); float sin(float x); float cos(float x); float tan(float x); float atan(float x); float atan2(float y, float x);
float asin(float x); float acos(float x); float exp(float x); float log(float x); float log10(float x); float pow(float x, float y);
float sinh(float x); float cosh(float x); float tanh(float x); float fabs(float x); float floor(float x); float ceil(float x); float fmod(float x, float y); float ldexp(float x, int e); float frexp(float x, int *e);
#define sqrtf sqrt
#define sinf sin
#define cosf cos
#define tanf tan
#define atanf atan
#define atan2f atan2
#define expf exp
#define logf log
#define powf pow
#define fabsf fabs
#define floorf floor
#define ceilf ceil
#define fmodf fmod
#endif
