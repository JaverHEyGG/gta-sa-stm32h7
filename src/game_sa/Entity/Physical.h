#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Physical.h
 * Exact GTA:SA 1.0 US rigid-body dynamics (50 Hz timestep, -0.008 gravity)
 * ============================================================================ */
#include "Entity.h"

class CPhysical : public CEntity {
public:
    /* Exact GTA:SA gravity constant (0x542FE0): -0.008 m/(tick^2) at 50 Hz = -20 m/s^2 */
    static constexpr float GTA_GRAVITY = 0.008f;
    static constexpr float DAMPING_LIMIT_IN_FRAME = 0.8f;
    static constexpr float DAMPING_LIMIT_OF_SPRING_FORCE = 2.0f;

    CVector m_vecMoveSpeed{};
    CVector m_vecTurnSpeed{};
    CVector m_vecFrictionMoveSpeed{};
    CVector m_vecFrictionTurnSpeed{};
    CVector m_vecCentreOfMass{};
    CVector m_vecLastCollisionImpactVelocity{};
    CVector m_vecLastCollisionPosn{};

    float   m_fMass          = 100.0f;
    float   m_fTurnMass      = 200.0f;
    float   m_fAirResistance = 0.995f;
    float   m_fElasticity    = 0.1f;
    float   m_fMovingSpeed   = 0.0f;
    float   m_fDamageIntensity = 0.0f;
    eSurfaceType m_nContactSurface = SURFACE_DEFAULT;

    struct {
        uint32_t bApplyGravity         : 1;
        uint32_t bDisableMoveForce     : 1;
        uint32_t bDisableTurnForce     : 1;
        uint32_t bDisableZ             : 1;
        uint32_t bInfiniteMass         : 1;
        uint32_t bOnSolidSurface       : 1;
        uint32_t bDontApplySpeed       : 1;
        uint32_t bDisableCollisionForce: 1;
        uint32_t bSubmergedInWater     : 1;
    } physicalFlags{};

    CPhysical();

    void ResetMoveSpeed()         { m_vecMoveSpeed.Reset(); }
    void ResetTurnSpeed()         { m_vecTurnSpeed.Reset(); }
    void ResetFrictionMoveSpeed() { m_vecFrictionMoveSpeed.Reset(); }
    void ResetFrictionTurnSpeed() { m_vecFrictionTurnSpeed.Reset(); }

    /* Exact gta-reversed CPhysical methods */
    void    ApplyMoveForce(const CVector& force);
    void    ApplyMoveForce(float x, float y, float z) { ApplyMoveForce(CVector(x, y, z)); }
    void    ApplyTurnForce(const CVector& force, const CVector& point);
    void    ApplyForce(const CVector& force, const CVector& point, bool updateTurnSpeed);
    void    ApplyFrictionMoveForce(const CVector& force);
    void    ApplyFrictionForce(const CVector& force, const CVector& point);

    CVector GetSpeed(const CVector& point) const;
    float   GetMass(const CVector& distance, const CVector& direction) const;

    void    ApplyGravity();
    void    ApplyAirResistance();
    void    ApplyMoveSpeed();
    void    ApplyTurnSpeed();
    void    ApplySpeed();

    bool    ApplyCollision(CEntity* entity, const CColPoint& colPoint, float& damageIntensity);
    bool    ApplySpringCollision(float fSuspensionForceLevel, const CVector& direction,
                                 const CVector& collisionPoint, float fSpringLength,
                                 float fSuspensionBias, float& fSpringForceDampingLimit);
    bool    ApplySpringDampening(float fDampingForce, float fSpringForceDampingLimit,
                                 const CVector& direction, const CVector& collisionPoint,
                                 const CVector& collisionPos);
};
