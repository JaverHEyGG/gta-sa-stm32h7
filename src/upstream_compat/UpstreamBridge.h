#pragma once
/* Public C++ bridge into the directly-compiled unmodified upstream gta-reversed modules */
#include <stdint.h>
#include "game_sa/Core/Vector.h"

namespace upstream_gtasa {
    /* Runs genuine unmodified upstream CKeyGen, CClock & CCurves on ARM Cortex-M7! */
    uint32_t KeyGenUppercase(const char* str);
    void     ClockInit(uint32_t msPerMin);
    void     ClockSet(uint8_t h, uint8_t m, uint8_t day = 4);
    void     ClockUpdate();
    uint8_t  ClockGetHours();
    uint8_t  ClockGetMinutes();
    uint16_t ClockGetMinutesUntil(uint8_t h, uint8_t m);
    float    CurvesCalcCorrectedDist(float current, float total, float speedVariation, float* outT);
    void     CurvesCalcPoint(const CVector& start, const CVector& end,
                             const CVector& startDir, const CVector& endDir,
                             float time, int32_t traversalMs, CVector& outPos, CVector& outSpeed);
    uint32_t GetStaticRefSlotsAllocated();
}
