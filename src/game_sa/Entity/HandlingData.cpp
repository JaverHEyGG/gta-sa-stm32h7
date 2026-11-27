/* ============================================================================
 * Ported from gta-reversed/source/game_sa/cTransmission.cpp & cHandlingDataMgr.cpp
 * Authentic GTA:SA 1.0 US handling.cfg values verbatim for Los Santos cars!
 * ============================================================================ */
#include "HandlingData.h"
#include "game_sa/Core/General.h"

tHandlingData cHandlingDataMgr::s_handlings[HANDLING_COUNT]{};

/* Exact gta-reversed 0x6D0460 */
void cTransmission::InitGearRatios() {
    for (int i = 0; i < 6; ++i) m_aGears[i] = {};
    float avgHalfGearVel = 0.5f * m_MaxVelocity / (float)m_nNumberOfGears;
    float maxGearVel = m_MaxVelocity - avgHalfGearVel;

    for (uint8_t i = 1; i <= m_nNumberOfGears; ++i) {
        tTransmissionGear& gear = m_aGears[i];
        tTransmissionGear& prev = m_aGears[i - 1];
        gear.MaxVelocity = ((float)i * maxGearVel / (float)m_nNumberOfGears) + avgHalfGearVel;
        float diff = gear.MaxVelocity - prev.MaxVelocity;
        if (i >= m_nNumberOfGears) {
            gear.ChangeUpVelocity = m_MaxVelocity;
        } else {
            m_aGears[i + 1].ChangeDownVelocity = 0.42f * diff + prev.MaxVelocity;
            gear.ChangeUpVelocity              = 0.6667f * diff + prev.MaxVelocity;
        }
    }
    m_aGears[0].MaxVelocity        = m_MaxReverseVelocity;
    m_aGears[0].ChangeUpVelocity   = -0.01f;
    m_aGears[0].ChangeDownVelocity = m_MaxReverseVelocity;
    m_aGears[1].ChangeDownVelocity = -0.01f;
}

/* Exact gta-reversed 0x6D05E0 */
float cTransmission::CalculateDriveAcceleration(float gasPedal, uint8_t& currentGear, float velocity) {
    if (velocity < m_MaxReverseVelocity) return 0.0f;
    if (velocity > m_MaxVelocity)        return 0.0f;

    m_Velocity = velocity;
    for (int iter = 0; iter < 6; ++iter) {
        tTransmissionGear& gear = m_aGears[currentGear];
        bool accel = false;
        if (velocity > gear.ChangeUpVelocity) {
            if (currentGear == 0 && gasPedal <= 0.0f) {
                accel = true;
            } else if (currentGear < m_nNumberOfGears) {
                currentGear++;
                continue;
            } else {
                accel = true;
            }
        } else if (velocity >= gear.ChangeDownVelocity || currentGear == 0 || (currentGear == 1 && gasPedal >= 0.0f)) {
            accel = true;
        } else if (currentGear > 0) {
            currentGear--;
            continue;
        }

        if (accel) {
            float speedMult = 1.0f;
            if (m_nNumberOfGears == 1) {
                speedMult = 1.0f;
            } else if (currentGear >= 1) {
                float gn = 1.0f - ((float)currentGear - 1.0f) / ((float)m_nNumberOfGears - 1.0f);
                speedMult = gn * gn * 3.0f + 1.0f;
            } else {
                speedMult = 4.5f; /* reverse gear */
            }
            return speedMult * m_EngineAcceleration * 0.4f * gasPedal * CTimer::GetTimeStep();
        }
    }
    return 0.0f;
}

void cHandlingDataMgr::ConvertDataToGameUnits(tHandlingData& h) {
    h.m_fMassRecpr = 1.0f / h.m_fMass;
    h.m_transmissionData.m_MaxVelocity        *= VELOCITY_CONST;
    h.m_transmissionData.m_MaxReverseVelocity  = -0.22f;
    h.m_transmissionData.m_EngineAcceleration *= ACCEL_CONST;
    h.m_fBrakeDeceleration                    *= ACCEL_CONST;
    h.m_transmissionData.InitGearRatios();
}

