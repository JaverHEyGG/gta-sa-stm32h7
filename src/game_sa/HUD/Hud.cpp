/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Hud.cpp & Radar.cpp
 * Authentic GTA:SA PS2/PC RGB565 HUD (320x240):
 *  - Weapon Icon Box (9mm Pistol + Ammo), Clock, Health, Armor, Cash, 5-Point Stars
 *  - Rotating Circular Radar Minimap with North Badge & Grove St Cul-de-Sac
 *  - Stylized Outlined Zone Name, Speedometer/Gear & Mission Banner
 * ============================================================================ */
#include "Hud.h"
#include "rw_rasterizer.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"
#include "game_sa/World/TimeCycle.h"
#include "game_sa/Camera/Camera.h"
#include <string.h>

namespace {

char     s_bigMsg[48]{};
uint32_t s_bigMsgEndMs = 0;

char     s_helpMsg[64]{};
uint32_t s_helpMsgEndMs = 0;

char     s_vehMsg[24]{};
uint32_t s_vehMsgEndMs = 0;

void fmt_u32_padded(char* out, uint32_t val, int digits) {
    for (int i = digits - 1; i >= 0; --i) {
        out[i] = (char)('0' + (val % 10u));
        val /= 10u;
    }
    out[digits] = '\0';
}

/* Authentic GTA:SA Top-Right 9mm Pistol Weapon Icon */
void drawWeaponBox(int32_t x, int32_t y, uint16_t ammo) {
    rw::FillRectAlpha(x, y, 28, 28, 0x0000, 140);
    rw::DrawRectOutline(x, y, 28, 28, rwRGB565(180, 182, 188));
    /* Crisp pixel-art 9mm pistol silhouette */
    uint16_t gunLight = rwRGB565(212, 218, 224);
    uint16_t gunDark  = rwRGB565(92,  98,  106);
    uint16_t gripCol  = rwRGB565(64,  52,  44);
    rw::FillRect(x + 5,  y + 6,  18, 4, gunLight); /* slide */
    rw::FillRect(x + 5,  y + 10, 17, 2, gunDark);  /* frame */
    rw::FillRect(x + 15, y + 12,  5, 9, gripCol);  /* grip */
    rw::FillRect(x + 12, y + 12,  3, 3, gunDark);  /* trigger guard */
    char ammoStr[8];
    fmt_u32_padded(ammoStr, ammo, 2);
    rw::DrawStringOutlined(x + 14, y + 20, ammoStr, rwRGB565(235, 235, 235), 1);
}

void drawRadarMinimap(const CPed* cj) {
    const int32_t cx = 38;
    const int32_t cy = rw::FB_HEIGHT - 38;
    const int32_t rad = 28;

    rw::FillCircleAlpha(cx, cy, rad, rwRGB565(30, 58, 34), 200);

    const float camHdg = TheCamera.GetHeading();
    const float cosH = cosf(-camHdg);
    const float sinH = sinf(-camHdg);
    const float scale = 0.56f;

    auto worldToRadar = [&](float wx, float wy, int32_t& rx, int32_t& ry) -> bool {
        float dx = wx - cj->GetPosition().x;
        float dy = wy - cj->GetPosition().y;
        float lx =  dx * cosH - dy * sinH;
        float ly =  dx * sinH + dy * cosH;
        rx = cx + (int32_t)(lx * scale);
        ry = cy - (int32_t)(ly * scale);
        int32_t ox = rx - cx, oy = ry - cy;
        return (ox * ox + oy * oy) <= ((rad - 3) * (rad - 3));
    };

    /* Grove Street Cul-de-Sac Ring + West Avenue + Cross Ave */
    int32_t ringX, ringY;
    if (worldToRadar(0.0f, 0.0f, ringX, ringY)) {
        rw::DrawCircleOutline(ringX, ringY, 7, rwRGB565(134, 138, 146));
        rw::DrawCircleOutline(ringX, ringY, 8, rwRGB565(134, 138, 146));
        rw::DrawCircleOutline(ringX, ringY, 9, rwRGB565(134, 138, 146));
    }
    int32_t r0x, r0y, r1x, r1y;
    if (worldToRadar(-14.0f, 0.0f, r0x, r0y) && worldToRadar(-56.0f, 0.0f, r1x, r1y)) {
        rw::DrawLine(r0x, r0y, r1x, r1y, rwRGB565(134, 138, 146));
        rw::DrawLine(r0x, r0y + 1, r1x, r1y + 1, rwRGB565(134, 138, 146));
    }

    /* CJ's Johnson House Save Icon ('CJ' green square blip!) */
    int32_t hx, hy;
    if (worldToRadar(0.0f, 25.5f, hx, hy)) {
        rw::FillRect(hx - 2, hy - 2, 5, 5, 0x0000);
        rw::FillRect(hx - 1, hy - 1, 3, 3, rwRGB565(56, 224, 72));
    }

    /* Vehicle blips */
    const auto& vehs = CWorld::GetVehiclePool();
    for (size_t i = 0; i < vehs.GetSize(); ++i) {
        const CVehicle* v = vehs.GetAt(i);
        if (!v) continue;
        int32_t bx, by;
        if (worldToRadar(v->GetPosition().x, v->GetPosition().y, bx, by)) {
            uint16_t col = (v->m_handlingId == HANDLING_COPCARLA) ? rwRGB565(64, 136, 255) : rwRGB565(255, 214, 52);
            rw::FillRect(bx - 2, by - 2, 4, 4, 0x0000);
            rw::FillRect(bx - 1, by - 1, 2, 2, col);
        }
    }

    /* Grove Street Families homie blips */
    const auto& peds = CWorld::GetPedPool();
    for (size_t i = 0; i < peds.GetSize(); ++i) {
        const CPed* p = peds.GetAt(i);
        if (!p || p->m_bIsPlayer) continue;
        int32_t bx, by;
        if (worldToRadar(p->GetPosition().x, p->GetPosition().y, bx, by)) {
            rw::FillRect(bx - 1, by - 1, 3, 3, rwRGB565(42, 215, 76));
        }
    }

    /* Thick double black GTA:SA radar bezel */
    rw::DrawCircleOutline(cx, cy, rad - 1, rwRGB565(88, 92, 98));
    rw::DrawCircleOutline(cx, cy, rad,     0x0000);
    rw::DrawCircleOutline(cx, cy, rad + 1, 0x0000);
    rw::DrawCircleOutline(cx, cy, rad + 2, 0x0000);

    /* Rotating North ('N') badge on rim */
    int32_t nx = cx + (int32_t)(-sinH * (float)(rad + 1));
    int32_t ny = cy - (int32_t)( cosH * (float)(rad + 1));
    rw::FillCircle(nx, ny, 5, 0x0000);
    rw::DrawChar5x7(nx - 2, ny - 3, 'N', 0xFFFF, 1);

    /* Player center directional triangle */
    rw::FillRect(cx - 2, cy - 1, 5, 3, 0x0000);
    rw::FillRect(cx - 1, cy - 2, 3, 4, 0xFFFF);
    rw::PutPixel(cx, cy - 3, rwRGB565(255, 224, 52));
}

} // anonymous namespace

