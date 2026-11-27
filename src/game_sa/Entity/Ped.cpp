/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Ped/Ped.cpp & PlayerPed.cpp
 * ============================================================================ */
#include "Ped.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"
#include "game_sa/HUD/Pad.h"
#include "game_sa/HUD/Hud.h"

void CWanted::Update() {
    if (m_nWantedLevel > 0) {
        uint32_t now = CTimer::GetTimeInMS();
        if (now - m_nLastTimeWantedDecreased > 25000u) {
            m_nWantedLevel--;
            m_nLastTimeWantedDecreased = now;
        }
    }
}

void CPed::Init(bool isPlayer, uint16_t modelIndex, const CVector& pos, float headingRad, RwRGBA shirtColor) {
    m_nType = ENTITY_TYPE_PED;
    m_bIsPlayer = isPlayer;
    m_nStatus = isPlayer ? STATUS_PLAYER : STATUS_PHYSICS;
    m_nModelIndex = modelIndex;
    m_colorTint = shirtColor;
    m_bUseTint = true;

    m_fMass = 70.0f;
    m_fTurnMass = 120.0f;
    m_fAirResistance = 0.92f;
    m_fElasticity = 0.05f;
    physicalFlags.bDisableTurnForce = 1;

    m_fCurrentRotation = headingRad;
    m_fAimingRotation = headingRad;
    m_matrix.SetRotateZ(headingRad);
    m_matrix.SetTranslateOnly(pos);
    m_vecWanderOrigin = pos;
    m_fWanderAngle = headingRad;
    m_bInVehicle = false;
    m_pVehicle = nullptr;
    m_fHealth = 100.0f;
    m_fArmour = isPlayer ? 50.0f : 0.0f;
    m_nMoney = 350;
}

bool CPed::TryEnterOrExitVehicle() {
    if (m_bInVehicle && m_pVehicle) {
        /* Exit car onto driver-side left door */
        CVector exitPos = m_pVehicle->GetPosition() - m_pVehicle->GetRight() * 1.95f;
        exitPos.z = CWorld::FindGroundZForCoord(exitPos.x, exitPos.y) + 0.95f;
        m_pVehicle->m_pDriver = nullptr;
        m_pVehicle->m_nStatus = STATUS_ABANDONED;
        m_pVehicle = nullptr;
        m_bInVehicle = false;
        SetPosn(exitPos);
        ResetMoveSpeed();
        CHud::SetHelpMessage("EXITED VEHICLE", 2000);
        return true;
    }

    /* Search nearest vehicle within 4.2m (exact GTA:SA enter-car radius) */
    CVehicle* best = CWorld::FindNearestVehicle(GetPosition(), 4.2f);
    if (best) {
        m_pVehicle = best;
        m_bInVehicle = true;
        best->m_pDriver = this;
        best->m_bTrafficAI = false;
        best->m_nStatus = STATUS_PLAYER;
        best->m_bHandbrakeOn = false;
        CHud::SetVehicleName(best->GetHandling().m_name, 3000);
        return true;
    }
    return false;
}

void CPed::FireWeapon() {
    uint32_t now = CTimer::GetTimeInMS();
    if (now - m_nLastShotTimeMs < 240u) return;
    if (m_activeWeapon != WEAPON_UNARMED && m_nAmmo == 0) return;

    m_nLastShotTimeMs = now;
    m_nMuzzleFlashTimer = 4;
    if (m_activeWeapon != WEAPON_UNARMED) m_nAmmo--;

    /* Raycast shot along facing vector */
    CVector start = GetPosition() + CVector(0.0f, 0.0f, 0.55f);
    CVector end   = start + GetForward() * 45.0f;
    CColPoint hitPt{};
    CEntity* hitEnt = CWorld::ProcessLineOfSight(start, end, hitPt, this);
    if (hitEnt) {
        if (hitEnt->GetIsTypeVehicle()) {
            CVehicle* v = static_cast<CVehicle*>(hitEnt);
            v->m_fHealth -= 45.0f;
            v->ApplyMoveForce(GetForward() * 45.0f);
            if (m_wanted.m_nWantedLevel < 2) {
                m_wanted.SetWantedLevel((uint8_t)(m_wanted.m_nWantedLevel + 1));
                m_wanted.m_nLastTimeWantedDecreased = now;
            }
        } else if (hitEnt->GetIsTypePed()) {
            CPed* p = static_cast<CPed*>(hitEnt);
            p->m_fHealth -= 35.0f;
            if (p->m_fHealth <= 0.0f) {
                p->m_fHealth = 0.0f;
                m_nMoney += 50;
            }
            if (m_wanted.m_nWantedLevel < 3) {
                m_wanted.SetWantedLevel((uint8_t)(m_wanted.m_nWantedLevel + 1));
                m_wanted.m_nLastTimeWantedDecreased = now;
            }
        }
    }
}

