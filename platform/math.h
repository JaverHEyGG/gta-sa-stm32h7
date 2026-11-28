#pragma once
/* Bare-metal ARM Cortex-M7 FPv5-D16 Math Declarations (implemented in syscalls.cpp) */
#ifdef __cplusplus
extern "C" {
#endif

float sqrtf(float x);
float fabsf(float x);
float floorf(float x);
float ceilf(float x);
float sinf(float x);
float cosf(float x);
float tanf(float x);
float atanf(float x);
float atan2f(float y, float x);
float asinf(float x);
float acosf(float x);
float fmodf(float x, float y);
float powf(float base, float exp);
double fabs(double x);
double floor(double x);
double sqrt(double x);

#ifndef RAND_MAX
#define RAND_MAX 0x7FFF
#endif
int rand(void);

#ifdef __cplusplus
}
#endif