void CHud::Initialise() {
    s_bigMsg[0] = s_helpMsg[0] = s_vehMsg[0] = '\0';
    s_bigMsgEndMs = s_helpMsgEndMs = s_vehMsgEndMs = 0;
}

void CHud::SetBigMessage(const char* text, uint32_t durationMs) {
    strncpy(s_bigMsg, text, sizeof(s_bigMsg) - 1);
    s_bigMsg[sizeof(s_bigMsg) - 1] = '\0';
    s_bigMsgEndMs = CTimer::GetTimeInMS() + durationMs;
}

void CHud::SetHelpMessage(const char* text, uint32_t durationMs) {
    strncpy(s_helpMsg, text, sizeof(s_helpMsg) - 1);
    s_helpMsg[sizeof(s_helpMsg) - 1] = '\0';
    s_helpMsgEndMs = CTimer::GetTimeInMS() + durationMs;
}

void CHud::SetVehicleName(const char* name, uint32_t durationMs) {
    strncpy(s_vehMsg, name, sizeof(s_vehMsg) - 1);
    s_vehMsg[sizeof(s_vehMsg) - 1] = '\0';
    s_vehMsgEndMs = CTimer::GetTimeInMS() + durationMs;
}

void CHud::Draw() {
    const CPed* cj = CWorld::FindPlayerPed();
    if (!cj) return;
    const uint32_t now = CTimer::GetTimeInMS();

    /* 1. Top-Right Classic GTA:SA HUD Cluster (Weapon Icon + Clock + Health + Armor + Cash + Stars) */
    drawWeaponBox(rw::FB_WIDTH - 36, 8, cj->m_nAmmo);

    char clockStr[8];
    fmt_u32_padded(clockStr, CGameClock::ms_nGameClockHours, 2);
    clockStr[2] = ':';
    fmt_u32_padded(clockStr + 3, CGameClock::ms_nGameClockMinutes, 2);
    rw::DrawStringOutlined(rw::FB_WIDTH - 98, 9, clockStr, rwRGB565(235, 232, 224), 2);

    /* Health Bar (iconic GTA:SA crimson red bar with thick 2px black border) */
    const int32_t barX = rw::FB_WIDTH - 102;
    const int32_t barW = 60;
    rw::FillRect(barX - 2, 26, barW + 4, 9, 0x0000);
    rw::FillRect(barX,     28, barW,     5, rwRGB565(78, 18, 18));
    int32_t hpFill = (int32_t)((cj->m_fHealth / cj->m_fMaxHealth) * (float)barW);
    if (hpFill > 0) rw::FillRect(barX, 28, hpFill, 5, rwRGB565(208, 32, 32));

    /* Armor Bar (white/silver) */
    if (cj->m_fArmour > 0.0f) {
        rw::FillRect(barX - 2, 37, barW + 4, 8, 0x0000);
        rw::FillRect(barX,     39, barW,     4, rwRGB565(64, 68, 72));
        int32_t armFill = (int32_t)((cj->m_fArmour / 100.0f) * (float)barW);
        if (armFill > 0) rw::FillRect(barX, 39, armFill, 4, rwRGB565(232, 236, 242));
    }

    /* Cash Counter (authentic GTA:SA dark green '$00000350' with crisp black outline) */
    char cashStr[12];
    cashStr[0] = '$';
    fmt_u32_padded(cashStr + 1, (uint32_t)(cj->m_nMoney >= 0 ? cj->m_nMoney : 0), 8);
    rw::DrawStringOutlined(rw::FB_WIDTH - 102, 48, cashStr, rwRGB565(56, 178, 72), 1);

    /* 6 Crisp 5-Pointed Wanted Stars */
    for (int s = 0; s < 6; ++s) {
        uint16_t scol = (s < cj->m_wanted.m_nWantedLevel) ? rwRGB565(248, 206, 52) : rwRGB565(72, 74, 80);
        rw::DrawStar5(rw::FB_WIDTH - 96 + s * 13, 64, 4, scol, 0x0000);
    }

    /* 2. Top-Left Help Box or STM32H743 Live Telemetry */
    if (s_helpMsg[0] && now < s_helpMsgEndMs) {
        int32_t hw = (int32_t)strlen(s_helpMsg) * 6 + 10;
        if (hw > 196) hw = 196;
        rw::FillRectAlpha(8, 8, hw, 15, 0x0000, 170);
        rw::DrawString(13, 12, s_helpMsg, rwRGB565(240, 240, 240), 1, false);
    } else {
        rw::FillRectAlpha(8, 8, 124, 14, 0x0000, 150);
        rw::DrawString(12, 11, "STM32H743 480MHZ", rwRGB565(120, 232, 172), 1, false);
    }

    /* 3. Bottom-Left Rotating Circular GTA:SA Radar Minimap */
    drawRadarMinimap(cj);

    /* 4. Bottom-Right Stylized Zone Name & Vehicle Speedometer/Gear */
    const char* zone = CWorld::GetCurrentZoneName(cj->GetPosition());
    int32_t zoneW = (int32_t)strlen(zone) * 6;
    rw::DrawStringOutlined(rw::FB_WIDTH - zoneW - 10, rw::FB_HEIGHT - 16, zone, rwRGB565(235, 232, 214), 1);

    if (cj->m_bInVehicle && cj->m_pVehicle) {
        const CVehicle* v = cj->m_pVehicle;
        char spdStr[24];
        uint32_t kmh = (uint32_t)v->GetSpeedKmh();
        fmt_u32_padded(spdStr, kmh, 3);
        spdStr[3] = ' '; spdStr[4] = 'K'; spdStr[5] = 'M'; spdStr[6] = 'H';
        spdStr[7] = ' '; spdStr[8] = 'G';
        spdStr[9] = (v->m_nCurrentGear == 0) ? 'R' : (char)('0' + v->m_nCurrentGear);
        spdStr[10] = '\0';
        rw::DrawStringOutlined(rw::FB_WIDTH - 76, rw::FB_HEIGHT - 29, spdStr, rwRGB565(250, 202, 58), 1);
    } else if (s_vehMsg[0] && now < s_vehMsgEndMs) {
        int32_t vw = (int32_t)strlen(s_vehMsg) * 6;
        rw::DrawStringOutlined(rw::FB_WIDTH - vw - 10, rw::FB_HEIGHT - 29, s_vehMsg, rwRGB565(96, 204, 108), 1);
    }

    /* 5. Upper-Center GTA:SA Mission Banner (cleanly framed, zero HUD overlap!) */
    if (s_bigMsg[0] && now < s_bigMsgEndMs) {
        int32_t mw = (int32_t)strlen(s_bigMsg) * 6;
        int32_t mx = (rw::FB_WIDTH - 108 - mw) / 2;
        if (mx < 10) mx = 10;
        rw::FillRectAlpha(mx - 6, 30, mw + 12, 15, 0x0000, 165);
        rw::DrawStringOutlined(mx, 34, s_bigMsg, rwRGB565(248, 198, 62), 1);
    }
}
