#pragma once
/* ============================================================================
 * Public C++ Bridge into 15 Directly-Compiled UNMODIFIED Upstream gta-reversed
 * Translation Units running natively on ARM Cortex-M7 (-mfpu=fpv5-d16)!
 * ============================================================================ */
#include <stdint.h>
#include "game_sa/Core/Vector.h"

namespace upstream_gtasa {

    /* ABI-exact 0x68-byte mirror of upstream cTransmission (cTransmission.h) */
    struct TransmissionGearPod {
        float MaxVelocity;
        float ChangeUpVelocity;
        float ChangeDownVelocity;
    };

    struct TransmissionPod {
        TransmissionGearPod m_aGears[6];
        uint8_t  m_nDriveType;
        uint8_t  m_nEngineType;
        uint8_t  m_nNumberOfGears;
        uint8_t  _pad;
        uint32_t m_handlingFlags;
        float    m_EngineAcceleration;
        float    m_EngineInertia;
        float    m_MaxVelocity;
        float    m_MaxFlatVelocity;
        float    m_MaxReverseVelocity;
        float    m_Velocity;
    };
    static_assert(sizeof(TransmissionPod) == 0x68, "TransmissionPod must match GTA:SA 1.0 US cTransmission (0x68 bytes)");

    /* 1. Core/KeyGen.cpp */
    uint32_t KeyGenUppercase(const char* str);

    /* 2. Clock.cpp */
    void     ClockInit(uint32_t msPerMin);
    void     ClockSet(uint8_t h, uint8_t m, uint8_t day = 4);
    void     ClockUpdate();
    uint8_t  ClockGetHours();
    uint8_t  ClockGetMinutes();
    uint16_t ClockGetMinutesUntil(uint8_t h, uint8_t m);

    /* 3. Curves.cpp */
    float    CurvesCalcCorrectedDist(float current, float total, float speedVariation, float* outT);
    void     CurvesCalcPoint(const CVector& start, const CVector& end,
                             const CVector& startDir, const CVector& endDir,
                             float time, int32_t traversalMs, CVector& outPos, CVector& outSpeed);

    /* 4. cTransmission.cpp (genuine GTA:SA 0x6D0460 / 0x6D0530 / 0x6D05E0!) */
    void     TransmissionInitGears(TransmissionPod& pod);
    float    TransmissionCalcDriveAccel(TransmissionPod& pod, float gasPedal, uint8_t& currentGear,
                                        float& velocity, uint8_t allWheelsOnGround = 1, uint8_t cheat = 0);

    /* 5..16. Vector, Vector2D, Rect, Box, Sphere, BoundingBox, ColBox, ColSphere, ColLine, ColPoint, ColTriangle, ColTrianglePlane */
    bool     VerifyAll16UpstreamModules(uint32_t& outPassedCount);

    uint32_t GetStaticRefSlotsAllocated();
    uint32_t GetCompiledUpstreamFileCount();

} // namespace upstream_gtasa
