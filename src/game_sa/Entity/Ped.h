#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Ped/Ped.h & PlayerPed.h
 * Authentic GTA:SA CJ player controller, wanted level, weapons, enter/exit car
 * ============================================================================ */
#include "Physical.h"
#include "Vehicle.h"

enum eWeaponType : uint8_t {
    WEAPON_UNARMED = 0,
    WEAPON_PISTOL  = 22, /* 9mm Colt .45 */
    WEAPON_MICRO_UZI = 28
};

struct CWanted {
    uint32_t m_nChaosLevel   = 0;
    uint8_t  m_nWantedLevel  = 0; /* 0..6 stars */
    uint32_t m_nLastTimeWantedDecreased = 0;

    void SetWantedLevel(uint8_t stars) {
        m_nWantedLevel = (stars > 6) ? 6 : stars;
        m_nChaosLevel = (uint32_t)m_nWantedLevel * 200u;
    }
    void Update();
};

class CPed : public CPhysical {
public:
    bool        m_bIsPlayer      = false;
    bool        m_bInVehicle     = false;
    bool        m_bIsStanding    = true;
    CVehicle*   m_pVehicle       = nullptr;
    float       m_fCurrentRotation = 0.0f;
    float       m_fAimingRotation  = 0.0f;
    float       m_fHealth        = 100.0f;
    float       m_fMaxHealth     = 100.0f;
    float       m_fArmour        = 50.0f;
    float       m_fWalkAnimPhase = 0.0f;
    eWeaponType m_activeWeapon   = WEAPON_PISTOL;
    uint16_t    m_nAmmo          = 51;
    uint32_t    m_nLastShotTimeMs = 0;
    uint32_t    m_nMuzzleFlashTimer = 0;

    /* NPC roaming target */
    CVector     m_vecWanderOrigin{};
    float       m_fWanderAngle = 0.0f;

    /* Player-specific stats (CPlayerInfo in GTA:SA) */
    int32_t     m_nMoney         = 350;
    CWanted     m_wanted{};

    void Init(bool isPlayer, uint16_t modelIndex, const CVector& pos, float headingRad, RwRGBA shirtColor);
    void ProcessPlayerControl();
    void ProcessNpcAI();
    void ProcessPhysics();

    bool TryEnterOrExitVehicle();
    void FireWeapon();
};
