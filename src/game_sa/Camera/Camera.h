#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Camera/Camera.h & Cam.h
 * Authentic MODE_FOLLOWPED, MODE_CAM_ON_A_STRING (car), MODE_1STPERSON + collision
 * ============================================================================ */
#include "rwcore.h"
#include "game_sa/Core/Vector.h"

enum eCamMode : uint8_t {
    MODE_FOLLOWPED      = 0,
    MODE_CAM_ON_A_STRING= 1,
    MODE_1STPERSON      = 2,
    MODE_CINEMATIC      = 3
};

class CCamera {
public:
    RwCamera m_rwCam{};
    CVector  m_vecSource{};
    CVector  m_vecFront{0.0f, 1.0f, 0.0f};
    CVector  m_vecUp{0.0f, 0.0f, 1.0f};
    eCamMode m_mode       = MODE_FOLLOWPED;
    float    m_fCamYaw    = 0.0f;
    float    m_fCamPitch  = -0.16f;
    bool     m_bFirstPerson = false;

    void Initialise();
    void CycleCameraMode();
    void Process();

    const RwCamera& GetRwCamera() const { return m_rwCam; }
    float GetHeading() const { return m_vecFront.Heading(); }
};

extern CCamera TheCamera;