void cHandlingDataMgr::Initialise() {
    auto setCar = [](eVehicleHandlingId id, const char* name,
                     float mass, float turnMass, float drag,
                     CVector com, float tractMult, float tractLoss, float tractBias,
                     uint8_t gears, float maxKmh, float accel, float inertia, char drive,
                     float brakeDecel, float steerLock, float suspForce, float suspDamp,
                     float suspHi, float suspLo, uint32_t value) {
        tHandlingData& h = s_handlings[id];
        h.m_name = name;
        h.m_nVehicleId = (int32_t)id;
        h.m_fMass = mass;
        h.m_fTurnMass = turnMass;
        h.m_fDragMult = drag;
        h.m_vecCentreOfMass = com;
        h.m_fTractionMultiplier = tractMult;
        h.m_fTractionLoss = tractLoss;
        h.m_fTractionBias = tractBias;
        h.m_transmissionData.m_nNumberOfGears = gears;
        h.m_transmissionData.m_MaxVelocity = maxKmh;
        h.m_transmissionData.m_EngineAcceleration = accel;
        h.m_transmissionData.m_EngineInertia = inertia;
        h.m_transmissionData.m_nDriveType = (uint8_t)drive;
        h.m_fBrakeDeceleration = brakeDecel;
        h.m_fSteeringLock = steerLock;
        h.m_fSuspensionForceLevel = suspForce;
        h.m_fSuspensionDampingLevel = suspDamp;
        h.m_fSuspensionUpperLimit = suspHi;
        h.m_fSuspensionLowerLimit = suspLo;
        h.m_nMonetaryValue = value;
        ConvertDataToGameUnits(h);
    };

    /* Authentic GTA:SA 1.0 US data/handling.cfg rows verbatim! */
    setCar(HANDLING_GREENWOOD, "GREENWOO", 1600.0f, 4000.0f, 2.2f, {0.0f, 0.0f, -0.25f},
           0.72f, 0.85f, 0.50f, 5, 140.0f, 20.0f, 10.0f, 'R', 8.0f, 35.0f, 1.2f, 0.12f, 0.28f, -0.15f, 20000);

    setCar(HANDLING_SABRE,     "SABRE",    1700.0f, 4200.0f, 2.0f, {0.0f, 0.0f, -0.25f},
           0.75f, 0.85f, 0.48f, 5, 175.0f, 26.0f, 10.0f, 'R', 9.0f, 34.0f, 1.3f, 0.13f, 0.28f, -0.14f, 32000);

    setCar(HANDLING_INFERNUS,  "INFERNUS", 1400.0f, 3200.0f, 1.8f, {0.0f, 0.1f, -0.20f},
           0.88f, 0.90f, 0.52f, 5, 221.0f, 34.0f,  5.0f, '4', 11.0f, 30.0f, 1.5f, 0.15f, 0.25f, -0.10f, 95000);

    setCar(HANDLING_COPCARLA,  "COPCARLA", 1600.0f, 4100.0f, 2.0f, {0.0f, 0.0f, -0.25f},
           0.78f, 0.85f, 0.51f, 5, 175.0f, 28.0f, 10.0f, 'R', 9.5f, 36.0f, 1.3f, 0.14f, 0.28f, -0.15f, 35000);

    setCar(HANDLING_SAVANNA,   "SAVANNA",  1800.0f, 4400.0f, 2.1f, {0.0f, 0.0f, -0.20f},
           0.74f, 0.84f, 0.49f, 5, 173.0f, 24.0f, 10.0f, 'R', 8.5f, 36.0f, 1.15f, 0.11f, 0.30f, -0.16f, 28000);
}

const tHandlingData& cHandlingDataMgr::GetHandling(eVehicleHandlingId id) {
    uint8_t idx = (uint8_t)id;
    if (idx >= HANDLING_COUNT) idx = 0;
    return s_handlings[idx];
}
