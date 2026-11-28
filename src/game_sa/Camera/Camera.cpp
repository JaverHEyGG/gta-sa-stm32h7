/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Camera/Camera.cpp
 * ============================================================================ */
#include "Camera.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"
#include "game_sa/World/TimeCycle.h"
#include "game_sa/HUD/Pad.h"
#include "rw_rasterizer.h"

CCamera TheCamera;

void CCamera::Initialise() {
    m_rwCam.width      = rw::FB_WIDTH;
    m_rwCam.height     = rw::FB_HEIGHT;
    m_rwCam.nearPlane  = 0.45f;
    m_rwCam.farPlane   = 185.0f;
    m_rwCam.fovDegrees = 68.0f;
    m_mode             = MODE_FOLLOWPED;
    m_bFirstPerson     = false;

    CPed* cj = CWorld::FindPlayerPed();
    if (cj) {
        m_fCamYaw   = cj->GetHeading();
        m_vecSource = cj->GetPosition() - cj->GetForward() * 5.2f + CVector(0.0f, 0.0f, 2.0f);
    }
    Process();
}

void CCamera::CycleCameraMode() {
    m_bFirstPerson = !m_bFirstPerson;
}

void CCamera::Process() {
    CPed* cj = CWorld::FindPlayerPed();
    if (!cj) return;

    const float ts = CTimer::GetTimeStep();
    CVehicle* car = cj->m_bInVehicle ? cj->m_pVehicle : nullptr;

    CVector targetPos;
    float desiredYaw;
    float distBack;
    float heightOff;
    float fovTarget;

    if (m_bFirstPerson) {
        m_mode = MODE_1STPERSON;
        if (car) {
            m_vecSource = car->GetPosition() + car->GetForward() * 0.4f + CVector(0.0f, 0.0f, 1.35f);
            m_vecFront  = car->GetForward();
            m_vecFront.z -= 0.06f;
        } else {
            m_vecSource = cj->GetPosition() + CVector(0.0f, 0.0f, 0.72f);
            m_vecFront  = cj->GetForward();
            m_vecFront.z -= 0.05f;
        }
        m_vecFront.Normalise();
        fovTarget = 74.0f;
        cj->m_bIsVisible = false;
    } else {
        cj->m_bIsVisible = !cj->m_bInVehicle;
        if (car) {
            m_mode     = MODE_CAM_ON_A_STRING;
            targetPos  = car->GetPosition() + CVector(0.0f, 0.0f, 1.35f);
            desiredYaw = car->GetHeading();
            float speedKmh = car->GetSpeedKmh();
            distBack   = 6.4f + gtaClamp(speedKmh * 0.015f, 0.0f, 2.0f);
            heightOff  = 2.35f;
            fovTarget  = 68.0f + gtaClamp(speedKmh * 0.08f, 0.0f, 12.0f);
        } else {
            m_mode     = MODE_FOLLOWPED;
            targetPos  = cj->GetPosition() + CVector(0.0f, 0.0f, 0.78f);
            desiredYaw = cj->GetHeading();
            distBack   = 5.2f;
            heightOff  = 1.65f;
            fovTarget  = 68.0f;
        }

        /* Smooth spring yaw follow (classic GTA:SA lag behind CJ/car) + live Arrow-key orbit */
        const CPad& pad = CPad::GetPad(0);
        float camOrbit = pad.GetCamYawInput();
        if (fabsf(camOrbit) > 0.05f) {
            m_fCamYaw = CGeneral::LimitRadianAngle(m_fCamYaw - camOrbit * 0.06f * ts);
        } else {
            float yawDiff = CGeneral::LimitRadianAngle(desiredYaw - m_fCamYaw);
            m_fCamYaw = CGeneral::LimitRadianAngle(m_fCamYaw + yawDiff * gtaClamp(0.14f * ts, 0.0f, 1.0f));
        }
        m_fCamPitch = gtaClamp(m_fCamPitch + pad.GetCamPitchInput() * 0.03f * ts, -0.45f, 0.35f);

        CVector backDir(sinf(m_fCamYaw), -cosf(m_fCamYaw), 0.0f);
        CVector idealPos = targetPos + backDir * distBack + CVector(0.0f, 0.0f, heightOff + m_fCamPitch * 2.5f);

        /* Camera collision pullback so camera never clips behind buildings */
        CColPoint hit{};
        if (CWorld::ProcessLineOfSight(targetPos, idealPos, hit, car ? (CEntity*)car : (CEntity*)cj)) {
            idealPos = hit.m_vecPoint - (idealPos - targetPos).Normalized() * 0.4f;
        }

        float groundZ = CWorld::FindGroundZForCoord(idealPos.x, idealPos.y);
        if (idealPos.z < groundZ + 0.6f) idealPos.z = groundZ + 0.6f;

        float followAlpha = gtaClamp(0.24f * ts, 0.0f, 1.0f);
        m_vecSource += (idealPos - m_vecSource) * followAlpha;
        m_vecFront = (targetPos - m_vecSource).Normalized();
    }

    m_rwCam.fovDegrees += (fovTarget - m_rwCam.fovDegrees) * 0.15f;
    m_rwCam.farPlane    = CTimeCycle::GetLighting().fogEnd;

    CVector worldUp(0.0f, 0.0f, 1.0f);
    CVector right = CrossProduct(m_vecFront, worldUp).Normalized();
    CVector up    = CrossProduct(right, m_vecFront).Normalized();
    m_vecUp = up;

    m_rwCam.frame.right = right;
    m_rwCam.frame.up    = m_vecFront; /* GTA:SA forward */
    m_rwCam.frame.at    = up;         /* GTA:SA up */
    m_rwCam.frame.pos   = m_vecSource;

    rw::BuildCameraViewMatrix(m_rwCam);
}
