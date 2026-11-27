/* ============================================================================
 * Upstream gta-reversed Runtime Bridge
 * Calls directly into UNMODIFIED compiled upstream/gta-reversed/*.cpp object code!
 * ============================================================================ */
#include "StdInc.h"
#include "UpstreamBridge.h"
#include "KeyGen.h"
#include "Clock.h"
#include "Curves.h"

extern uint32_t stm32_static_ref_count();

namespace upstream_gtasa {

uint32_t KeyGenUppercase(const char* str) {
    return CKeyGen::GetUppercaseKey(str);
}

void ClockInit(uint32_t msPerMin) {
    CClock::Initialise(msPerMin);
}

void ClockSet(uint8_t h, uint8_t m, uint8_t day) {
    CClock::SetGameClock(h, m, day);
}

void ClockUpdate() {
    CClock::Update();
}

uint8_t ClockGetHours() {
    return CClock::GetGameClockHours();
}

uint8_t ClockGetMinutes() {
    return CClock::GetGameClockMinutes();
}

uint16_t ClockGetMinutesUntil(uint8_t h, uint8_t m) {
    return CClock::GetGameClockMinutesUntil(h, m);
}

float CurvesCalcCorrectedDist(float current, float total, float speedVariation, float* outT) {
    return CCurves::CalcCorrectedDist(current, total, speedVariation, outT);
}

void CurvesCalcPoint(const CVector& start, const CVector& end,
                     const CVector& startDir, const CVector& endDir,
                     float time, int32_t traversalMs, CVector& outPos, CVector& outSpeed) {
    CCurves::CalcCurvePoint(start, end, startDir, endDir, time, traversalMs, outPos, outSpeed);
}

uint32_t GetStaticRefSlotsAllocated() {
    return stm32_static_ref_count();
}

} // namespace upstream_gtasa
