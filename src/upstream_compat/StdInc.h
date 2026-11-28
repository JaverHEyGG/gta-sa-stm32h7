#pragma once
/* ============================================================================
 * Bare-Metal ARM Cortex-M7 StdInc.h Compatibility Layer for Unmodified
 * upstream/gta-reversed/source/game_sa/*.cpp Compilation!
 *
 * Compiles 16 UNMODIFIED upstream GTA:SA 1.0 US C++ translation units natively
 * for ARM Cortex-M7 (-mfpu=fpv5-d16) with STM32H743 SRAM StaticRef<T>() mapping!
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>
#include <array>
#include <algorithm>
#include <utility>
#include <initializer_list>
#include <type_traits>
#include <concepts>
#include <numeric>
#include <span>
#include <ranges>
#include "math.h"
#include "string.h"
#include "stm32h7_hal.h"
#include "rwcore.h"

namespace rng = std::ranges;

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

/* No-op ReversibleHooks, Tracy & JSON macros (standalone STM32H743 firmware) */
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
#define NLOHMANN_DEFINE_TYPE_INTRUSIVE(...)
#define NOTSA_UNREACHABLE(...) __builtin_unreachable()
#define ZoneScoped ((void)0)
#define NOTSA_LOG_DEBUG(...) ((void)0)
#define NOTSA_LOG_WARN(...)  ((void)0)

namespace std {
    inline float sqrt(float x)           { return sqrtf(x); }
    inline float abs(float x)            { return fabsf(x); }
    inline float fabs(float x)           { return fabsf(x); }
    inline float sin(float x)            { return sinf(x); }
    inline float cos(float x)            { return cosf(x); }
    inline float atan2(float y, float x) { return atan2f(y, x); }
    inline float pow(float a, float b)   { return powf(a, b); }
    inline float powf(float a, float b)  { return ::powf(a, b); }
}

inline float pow(float a, float b) { return powf(a, b); }

template<typename T>
constexpr T sq(T v) { return v * v; }

template<typename T>
constexpr T lerp(const T& a, const T& b, float t) {
    return static_cast<T>(a + (b - a) * t);
}

inline bool approxEqual(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static constexpr float PI     = 3.14159265358979323846f;
static constexpr float TWO_PI = 6.28318530717958647692f;
static constexpr float HALF_PI= 1.57079632679489661923f;

/* ============================================================================
 * STM32H743 StaticRef<T>(x86_addr) Persistent SRAM Arena Mapper
 * ============================================================================ */
void* stm32_static_ref_resolve(uintptr_t x86Addr, size_t sizeBytes);

template<typename T>
inline T& StaticRef(uintptr_t x86Addr) {
    return *reinterpret_cast<T*>(stm32_static_ref_resolve(x86Addr, sizeof(T)));
}

/* Forward declarations needed by upstream headers */
class CEntity;
class CPhysical;
class CVehicle;
class CPed;
class CObject;
class CAutomobile;
class CHeli;
class CPlane;
class CMatrix;
struct RwStream;
enum eModelID : int32;
enum eGangID : int32;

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

enum RwPrimitiveType : uint32 {
    rwPRIMTYPELINELIST = 2
};

namespace CCheat {
    inline bool IsActive(eCheats) { return false; }
}

namespace CStats {
    inline void IncrementStat(eStats, float) {}
}

/* Genuine unmodified upstream headers! */
#include "Enums/eSurfaceType.h"
#include "Vector2D.h"
#include "Vector.h"

/* Minimal upstream-compatible CMatrix for Vector.cpp / Box.cpp / Sphere.cpp */
class CMatrix {
public:
    CVector  m_right{1.0f, 0.0f, 0.0f};
    uint32_t flags{0};
    CVector  m_forward{0.0f, 1.0f, 0.0f};
    uint32_t pad1{0};
    CVector  m_up{0.0f, 0.0f, 1.0f};
    uint32_t pad2{0};
    CVector  m_pos{0.0f, 0.0f, 0.0f};
    uint32_t pad3{0};

    static CMatrix Unity() { return CMatrix{}; }
    CVector TransformVector(const CVector& v) const {
        return v.x * m_right + v.y * m_forward + v.z * m_up;
    }
    CVector TransformPoint(const CVector& pt) const {
        return TransformVector(pt) + m_pos;
    }
};

#include "Rect.h"
#include "RGBA.h"
#include "General.h"
#include "Box.h"
#include "Sphere.h"
#include "BoundingBox.h"
#include "ColPoint.h"
#include "ColSurface.h"
#include "ColBox.h"
#include "ColSphere.h"
#include "ColLine.h"
#include "CompressedVector.h"
#include "StoredCollPoly.h"
#include "ColTriangle.h"
#include "ColTrianglePlane.h"

/* Bridge CTimer from main engine */
class CTimer {
public:
    static float    GetTimeStep();
    static uint32_t GetTimeInMS();
};

namespace CCollision {
    inline float DistToMathematicalLine2D(float lineX, float lineY, float dirX, float dirY, float ptX, float ptY) {
        return fabsf((ptX - lineX) * dirY - (ptY - lineY) * dirX);
    }
    inline float DistToLine(const CVector& lineStart, const CVector& lineEnd, const CVector& point) {
        CVector ab = lineEnd - lineStart;
        float ab2 = ab.SquaredMagnitude();
        if (ab2 <= 1e-8f) return (point - lineStart).Magnitude();
        float t = std::clamp((point - lineStart).Dot(ab) / ab2, 0.0f, 1.0f);
        return (point - (lineStart + ab * t)).Magnitude();
    }
}
