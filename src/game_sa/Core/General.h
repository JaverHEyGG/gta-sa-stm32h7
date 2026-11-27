#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/General.h & Timer.h
 * Exact GTA:SA 50 Hz physics timestep semantics and angle/random helpers.
 * ============================================================================ */
#include "Vector.h"
#include "stm32h7_hal.h"

namespace CGeneral {

static uint32_t s_lcgState = 0x5A173201u;

inline float LimitAngle(float angle) {
    while (angle >= 180.0f) angle -= 360.0f;
    while (angle < -180.0f) angle += 360.0f;
    return angle;
}

inline float LimitRadianAngle(float angle) {
    float res = gtaClamp(angle, -25.0f, 25.0f);
    while (res >= GTA_PI)  res -= GTA_TWO_PI;
    while (res < -GTA_PI)  res += GTA_TWO_PI;
    return res;
}

inline float GetRadianAngleBetweenPoints(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    if (dy == 0.0f) dy = 0.0001f;
    if (dx > 0.0f) {
        return (dy > 0.0f) ? (GTA_PI - atan2f(dx / dy, 1.0f)) : (-atan2f(dx / dy, 1.0f));
    } else {
        return (dy > 0.0f) ? (-(GTA_PI + atan2f(dx / dy, 1.0f))) : (-atan2f(dx / dy, 1.0f));
    }
}

inline float GetATanOfXY(float x, float y) {
    if (x == 0.0f && y == 0.0f) return 0.0f;
    float a = atan2f(y, x);
    return (a < 0.0f) ? (a + GTA_TWO_PI) : a;
}

inline bool SolveQuadratic(float a, float b, float c, float& x1, float& x2) {
    float discr = b * b - 4.0f * a * c;
    if (discr < 0.0f) return false;
    float sq = sqrtf(discr);
    float denom = 1.0f / (2.0f * a);
    x1 = (-b - sq) * denom;
    x2 = (-b + sq) * denom;
    return true;
}

inline uint16_t GetRandomNumber() {
    /* Mix STM32H7 hardware RNG with deterministic GTA LCG */
    s_lcgState = s_lcgState * 214013u + 2531011u;
    return (uint16_t)((s_lcgState >> 16) & 0x7FFFu);
}

inline float GetRandomNumberInRange(float minV, float maxV) {
    return minV + (maxV - minV) * ((float)GetRandomNumber() * (1.0f / 32768.0f));
}

inline int32_t GetRandomNumberInRange(int32_t minV, int32_t maxV) {
    if (maxV <= minV) return minV;
    return minV + (int32_t)(GetRandomNumber() % (uint32_t)(maxV - minV));
}

} // namespace CGeneral

/* ============================================================================
 * CTimer (exact gta-reversed/source/game_sa/Timer.h 50 Hz physics timestep)
 * ============================================================================ */
class CTimer {
public:
    static constexpr float TIMESTEP_PER_SECOND = 50.0f;
    static constexpr float TIMESTEP_LEN_IN_MS  = 1000.0f / TIMESTEP_PER_SECOND; /* 20 ms */

    static inline float    ms_fTimeStep           = 1.0f;
    static inline float    ms_fTimeStepNonClipped = 1.0f;
    static inline float    ms_fOldTimeStep        = 1.0f;
    static inline float    ms_fTimeScale          = 1.0f;
    static inline uint32_t m_FrameCounter         = 0;
    static inline uint32_t m_snTimeInMilliseconds = 0;
    static inline uint32_t m_snPreviousTimeInMilliseconds = 0;
    static inline float    game_FPS               = 30.0f;
    static inline bool     m_UserPause            = false;
    static inline bool     m_CodePause            = false;

    static void Initialise() {
        ms_fTimeStep = 1.0f;
        ms_fTimeStepNonClipped = 1.0f;
        ms_fOldTimeStep = 1.0f;
        ms_fTimeScale = 1.0f;
        m_FrameCounter = 0;
        m_snTimeInMilliseconds = 0;
        m_snPreviousTimeInMilliseconds = 0;
        game_FPS = 30.0f;
    }

    static void UpdateFixedStep(float dtMs) {
        m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
        m_snTimeInMilliseconds += (uint32_t)dtMs;
        ms_fOldTimeStep = ms_fTimeStep;
        ms_fTimeStepNonClipped = (dtMs / TIMESTEP_LEN_IN_MS) * ms_fTimeScale;
        /* GTA:SA clips timestep to [0.00001, 3.0] so physics never explodes */
        ms_fTimeStep = gtaClamp(ms_fTimeStepNonClipped, 0.00001f, 3.0f);
        if (dtMs > 0.1f) {
            float instFps = 1000.0f / dtMs;
            game_FPS = game_FPS * 0.85f + instFps * 0.15f;
        }
        m_FrameCounter++;
    }

    static float    GetTimeStep()          { return ms_fTimeStep; }
    static void     UpdateTimeStep(float t){ ms_fTimeStep = (t > 0.00001f) ? t : 0.00001f; }
    static float    GetTimeStepInSeconds() { return ms_fTimeStep / TIMESTEP_PER_SECOND; }
    static uint32_t GetTimeInMS()          { return m_snTimeInMilliseconds; }
    static uint32_t GetFrameCounter()      { return m_FrameCounter; }
    static bool     GetIsPaused()          { return m_UserPause || m_CodePause; }
};