void CPed::ProcessPlayerControl() {
    const CPad& pad = CPad::GetPad(0);
    const float ts = CTimer::GetTimeStep();

    if (m_nMuzzleFlashTimer > 0) m_nMuzzleFlashTimer--;
    m_wanted.Update();

    if (pad.JustPressedEnterExit()) {
        TryEnterOrExitVehicle();
    }

    if (m_bInVehicle && m_pVehicle) {
        /* Route player inputs to driven CVehicle (exact GTA:SA steering lock & pedals) */
        const tHandlingData& h = m_pVehicle->GetHandling();
        float maxSteerRad = DegreesToRadians(h.m_fSteeringLock);
        float targetSteer = -pad.GetSteerLeftRight() * maxSteerRad;
        m_pVehicle->m_fSteerAngle += (targetSteer - m_pVehicle->m_fSteerAngle) * gtaClamp(0.28f * ts, 0.0f, 1.0f);

        float gas = pad.GetAccelerate();
        float brk = pad.GetBrakeReverse();
        float fwdVel = m_pVehicle->m_vecMoveSpeed.Dot(m_pVehicle->GetForward());

        if (brk > 0.1f && fwdVel > 0.02f) {
            m_pVehicle->m_fGasPedal = 0.0f;
            m_pVehicle->m_fBrakePedal = brk;
        } else if (brk > 0.1f) {
            m_pVehicle->m_fGasPedal = -brk;
            m_pVehicle->m_fBrakePedal = 0.0f;
        } else {
            m_pVehicle->m_fGasPedal = gas;
            m_pVehicle->m_fBrakePedal = 0.0f;
        }
        m_pVehicle->m_bHandbrakeOn = pad.GetHandbrake();

        /* Keep CJ synced to vehicle seat */
        SetPosn(m_pVehicle->GetPosition() + CVector(0.0f, 0.0f, 0.45f));
        m_fCurrentRotation = m_pVehicle->GetHeading();
        SetHeading(m_fCurrentRotation);
        return;
    }

    /* On-foot CJ movement: turn with A/D, walk/sprint with W/S, jump with Space */
    float turnInput = pad.GetSteerLeftRight(); /* -1 left, +1 right */
    float moveFwd   = pad.GetMoveForwardBack(); /* +1 fwd, -1 back */

    m_fCurrentRotation = CGeneral::LimitRadianAngle(m_fCurrentRotation - turnInput * 0.068f * ts);
    SetHeading(m_fCurrentRotation);

    /* GTA:SA on-foot speeds: walk ~0.075 m/tick (3.75 m/s), sprint ~0.135 m/tick (6.75 m/s) */
    float targetSpeed = pad.GetSprint() ? 0.135f : 0.085f;
    CVector desiredXY = GetForward() * (moveFwd * targetSpeed);
    m_vecMoveSpeed.x += (desiredXY.x - m_vecMoveSpeed.x) * gtaClamp(0.35f * ts, 0.0f, 1.0f);
    m_vecMoveSpeed.y += (desiredXY.y - m_vecMoveSpeed.y) * gtaClamp(0.35f * ts, 0.0f, 1.0f);

    if (fabsf(moveFwd) > 0.05f) {
        m_fWalkAnimPhase += 0.25f * ts * (pad.GetSprint() ? 1.5f : 1.0f);
    }

    if (pad.JustPressedJump() && m_bIsStanding) {
        /* Authentic GTA:SA CJ jump vertical impulse */
        m_vecMoveSpeed.z = 0.145f;
        m_bIsStanding = false;
    }

    if (pad.GetFire()) {
        FireWeapon();
    }
}

void CPed::ProcessNpcAI() {
    if (m_fHealth <= 0.0f) {
        ResetMoveSpeed();
        return;
    }
    const float ts = CTimer::GetTimeStep();
    /* Grove Street Families homies patrol gently around their cul-de-sac origin */
    m_fWanderAngle += 0.008f * ts;
    CVector target = m_vecWanderOrigin + CVector(cosf(m_fWanderAngle) * 4.5f, sinf(m_fWanderAngle) * 4.5f, 0.0f);
    CVector toTarget = target - GetPosition();
    toTarget.z = 0.0f;
    float dist = toTarget.Magnitude2D();
    if (dist > 0.25f) {
        m_fCurrentRotation = toTarget.Heading();
        SetHeading(m_fCurrentRotation);
        CVector dir = toTarget / dist;
        m_vecMoveSpeed.x = dir.x * 0.032f;
        m_vecMoveSpeed.y = dir.y * 0.032f;
        m_fWalkAnimPhase += 0.15f * ts;
    }
}

void CPed::ProcessPhysics() {
    if (m_bInVehicle) return;

    ApplyGravity();
    CVector prevPos = GetPosition();
    ApplyMoveSpeed();

    float groundZ = CWorld::FindGroundZForCoord(GetPosition().x, GetPosition().y);
    float pedFootOffset = 0.95f; /* Half CJ height = 0.95m (total 1.90m) */
    if (GetPosition().z <= groundZ + pedFootOffset) {
        GetPosition().z = groundZ + pedFootOffset;
        if (m_vecMoveSpeed.z < 0.0f) m_vecMoveSpeed.z = 0.0f;
        m_bIsStanding = true;
        physicalFlags.bOnSolidSurface = 1;
    } else {
        m_bIsStanding = false;
        physicalFlags.bOnSolidSurface = 0;
    }

    CWorld::ResolveEntityBuildingCollisions(*this, 0.45f);
    m_fMovingSpeed = DistanceBetweenPoints(prevPos, GetPosition());
}
