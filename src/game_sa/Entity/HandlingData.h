#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/tHandlingData.h & cHandlingDataMgr.h
 * Uses DIRECTLY-COMPILED UNMODIFIED upstream cTransmission.cpp (0x6D0460/0x6D05E0)
 * + Supports streaming genuine GTA:SA 1.0 US data/handling.cfg from SDMMC1!
 * ============================================================================ */
#include "game_sa/Core/Vector.h"
#include "upstream_compat/UpstreamBridge.h"
#include <stdint.h>

enum eVehicleHandlingId : uint8_t {
    HANDLING_GREENWOOD = 0, /* Sweet's iconic Grove Street sedan (Model 492) */
    HANDLING_SABRE     = 1, /* Classic muscle car (Model 475) */
    HANDLING_INFERNUS  = 2, /* Los Santos supercar (Model 411) */
    HANDLING_COPCARLA  = 3, /* LAPD Police Cruiser (Model 596) */
    HANDLING_SAVANNA   = 4, /* Grove Street Lowrider (Model 567) */
    HANDLING_COUNT
};

/* Wraps ABI-exact 0x68-byte upstream cTransmission and invokes compiled upstream cTransmission.cpp! */
class cVehicleTransmission {
public:
    upstream_gtasa::TransmissionPod m_pod{};

    uint8_t&  m_nNumberOfGears()     { return m_pod.m_nNumberOfGears; }
    uint8_t   m_nNumberOfGears() const { return m_pod.m_nNumberOfGears; }

    void InitGearRatios() {
        upstream_gtasa::TransmissionInitGears(m_pod);
    }

    float CalculateDriveAcceleration(float gasPedal, uint8_t& currentGear, float velocity) {
        float vel = velocity;
        return upstream_gtasa::TransmissionCalcDriveAccel(m_pod, gasPedal, currentGear, vel, 1, 0);
    }
};

struct tHandlingData {
    char                 m_name[16]{};
    int32_t              m_nVehicleId = 0;
    float                m_fMass = 1500.0f;
    float                m_fMassRecpr = 1.0f / 1500.0f;
    float                m_fTurnMass = 3600.0f;
    float                m_fDragMult = 2.0f;
    CVector              m_vecCentreOfMass{0.0f, 0.0f, -0.2f};
    float                m_fTractionMultiplier = 0.75f;
    float                m_fTractionLoss       = 0.85f;
    float                m_fTractionBias       = 0.50f;
    cVehicleTransmission m_transmissionData{};
    float                m_fBrakeDeceleration  = 8.0f;
    float                m_fBrakeBias          = 0.52f;
    float                m_fSteeringLock       = 35.0f; /* degrees */
    float                m_fSuspensionForceLevel   = 1.2f;
    float                m_fSuspensionDampingLevel = 0.12f;
    float                m_fSuspensionUpperLimit   = 0.28f;
    float                m_fSuspensionLowerLimit   = -0.15f;
    float                m_fSuspensionBiasFrontRear = 0.5f;
    float                m_fCollisionDamageMultiplier = 0.6f;
    uint32_t             m_nMonetaryValue = 25000;
};

class cHandlingDataMgr {
public:
    /* Exact gta-reversed unit conversion constants (cHandlingDataMgr.cpp) */
    static constexpr float ACCEL_CONST    = 1.0f / (50.0f * 50.0f);  /* 0.0004 */
    static constexpr float VELOCITY_CONST = 0.277778f / 50.0f;       /* km/h -> m/tick */

    static void Initialise();
    static uint32_t LoadFromHandlingCfgText(const char* text, size_t len);
    static const tHandlingData& GetHandling(eVehicleHandlingId id);
    static void ConvertDataToGameUnits(tHandlingData& h);
    static uint32_t GetLoadedCfgLineCount() { return s_cfgLoadedCount; }

private:
    static tHandlingData s_handlings[HANDLING_COUNT];
    static uint32_t      s_cfgLoadedCount;
};
