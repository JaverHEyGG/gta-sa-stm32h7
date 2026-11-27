#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Core/Vector.h & Vector2D.h
 * Exact GTA:SA 1.0 US coordinate system: X=East/Right, Y=North/Forward, Z=Up
 * ============================================================================ */
#include "rwcore.h"
#include <math.h>
#include <stdint.h>

static constexpr float GTA_PI      = 3.14159265358979323846f;
static constexpr float GTA_TWO_PI  = 6.28318530717958647692f;
static constexpr float GTA_HALF_PI = 1.57079632679489661923f;

static inline float DegreesToRadians(float deg) { return deg * (GTA_PI / 180.0f); }
static inline float RadiansToDegrees(float rad) { return rad * (180.0f / GTA_PI); }
static inline float gtaClamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float gtaSq(float v) { return v * v; }

class CVector2D {
public:
    float x = 0.0f, y = 0.0f;

    constexpr CVector2D() = default;
    constexpr CVector2D(float X, float Y) : x(X), y(Y) {}

    float Magnitude() const { return sqrtf(x * x + y * y); }
    float SquaredMagnitude() const { return x * x + y * y; }
    void Normalise() {
        float sq = x * x + y * y;
        if (sq > 0.0f) {
            float inv = 1.0f / sqrtf(sq);
            x *= inv; y *= inv;
        } else {
            x = 1.0f; y = 0.0f;
        }
    }

    CVector2D operator+(const CVector2D& o) const { return {x + o.x, y + o.y}; }
    CVector2D operator-(const CVector2D& o) const { return {x - o.x, y - o.y}; }
    CVector2D operator*(float s) const { return {x * s, y * s}; }
};

class CVector : public RwV3d {
public:
    constexpr CVector() : RwV3d{0.0f, 0.0f, 0.0f} {}
    constexpr CVector(float X, float Y, float Z) : RwV3d{X, Y, Z} {}
    constexpr CVector(const RwV3d& rw) : RwV3d{rw.x, rw.y, rw.z} {}
    constexpr explicit CVector(float v) : RwV3d{v, v, v} {}
    constexpr CVector(const CVector2D& v2, float Z = 0.0f) : RwV3d{v2.x, v2.y, Z} {}

    static constexpr CVector ZAxisVector() { return {0.0f, 0.0f, 1.0f}; }

    void Set(float X, float Y, float Z) { x = X; y = Y; z = Z; }
    void Reset() { x = y = z = 0.0f; }

    float Magnitude() const { return sqrtf(x * x + y * y + z * z); }
    float Magnitude2D() const { return sqrtf(x * x + y * y); }
    float SquaredMagnitude() const { return x * x + y * y + z * z; }
    float SquaredMagnitude2D() const { return x * x + y * y; }
    bool  IsZero() const { return x == 0.0f && y == 0.0f && z == 0.0f; }

    /* Exact gta-reversed CVector::NormaliseAndMag (0x59C970) */
    float NormaliseAndMag() {
        const float fDot = x * x + y * y + z * z;
        if (fDot <= 0.0f) {
            x = 1.0f;
            return 1.0f;
        }
        const float mag = sqrtf(fDot);
        const float inv = 1.0f / mag;
        x *= inv; y *= inv; z *= inv;
        return mag;
    }

    void Normalise() { (void)NormaliseAndMag(); }

    CVector Normalized() const {
        CVector c = *this;
        c.Normalise();
        return c;
    }

    float Dot(const CVector& o) const { return x * o.x + y * o.y + z * o.z; }
    float Dot2D(const CVector& o) const { return x * o.x + y * o.y; }

    CVector Cross(const CVector& o) const {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }

    /* Exact gta-reversed CVector::Heading: 0 = North (+Y), +PI/2 = West (-X) */
    float Heading() const { return atan2f(-x, y); }

    float& operator[](size_t i) { return (&x)[i]; }
    float  operator[](size_t i) const { return (&x)[i]; }

    CVector operator-() const { return {-x, -y, -z}; }
    CVector operator+(const CVector& o) const { return {x + o.x, y + o.y, z + o.z}; }
    CVector operator-(const CVector& o) const { return {x - o.x, y - o.y, z - o.z}; }
    CVector operator*(float s) const { return {x * s, y * s, z * s}; }
    CVector operator/(float s) const { float inv = 1.0f / s; return {x * inv, y * inv, z * inv}; }

    CVector& operator+=(const CVector& o) { x += o.x; y += o.y; z += o.z; return *this; }
    CVector& operator-=(const CVector& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    CVector& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    CVector& operator/=(float s) { float inv = 1.0f / s; x *= inv; y *= inv; z *= inv; return *this; }
};

static inline CVector operator*(float s, const CVector& v) { return {v.x * s, v.y * s, v.z * s}; }
static inline float DotProduct(const CVector& a, const CVector& b) { return a.Dot(b); }
static inline float DotProduct(const CVector* a, const CVector* b) { return a->Dot(*b); }
static inline CVector CrossProduct(const CVector& a, const CVector& b) { return a.Cross(b); }
static inline void CrossProduct(CVector* out, const CVector* a, const CVector* b) { *out = a->Cross(*b); }
static inline float DistanceBetweenPoints(const CVector& a, const CVector& b) { return (a - b).Magnitude(); }
static inline float DistanceBetweenPointsSquared2D(const CVector& a, const CVector& b) { return (a - b).SquaredMagnitude2D(); }

struct CRect {
    float left = 0.0f, bottom = 0.0f, right = 0.0f, top = 0.0f;
    constexpr CRect() = default;
    constexpr CRect(float l, float b, float r, float t) : left(l), bottom(b), right(r), top(t) {}
};

struct CBox {
    CVector m_vecMin;
    CVector m_vecMax;

    constexpr CBox() = default;
    constexpr CBox(const CVector& mn, const CVector& mx) : m_vecMin(mn), m_vecMax(mx) {}

    CVector GetCenter() const { return (m_vecMin + m_vecMax) * 0.5f; }
    CVector GetSize() const { return m_vecMax - m_vecMin; }
};

struct CSphere {
    CVector m_vecCenter;
    float   m_fRadius = 0.0f;

    constexpr CSphere() = default;
    constexpr CSphere(const CVector& c, float r) : m_vecCenter(c), m_fRadius(r) {}
};

struct CQuaternion {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
    constexpr CQuaternion() = default;
    constexpr CQuaternion(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {}
};
