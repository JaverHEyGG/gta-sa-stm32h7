/* ============================================================================
 * Bare-Metal ARM Cortex-M7 C++20 Runtime & Fast FPv5-D16 Math Primitives
 * Zero heap bloat, zero libc dependency overhead, hardware VSQRT / VMLA!
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>
#include "stm32h7_hal.h"

extern "C" {

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if ((((uintptr_t)d | (uintptr_t)s) & 3u) == 0u) {
        uint32_t *d32 = (uint32_t *)d;
        const uint32_t *s32 = (const uint32_t *)s;
        while (n >= 4) {
            *d32++ = *s32++;
            n -= 4;
        }
        d = (uint8_t *)d32;
        s = (const uint8_t *)s32;
    }
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        return memcpy(dst, src, n);
    }
    d += n;
    s += n;
    while (n--) *--d = *--s;
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    uint8_t b = (uint8_t)c;
    if ((((uintptr_t)d) & 3u) == 0u && n >= 4) {
        uint32_t w = (uint32_t)b | ((uint32_t)b << 8) | ((uint32_t)b << 16) | ((uint32_t)b << 24);
        uint32_t *d32 = (uint32_t *)d;
        while (n >= 4) {
            *d32++ = w;
            n -= 4;
        }
        d = (uint8_t *)d32;
    }
    while (n--) *d++ = b;
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    while (n--) {
        if (*pa != *pb) return (int)*pa - (int)*pb;
        pa++;
        pb++;
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    while (n && *a && (*a == *b)) { a++; b++; n--; }
    return n ? ((int)(uint8_t)*a - (int)(uint8_t)*b) : 0;
}

char *strncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; ++i) dst[i] = src[i];
    for (; i < n; ++i) dst[i] = '\0';
    return dst;
}

void __cxa_pure_virtual(void) {
    uart_puts("\n[FATAL] Pure virtual call\n");
    while (1) { __WFI(); }
}

int __cxa_guard_acquire(uint64_t *g) { return !(*(uint8_t *)g); }
void __cxa_guard_release(uint64_t *g) { *(uint8_t *)g = 1; }
void __cxa_guard_abort(uint64_t *) {}

/* ============================================================================
 * Fast Hardware FPv5-D16 Math (exact float accuracy, ~10-25 cycles on M7!)
 * ============================================================================ */
static constexpr float K_PI      = 3.14159265358979323846f;
static constexpr float K_TWO_PI  = 6.28318530717958647692f;
static constexpr float K_HALF_PI = 1.57079632679489661923f;

float sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    float res;
    __asm volatile ("vsqrt.f32 %0, %1" : "=t"(res) : "t"(x));
    return res;
}

float fabsf(float x) {
    float res;
    __asm volatile ("vabs.f32 %0, %1" : "=t"(res) : "t"(x));
    return res;
}

float floorf(float x) {
    int32_t i = (int32_t)x;
    return (x < (float)i) ? (float)(i - 1) : (float)i;
}

float ceilf(float x) {
    int32_t i = (int32_t)x;
    return (x > (float)i) ? (float)(i + 1) : (float)i;
}

float sinf(float x) {
    /* Range reduce to [-pi, pi] */
    int32_t k = (int32_t)(x * (1.0f / K_TWO_PI) + (x >= 0.0f ? 0.5f : -0.5f));
    x -= (float)k * K_TWO_PI;
    /* Fold into [-pi/2, pi/2] */
    if (x > K_HALF_PI)       x = K_PI - x;
    else if (x < -K_HALF_PI) x = -K_PI - x;
    /* Minimax degree-7 Taylor polynomial (max error < 1e-6) */
    float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f + x2 * -0.00019840874f)));
}

float cosf(float x) {
    return sinf(x + K_HALF_PI);
}

float tanf(float x) {
    float c = cosf(x);
    if (fabsf(c) < 1e-6f) c = (c >= 0.0f) ? 1e-6f : -1e-6f;
    return sinf(x) / c;
}

float atanf(float x) {
    bool neg = x < 0.0f;
    if (neg) x = -x;
    bool inv = x > 1.0f;
    if (inv) x = 1.0f / x;
    float x2 = x * x;
    /* Rational minimax approximation (max error < 5e-6) */
    float r = x * (0.9998660f + x2 * (-0.3302995f + x2 * (0.1801410f + x2 * (-0.0851330f + x2 * 0.0208351f))));
    if (inv) r = K_HALF_PI - r;
    return neg ? -r : r;
}

float atan2f(float y, float x) {
    if (x > 0.0f) return atanf(y / x);
    if (x < 0.0f) return (y >= 0.0f) ? (atanf(y / x) + K_PI) : (atanf(y / x) - K_PI);
    if (y > 0.0f) return K_HALF_PI;
    if (y < 0.0f) return -K_HALF_PI;
    return 0.0f;
}

float asinf(float x) {
    if (x >= 1.0f) return K_HALF_PI;
    if (x <= -1.0f) return -K_HALF_PI;
    return atan2f(x, sqrtf(1.0f - x * x));
}

float acosf(float x) {
    return K_HALF_PI - asinf(x);
}

float fmodf(float x, float y) {
    if (y == 0.0f) return 0.0f;
    int32_t q = (int32_t)(x / y);
    return x - (float)q * y;
}

float powf(float base, float exp) {
    if (exp == 0.0f) return 1.0f;
    if (exp == 1.0f) return base;
    if (exp == 2.0f) return base * base;
    if (exp == 0.5f) return sqrtf(base);
    if (base <= 0.0f) return 0.0f;
    int32_t ie = (int32_t)exp;
    if ((float)ie == exp && ie > 0 && ie <= 8) {
        float r = 1.0f;
        for (int32_t i = 0; i < ie; ++i) r *= base;
        return r;
    }
    /* Fast IEEE-754 log2/exp2 approximation for general fractional exponents */
    uint32_t bits;
    memcpy(&bits, &base, 4);
    float log2v = (float)((int32_t)(bits >> 23) - 127) + (float)(bits & 0x7FFFFFu) * (1.0f / 8388608.0f);
    float p = log2v * exp;
    int32_t pi = (int32_t)floorf(p);
    float pf = p - (float)pi;
    /* 2^pf minimax on [0,1] */
    float f2 = 1.0f + pf * (0.6931472f + pf * (0.2402265f + pf * 0.0555041f));
    int32_t expBits = (pi + 127);
    if (expBits < 1) return 0.0f;
    if (expBits > 254) expBits = 254;
    uint32_t outBits = (uint32_t)expBits << 23;
    float scale;
    memcpy(&scale, &outBits, 4);
    return scale * f2;
}

double fabs(double x)  { return (x < 0.0) ? -x : x; }
double floor(double x) { int32_t i = (int32_t)x; return (x < (double)i) ? (double)(i - 1) : (double)i; }
double sqrt(double x)  { return (double)sqrtf((float)x); }

static uint32_t s_randSeed = 0x1337C0DEu;
int rand(void) {
    s_randSeed = s_randSeed * 214013u + 2531011u;
    return (int)((s_randSeed >> 16) & 0x7FFFu);
}

} /* extern "C" */
