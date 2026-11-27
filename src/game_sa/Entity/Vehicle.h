#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Vehicle/Vehicle.h & Automobile.h
 * Authentic 4-wheel suspension, cTransmission gearbox, Ackermann steering & drift
 * ============================================================================ */
#include "Physical.h"
#include "HandlingData.h"

class CPed;

class CVehicle : public CPhysical {
public:
    eVehicleHandlingId m_handlingId   = HANDLING_GREENWOOD;
    CPed*              m_pDriver      = nullptr;
    RwRGBA             m_primaryColor {65, 130, 75, 255};   /* Grove Street Green */
    RwRGBA             m_secondaryColor{225, 225, 215, 255};

    /* Authentic GTA:SA vehicle control inputs */
    float   m_fGasPedal       = 0.0f; /* -1..+1 */
    float   m_fBrakePedal     = 0.0f; /* 0..1 */
    float   m_fSteerAngle     = 0.0f; /* radians */
    bool    m_bHandbrakeOn    = false;
    bool    m_bSirenOrAlarm   = false;
    bool    m_bLightsOn       = true;

    /* Gearbox & 4-wheel suspension state */
    uint8_t m_nCurrentGear    = 1;
    float   m_fWheelSpinAngle = 0.0f;
    float   m_fWheelsSuspensionCompression[4]{1.0f, 1.0f, 1.0f, 1.0f};
    uint8_t m_nNumWheelsOnGround = 0;
    float   m_fHealth         = 1000.0f; /* GTA:SA full car health = 1000.0 */

    /* Simple AI traffic loop */
    bool    m_bTrafficAI      = false;
    float   m_fAiOrbitAngle   = 0.0f;
    float   m_fAiCruiseSpeed  = 0.16f; /* ~29 km/h */

    void Init(eVehicleHandlingId handlingId, uint16_t modelIndex, const CVector& pos, float headingRad, RwRGBA primaryCol);
    void ProcessControl();
    void ProcessPhysics();
    float GetSpeedKmh() const;
    const tHandlingData& GetHandling() const { return cHandlingDataMgr::GetHandling(m_handlingId); }
};
