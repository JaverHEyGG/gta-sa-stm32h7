/* ============================================================================
 * Upstream gta-reversed Runtime Bridge
 * Calls directly into 15 UNMODIFIED compiled upstream/gta-reversed/*.cpp files!
 * ============================================================================ */
#include "StdInc.h"
#include "KeyGen.h"
#include "Clock.h"
#include "Curves.h"
#include "cTransmission.h"
#include <string.h>

extern uint32_t stm32_static_ref_count();

/* Bridge CTimer static methods declared in StdInc.h to main engine CTimer */
extern "C" float    gta_engine_get_timestep(void);
extern "C" uint32_t gta_engine_get_time_ms(void);

float CTimer::GetTimeStep() { return gta_engine_get_timestep(); }
uint32_t CTimer::GetTimeInMS() { return gta_engine_get_time_ms(); }

/* Forward-declare pod layout matching UpstreamBridge.h */
namespace upstream_gtasa {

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
static_assert(sizeof(TransmissionPod) == sizeof(cTransmission), "Exact 0x68-byte ABI match!");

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

void TransmissionInitGears(TransmissionPod& pod) {
    cTransmission* t = reinterpret_cast<cTransmission*>(&pod);
    t->InitGearRatios();
}

float TransmissionCalcDriveAccel(TransmissionPod& pod, float gasPedal, uint8_t& currentGear,
                                 float& velocity, uint8_t allWheelsOnGround, uint8_t cheat) {
    cTransmission* t = reinterpret_cast<cTransmission*>(&pod);
    float gearChangeCount = 0.0f;
    return t->CalculateDriveAcceleration(gasPedal, currentGear, gearChangeCount, velocity,
                                         nullptr, nullptr, allWheelsOnGround, cheat);
}

/* Live ARM Cortex-M7 execution test across ALL 16 compiled unmodified upstream .cpp files! */
bool VerifyAll16UpstreamModules(uint32_t& outPassedCount) {
    uint32_t ok = 0;

    /* 1. KeyGen.cpp */
    if (CKeyGen::GetUppercaseKey("GREENWOO") == 0x41F347EAu) ok++;

    /* 2. Clock.cpp */
    if (CClock::GetGameClockMinutesUntil(CClock::GetGameClockHours(), CClock::GetGameClockMinutes()) == 0) ok++;

    /* 3. Curves.cpp */
    float outT = 0.0f;
    float cd = CCurves::CalcCorrectedDist(5.0f, 10.0f, 0.25f, &outT);
    if (cd > 3.5f && cd < 4.0f) ok++;

    /* 4. cTransmission.cpp */
    {
        cTransmission tr{};
        tr.m_nNumberOfGears = 5;
        tr.m_MaxVelocity = 140.0f * (0.277778f / 50.0f);
        tr.m_MaxReverseVelocity = -0.22f;
        tr.m_EngineAcceleration = 20.0f / 2500.0f;
        tr.m_EngineInertia = 10.0f;
        tr.InitGearRatios();
        uint8 gear = 1;
        float gc = 0.0f, vel = 0.05f, gas = 1.0f;
        float acc = tr.CalculateDriveAcceleration(gas, gear, gc, vel, nullptr, nullptr, 1, 0);
        if (acc > 0.005f && tr.m_aGears[1].MaxVelocity > 0.1f) ok++;
    }

    /* 5. Core/Vector.cpp */
    {
        CVector v3(3.0f, 4.0f, 12.0f);
        float m = v3.NormaliseAndMag();
        CVector cr = CrossProduct(CVector{1,0,0}, CVector{0,1,0});
        if (fabsf(m - 13.0f) < 1e-3f && fabsf(cr.z - 1.0f) < 1e-4f) ok++;
    }

    /* 6. Core/Vector2D.cpp */
    {
        CVector2D v2(3.0f, 4.0f);
        float mag = 0.0f;
        v2.Normalise(&mag);
        if (fabsf(mag - 5.0f) < 1e-4f && v2.ApproxEqualTo({0.6f, 0.8f}, 1e-3f)) ok++;
    }

    /* 7. Core/Rect.cpp */
    {
        CRect rc(5.0f, 15.0f, 15.0f, 25.0f);
        CVector2D pt(18.0f, 20.0f);
        bool clamped = rc.DoConstrainPoint(pt);
        CRect rc2(10.0f, 18.0f, 20.0f, 22.0f);
        if (clamped && fabsf(pt.x - 15.0f) < 1e-4f && rc.OverlapsWith(rc2)) ok++;
    }

    /* 8. Collision/Box.cpp */
    {
        CBox bx;
        bx.Set({5.0f, 5.0f, 5.0f}, {-2.0f, -2.0f, 0.0f});
        bx.Recalc();
        if (bx.IsPointInside({0.0f, 0.0f, 2.0f}) && bx.m_vecMin.x < 0.0f) ok++;
    }

    /* 9. Collision/Sphere.cpp */
    {
        CSphere sp;
        sp.Set(4.0f, {1.0f, 2.0f, 3.0f});
        if (sp.IsPointWithin({2.0f, 3.0f, 3.0f}) && !sp.IsPointWithin({10.0f, 0.0f, 0.0f})) ok++;
    }

    /* 10. Collision/BoundingBox.cpp */
    {
        CBoundingBox bb({-1.0f, -1.0f, -1.0f}, {2.0f, 2.0f, 2.0f});
        if (bb.IsPointWithin({1.0f, 1.0f, 1.0f}) && !bb.IsPointWithin({5.0f, 0.0f, 0.0f})) ok++;
    }

    /* 11. Collision/ColBox.cpp */
    {
        CColBox cb;
        cb.Set({0.0f, 0.0f, 0.0f}, {4.0f, 4.0f, 4.0f}, SURFACE_CONCRETE, 1, tColLighting(0x88));
        if (cb.GetSurfaceType() == SURFACE_CONCRETE && cb.m_vecMax.z == 4.0f) ok++;
    }

    /* 12. Collision/ColSphere.cpp */
    {
        CColSphere cs;
        cs.Set(2.0f, {0.0f, 5.0f, 0.0f}, SURFACE_METAL);
        CVector p1, p2;
        bool hit = cs.IntersectRay({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, p1, p2);
        if (hit && fabsf(p1.y - 3.0f) < 1e-3f && fabsf(p2.y - 7.0f) < 1e-3f) ok++;
    }

    /* 13. Collision/ColLine.cpp */
    {
        CColLine ln;
        ln.Set({0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f});
        if (fabsf(ln.DistTo({5.0f, 3.0f, 0.0f}) - 3.0f) < 1e-3f) ok++;
    }

    /* 14. Collision/ColPoint.cpp */
    {
        tColLighting light(0x0F); /* day=15, night=0 */
        float lvl = light.GetCurrentLighting(1.0f);
        if (lvl > 0.45f && lvl < 0.55f) ok++;
    }

    /* 15. Collision/ColTriangle.cpp */
    {
        CRect r = CColTriangle::GetBoundingRect({0, 1, 0}, {5, -2, 0}, {2, 4, 0});
        if (r.left == 0.0f && r.right == 5.0f && r.bottom == -2.0f && r.top == 4.0f) ok++;
    }

    /* 16. Collision/ColTrianglePlane.cpp */
    {
        CColTrianglePlane pl(CVector{0,0,0}, CVector{0,4,0}, CVector{4,0,0});
        CVector n;
        pl.GetNormal(n);
        if (n.z > 0.95f && pl.m_orientation == CColTrianglePlane::Orientation::POS_Z) ok++;
    }

    outPassedCount = ok;
    return (ok == 16u);
}

uint32_t GetStaticRefSlotsAllocated() {
    return stm32_static_ref_count();
}

uint32_t GetCompiledUpstreamFileCount() {
    return 16u;
}

} // namespace upstream_gtasa
