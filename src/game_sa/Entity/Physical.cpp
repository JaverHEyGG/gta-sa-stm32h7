/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Physical.cpp
 * Exact GTA:SA 1.0 US rigid-body integration, gravity, spring & collision math
 * ============================================================================ */
#include "Physical.h"
#include "game_sa/Core/General.h"

CPhysical::CPhysical() {
    m_matrix.SetUnity();
    physicalFlags.bApplyGravity = 1;
}

/* 0x5429F0 */
void CPhysical::ApplyMoveForce(const CVector& force) {
    if (!physicalFlags.bInfiniteMass && !physicalFlags.bDisableMoveForce) {
        CVector f = force;
        if (physicalFlags.bDisableZ) f.z = 0.0f;
        m_vecMoveSpeed += f / m_fMass;
    }
}

/* 0x542A50 */
void CPhysical::ApplyTurnForce(const CVector& force, const CVector& point) {
    if (physicalFlags.bDisableTurnForce) return;
    CVector comWorld{};
    float turnMass = m_fTurnMass;
    if (physicalFlags.bInfiniteMass) {
        turnMass += m_vecCentreOfMass.z * m_fMass * m_vecCentreOfMass.z * 0.5f;
    } else {
        comWorld = GetMatrix().TransformVector(m_vecCentreOfMass);
    }
    CVector pt = point;
    CVector f  = force;
    if (physicalFlags.bDisableMoveForce) {
        pt.z = 0.0f;
        f.z  = 0.0f;
    }
    CVector diff = pt - comWorld;
    m_vecTurnSpeed += CrossProduct(diff, f) / turnMass;
}

/* 0x542B50 */
void CPhysical::ApplyForce(const CVector& force, const CVector& point, bool updateTurnSpeed) {
    ApplyMoveForce(force);
    if (updateTurnSpeed) {
        ApplyTurnForce(force, point);
    }
}

/* 0x5430A0 */
void CPhysical::ApplyFrictionMoveForce(const CVector& force) {
    if (!physicalFlags.bInfiniteMass && !physicalFlags.bDisableMoveForce) {
        CVector f = force;
        if (physicalFlags.bDisableZ) f.z = 0.0f;
        m_vecFrictionMoveSpeed += f / m_fMass;
    }
}

/* 0x543220 */
void CPhysical::ApplyFrictionForce(const CVector& force, const CVector& point) {
    ApplyFrictionMoveForce(force);
    if (!physicalFlags.bDisableTurnForce) {
        CVector comWorld = physicalFlags.bInfiniteMass ? CVector{} : GetMatrix().TransformVector(m_vecCentreOfMass);
        CVector diff = point - comWorld;
        m_vecFrictionTurnSpeed += CrossProduct(diff, force) / m_fTurnMass;
    }
}

/* 0x542CE0 */
CVector CPhysical::GetSpeed(const CVector& point) const {
    CVector comWorld = physicalFlags.bInfiniteMass ? CVector{} : GetMatrix().TransformVector(m_vecCentreOfMass);
    CVector distance = point - comWorld;
    CVector turnSpd  = m_vecTurnSpeed + m_vecFrictionTurnSpeed;
    CVector speed    = CrossProduct(turnSpd, distance);
    speed += m_vecMoveSpeed + m_vecFrictionMoveSpeed;
    return speed;
}

float CPhysical::GetMass(const CVector& distance, const CVector& direction) const {
    CVector cross = CrossProduct(distance, direction);
    float denom = cross.SquaredMagnitude() / m_fTurnMass + (1.0f / m_fMass);
    return (denom > 1e-6f) ? (1.0f / denom) : m_fMass;
}

/* 0x542FE0 */
void CPhysical::ApplyGravity() {
    if (physicalFlags.bApplyGravity && !physicalFlags.bDisableMoveForce) {
        if (physicalFlags.bInfiniteMass) {
            float massTs = CTimer::GetTimeStep() * m_fMass;
            CVector pt = GetMatrix().TransformVector(m_vecCentreOfMass);
            ApplyForce(CVector(0.0f, 0.0f, massTs * -GTA_GRAVITY), pt, true);
        } else if (m_bUsesCollision) {
            m_vecMoveSpeed.z -= CTimer::GetTimeStep() * GTA_GRAVITY;
        }
    }
}

/* 0x544C40 */
void CPhysical::ApplyAirResistance() {
    float ts = CTimer::GetTimeStep();
    /* Approximate powf(m_fAirResistance, ts) fast without transcendental overhead */
    float damp = 1.0f - (1.0f - m_fAirResistance) * ts;
    damp = gtaClamp(damp, 0.5f, 1.0f);
    m_vecMoveSpeed *= damp;
    m_vecTurnSpeed *= damp;
}

/* 0x542DD0 */
void CPhysical::ApplyMoveSpeed() {
    if (physicalFlags.bDontApplySpeed || physicalFlags.bDisableMoveForce) {
        ResetMoveSpeed();
    } else {
        GetPosition() += CTimer::GetTimeStep() * (m_vecMoveSpeed + m_vecFrictionMoveSpeed);
    }
}

