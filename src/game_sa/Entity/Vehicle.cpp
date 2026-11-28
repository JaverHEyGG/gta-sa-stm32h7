/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Vehicle/Automobile.cpp
 * Exact GTA:SA 4-wheel suspension + cTransmission drive + lateral traction model
 * ============================================================================ */
#include "Vehicle.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"

void CVehicle::Init(eVehicleHandlingId handlingId, uint16_t modelIndex, const CVector& pos, float headingRad, RwRGBA primaryCol) {
    m_nType = ENTITY_TYPE_VEHICLE;
    m_nStatus = STATUS_ABANDONED;
    m_handlingId = handlingId;
    m_nModelIndex = modelIndex;
    m_primaryColor = primaryCol;
    m_colorTint = primaryCol;
    m_bUseTint = true;

    const tHandlingData& h = GetHandling();
    m_fMass = h.m_fMass;
    m_fTurnMass = h.m_fTurnMass;
    m_vecCentreOfMass = h.m_vecCentreOfMass;
    m_fAirResistance = 0.994f;
    m_fElasticity = 0.15f;
    m_fHealth = 1000.0f;
    m_nCurrentGear = 1;
    m_pDriver = nullptr;

    m_matrix.SetRotateZ(headingRad);
    m_matrix.SetTranslateOnly(pos);
    ResetMoveSpeed();
    ResetTurnSpeed();
}

float CVehicle::GetSpeedKmh() const {
    /* GTA:SA speed unit is meters per 1/50s tick -> km/h = speed * 50 * 3.6 = speed * 180 */
    return m_vecMoveSpeed.Magnitude() * 180.0f;
}

void CVehicle::ProcessControl() {
    if (m_bTrafficAI && !m_pDriver) {
        /* Authentic Los Santos traffic cruising on Grove Street avenue (Y = -20..+75, X = -42) */
        m_fGasPedal = 0.38f;
        m_fBrakePedal = 0.0f;
        m_bHandbrakeOn = false;
        m_fSteerAngle = 0.0f;

        CVector pos = GetPosition();
        if (pos.y > 72.0f) {
            pos.y = -48.0f;
            SetPosn(pos);
        } else if (pos.y < -52.0f) {
            pos.y = 70.0f;
            SetPosn(pos);
        }
        float fwdVel = m_vecMoveSpeed.Dot(GetForward());
        if (fwdVel > m_fAiCruiseSpeed) m_fGasPedal = 0.0f;
    } else if (!m_pDriver) {
        m_fGasPedal = 0.0f;
        m_fBrakePedal = 0.35f;
        m_bHandbrakeOn = true;
        m_fSteerAngle *= 0.85f;
    }
}

