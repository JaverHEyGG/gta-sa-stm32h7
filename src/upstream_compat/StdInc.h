#pragma once
/* ============================================================================
 * Bare-Metal ARM Cortex-M7 StdInc.h Compatibility Layer for Unmodified
 * upstream/gta-reversed/source/game_sa/*.cpp Compilation!
 *
 * Replaces Win32/x86/ReversibleHooks with STM32H743 SRAM StaticRef<T>()
 * translation and FPv4/FPv5 hardware math so genuine GTA:SA 1.0 US decompiled
 * C++ translation units compile and execute natively on ARM Cortex-M7.
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>
#include "math.h"
#include "string.h"
#include "stm32h7_hal.h"

/* GTA:SA fixed-width integer typedefs */
using int8   = int8_t;
using uint8  = uint8_t;
using int16  = int16_t;
using uint16 = uint16_t;
using int32  = int32_t;
using uint32 = uint32_t;
using int64  = int64_t;
using uint64 = uint64_t;
using bool8  = uint8_t;

#ifndef assert
#define assert(x) ((void)0)
#endif

#define VALIDATE_SIZE(struc, size) static_assert(sizeof(struc) == (size), "Invalid structure size of " #struc)

/* No-op ReversibleHooks & Tracy profiler macros (standalone firmware, no gta_sa.exe hooks) */
#define RH_ScopedClass(...)
#define RH_ScopedVirtualClass(...)
#define RH_ScopedNamespace(...)
#define RH_ScopedCategory(...)
#define RH_ScopedCategoryGlobal()
#define RH_ScopedInstall(...)
#define RH_ScopedGlobalInstall(...)
#define RH_ScopedOverloadedInstall(...)
#define RH_ScopedGlobalOverloadedInstall(...)
#define RH_ScopedVMTInstall(...)
#define ZoneScoped ((void)0)
#define NOTSA_LOG_DEBUG(...) ((void)0)
#define NOTSA_LOG_WARN(...)  ((void)0)

/* Minimal freestanding std:: replacements used by upstream gta-reversed */
namespace std {
    template<typename T, size_t N>
    struct array {
        T elems[N];
        constexpr T& operator[](size_t i) { return elems[i]; }
        constexpr const T& operator[](size_t i) const { return elems[i]; }
        constexpr size_t size() const { return N; }
        constexpr T* data() { return elems; }
        constexpr const T* data() const { return elems; }
        void fill(const T& v) { for (size_t i = 0; i < N; ++i) elems[i] = v; }
    };

    template<typename T> constexpr T min(const T& a, const T& b) { return (a < b) ? a : b; }
    template<typename T> constexpr T max(const T& a, const T& b) { return (a > b) ? a : b; }
    template<typename T> constexpr T clamp(const T& v, const T& lo, const T& hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }
    template<typename T> inline void swap(T& a, T& b) { T tmp = a; a = b; b = tmp; }
    inline float sqrt(float x)  { return sqrtf(x); }
    inline float abs(float x)   { return fabsf(x); }
    inline float fabs(float x)  { return fabsf(x); }
    inline float sin(float x)   { return sinf(x); }
    inline float cos(float x)   { return cosf(x); }
    inline float atan2(float y, float x) { return atan2f(y, x); }
}

template<typename T>
constexpr T sq(T v) { return v * v; }

template<typename T>
constexpr T Lerp(const T& a, const T& b, float t) { return a + (b - a) * t; }

static constexpr float PI     = 3.14159265358979323846f;
static constexpr float TWO_PI = 6.28318530717958647692f;
static constexpr float HALF_PI= 1.57079632679489661923f;

/* ============================================================================
 * STM32H743 StaticRef<T>(x86_addr) Arena Mapper
 * Redirects upstream gta-reversed x86 global addresses (0xB7xxxx, 0xC1xxxx...)
 * to persistent, 8-byte aligned slots in STM32H743 D3 SRAM4!
 * ============================================================================ */
void* stm32_static_ref_resolve(uintptr_t x86Addr, size_t sizeBytes);

template<typename T>
inline T& StaticRef(uintptr_t x86Addr) {
    return *reinterpret_cast<T*>(stm32_static_ref_resolve(x86Addr, sizeof(T)));
}

/* Bridge into core STM32H7 GTA:SA engine types */
#include "game_sa/Core/Vector.h"
#include "game_sa/Core/General.h"

/* Upstream constants & bridges required by Clock.cpp, cTransmission.cpp, Curves.cpp */
enum eVehicleHandlingFlagsBits : uint32 {
    VEHICLE_HANDLING_1G_BOOST = 0x1,
    VEHICLE_HANDLING_2G_BOOST = 0x2,
};

enum eCheats : uint32 {
    CHEAT_FASTER_CLOCK = 0,
    CHEAT_ALWAYS_MIDNIGHT = 1,
    CHEAT_STOP_GAME_CLOCK_ORANGE_SKY = 2,
};

enum eStats : uint32 {
    STAT_DAYS_PASSED_IN_GAME = 134
};

namespace CCheat {
    inline bool IsActive(eCheats) { return false; }
}

namespace CStats {
    inline void IncrementStat(eStats, float) {}
}

namespace CCollision {
    inline float DistToMathematicalLine2D(float lineX, float lineY, float dirX, float dirY, float ptX, float ptY) {
        return fabsf((ptX - lineX) * dirY - (ptY - lineY) * dirX);
    }
}