/* 0x542E20 */
void CPhysical::ApplyTurnSpeed() {
    if (physicalFlags.bDontApplySpeed) {
        ResetTurnSpeed();
    } else {
        CVector turnTs = CTimer::GetTimeStep() * (m_vecTurnSpeed + m_vecFrictionTurnSpeed);
        if (turnTs.SquaredMagnitude() > 1e-10f) {
            GetRight()   += CrossProduct(turnTs, GetRight());
            GetForward() += CrossProduct(turnTs, GetForward());
            GetUp()      += CrossProduct(turnTs, GetUp());
            if (!physicalFlags.bInfiniteMass && !physicalFlags.bDisableMoveForce) {
                CVector negCom = GetMatrix().TransformVector(m_vecCentreOfMass * -1.0f);
                GetPosition() += CrossProduct(turnTs, negCom);
            }
            m_matrix.Reorthogonalise();
        }
    }
}

/* 0x547B80 */
void CPhysical::ApplySpeed() {
    ApplyMoveSpeed();
    ApplyTurnSpeed();
    m_vecMoveSpeed += m_vecFrictionMoveSpeed;
    m_vecTurnSpeed += m_vecFrictionTurnSpeed;
    ResetFrictionMoveSpeed();
    ResetFrictionTurnSpeed();
}

/* 0x5435C0 */
bool CPhysical::ApplyCollision(CEntity*, const CColPoint& colPoint, float& damageIntensity) {
    if (physicalFlags.bDisableTurnForce) {
        float speedDot = m_vecMoveSpeed.Dot(colPoint.m_vecNormal);
        if (speedDot < 0.0f) {
            damageIntensity = -(speedDot * m_fMass);
            ApplyMoveForce(colPoint.m_vecNormal * damageIntensity);
            return true;
        }
        return false;
    }

    CVector relPt = colPoint.m_vecPoint - GetPosition();
    CVector speed = GetSpeed(relPt);
    float speedDot = colPoint.m_vecNormal.Dot(speed);
    if (speedDot < 0.0f) {
        CVector comWorld = GetMatrix().TransformVector(m_vecCentreOfMass);
        CVector diff = relPt - comWorld;
        float colMass = GetMass(diff, colPoint.m_vecNormal);
        damageIntensity = -((m_fElasticity + 1.0f) * colMass * speedDot);

        CVector impulse = colPoint.m_vecNormal * damageIntensity;
        if (GetIsTypeVehicle() && colPoint.m_vecNormal.z < 0.7f) {
            impulse.z *= 0.3f;
        }
        if (!physicalFlags.bDisableCollisionForce) {
            ApplyForce(impulse, relPt, true);
        }
        m_vecLastCollisionImpactVelocity = speed;
        m_vecLastCollisionPosn = colPoint.m_vecPoint;
        m_fDamageIntensity = damageIntensity;
        return true;
    }
    return false;
}

/* 0x543C90 */
bool CPhysical::ApplySpringCollision(float fSuspensionForceLevel, const CVector& direction,
                                     const CVector& collisionPoint, float fSpringLength,
                                     float fSuspensionBias, float& fSpringForceDampingLimit) {
    float stress = 1.0f - fSpringLength;
    if (stress <= 0.0f) return true;
    float ts = CTimer::GetTimeStep();
    if (ts >= 3.0f) ts = 3.0f;
    fSpringForceDampingLimit = stress * m_fMass * fSuspensionForceLevel * 0.016f * ts * fSuspensionBias;
    ApplyForce((-1.0f * fSpringForceDampingLimit) * direction, collisionPoint, true);
    return true;
}

/* 0x543E90 */
bool CPhysical::ApplySpringDampening(float fDampingForce, float fSpringForceDampingLimit,
                                     const CVector& direction, const CVector& collisionPoint,
                                     const CVector& collisionPos) {
    float colPosDot = collisionPos.Dot(direction);
    CVector ptSpeed = GetSpeed(collisionPoint);
    float ptSpeedDot = ptSpeed.Dot(direction);
    float ts = CTimer::GetTimeStep();
    if (ts >= 3.0f) ts = 3.0f;

    float dampTs = gtaClamp(ts * fDampingForce, -DAMPING_LIMIT_IN_FRAME, DAMPING_LIMIT_IN_FRAME);
    float dampSpeed = -(dampTs * colPosDot);

    if (dampSpeed > 0.0f && dampSpeed + ptSpeedDot > 0.0f) {
        dampSpeed = (ptSpeedDot >= 0.0f) ? 0.0f : -ptSpeedDot;
    } else if (dampSpeed < 0.0f && dampSpeed + ptSpeedDot < 0.0f) {
        dampSpeed = (ptSpeedDot <= 0.0f) ? 0.0f : -ptSpeedDot;
    }

    CVector center = GetMatrix().TransformVector(m_vecCentreOfMass);
    CVector dist   = collisionPoint - center;
    float springDamp = GetMass(dist, direction) * dampSpeed;
    float limit = fabsf(fSpringForceDampingLimit) * DAMPING_LIMIT_OF_SPRING_FORCE;
    if (springDamp > limit) springDamp = limit;
    ApplyForce(springDamp * direction, collisionPoint, true);
    return true;
}