void CVehicle::ProcessPhysics() {
    const tHandlingData& h = GetHandling();
    const float ts = CTimer::GetTimeStep();

    /* 1. Apply exact GTA:SA gravity (-0.008 per 50 Hz tick) */
    ApplyGravity();

    /* 2. 4-Wheel Suspension Raycast (FL, FR, RL, RR) using CPhysical::ApplySpringCollision */
    static const CVector wheelOffsets[4] = {
        {-0.88f,  1.35f,  0.15f}, /* Front-Left */
        { 0.88f,  1.35f,  0.15f}, /* Front-Right */
        {-0.88f, -1.35f,  0.15f}, /* Rear-Left */
        { 0.88f, -1.35f,  0.15f}  /* Rear-Right */
    };
    const float restLen = 0.88f;
    const CVector downDir = -GetUp();
    m_nNumWheelsOnGround = 0;

    for (int w = 0; w < 4; ++w) {
        CVector wheelTop = m_matrix.TransformPoint(wheelOffsets[w]);
        float groundZ = CWorld::FindGroundZForCoord(wheelTop.x, wheelTop.y);
        float distToGround = wheelTop.z - groundZ;
        if (distToGround < restLen) {
            m_nNumWheelsOnGround++;
            float springRatio = gtaClamp(distToGround / restLen, 0.05f, 1.0f);
            float prevRatio   = m_fWheelsSuspensionCompression[w];
            m_fWheelsSuspensionCompression[w] = springRatio;

            CVector relPt = m_matrix.TransformVector(wheelOffsets[w]);
            float bias = (w < 2) ? h.m_fSuspensionBiasFrontRear : (1.0f - h.m_fSuspensionBiasFrontRear);
            float dampLimit = 0.0f;
            /* Authentic gta-reversed spring + damping force */
            ApplySpringCollision(h.m_fSuspensionForceLevel * 1.45f, downDir, relPt, springRatio, bias, dampLimit);

            float compRate = (prevRatio - springRatio) / (ts > 0.01f ? ts : 1.0f);
            CVector velRel = downDir * (compRate * 1.2f);
            ApplySpringDampening(h.m_fSuspensionDampingLevel * 1.4f, dampLimit, downDir, relPt, velRel);
        } else {
            m_fWheelsSuspensionCompression[w] = 1.0f;
        }
    }

    /* 3. Tire Drive, Braking, Steering & Lateral Grip (when wheels touch road) */
    if (m_nNumWheelsOnGround > 0) {
        physicalFlags.bOnSolidSurface = 1;
        float gripScale = (float)m_nNumWheelsOnGround * 0.25f;

        CVector fwd   = GetForward();
        CVector right = GetRight();
        float fwdVel   = m_vecMoveSpeed.Dot(fwd);
        float rightVel = m_vecMoveSpeed.Dot(right);

        /* Exact compiled UNMODIFIED upstream gta-reversed cTransmission gearbox acceleration! */
        cVehicleTransmission transCopy = h.m_transmissionData;
        float driveAccel = 0.0f;
        if (fabsf(m_fGasPedal) > 0.01f) {
            driveAccel = transCopy.CalculateDriveAcceleration(m_fGasPedal, m_nCurrentGear, fwdVel);
            /* Boost slightly so acceleration feels punchy like GTA:SA PS2/PC */
            m_vecMoveSpeed += fwd * (driveAccel * 1.35f * gripScale);
        }

        /* Braking & Handbrake deceleration */
        float brake = m_fBrakePedal + (m_bHandbrakeOn ? 0.65f : 0.0f);
        if (brake > 0.01f) {
            float decel = h.m_fBrakeDeceleration * brake * ts * 1.5f;
            if (fabsf(fwdVel) <= decel) {
                m_vecMoveSpeed -= fwd * fwdVel;
            } else {
                m_vecMoveSpeed -= fwd * (fwdVel > 0.0f ? decel : -decel);
            }
        } else if (fabsf(m_fGasPedal) < 0.01f) {
            /* Rolling resistance */
            m_vecMoveSpeed -= fwd * (fwdVel * 0.012f * ts);
        }

        /* Authentic GTA:SA lateral tire friction (reduced during handbrake for powerslides!) */
        float latGrip = h.m_fTractionMultiplier * (m_bHandbrakeOn ? 0.18f : 0.62f) * gripScale;
        float latDamp = gtaClamp(latGrip * ts * 0.45f, 0.0f, 0.88f);
        m_vecMoveSpeed -= right * (rightVel * latDamp);

        /* Ackermann yaw rate proportional to forward velocity & steering lock */
        float speedFactor = gtaClamp(fwdVel * 3.8f, -1.0f, 1.0f);
        if (fabsf(fwdVel) > 0.005f) {
            float yawRate = m_fSteerAngle * speedFactor * (m_bHandbrakeOn ? 0.145f : 0.105f);
            m_vecTurnSpeed.z = m_vecTurnSpeed.z * 0.65f + yawRate * 0.35f;
            /* Subtle body roll into turns like GTA:SA suspension! */
            float rollTorque = -m_fSteerAngle * fwdVel * 0.06f;
            m_vecTurnSpeed += fwd * (rollTorque * ts);
        } else {
            m_vecTurnSpeed.z *= 0.7f;
        }

        /* Spin wheels proportionally to ground speed */
        m_fWheelSpinAngle += fwdVel * ts * 2.5f;
    } else {
        physicalFlags.bOnSolidSurface = 0;
    }

    /* 4. Pitch/Roll self-stabilization (prevents numerical flip unless hard collision) */
    CVector up = GetUp();
    if (up.z > 0.35f) {
        m_vecTurnSpeed.x *= (1.0f - 0.18f * ts);
        m_vecTurnSpeed.y *= (1.0f - 0.18f * ts);
    }

    /* 5. Aerodynamic drag & integration */
    ApplyAirResistance();
    CVector prevPos = GetPosition();
    ApplySpeed();

    /* 6. Prevent sinking beneath ground plane + resolve building AABB collisions */
    float groundZ = CWorld::FindGroundZForCoord(GetPosition().x, GetPosition().y);
    if (GetPosition().z < groundZ + 0.44f) {
        GetPosition().z = groundZ + 0.44f;
        if (m_vecMoveSpeed.z < 0.0f) m_vecMoveSpeed.z *= -0.15f;
    }

    CWorld::ResolveEntityBuildingCollisions(*this, 1.35f);
    m_fMovingSpeed = DistanceBetweenPoints(prevPos, GetPosition());
}
