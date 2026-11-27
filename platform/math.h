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

#ifdef __cplusplus
}
#endif
