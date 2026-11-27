#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Hud.h & Radar.h
 * Authentic GTA:SA HUD (Clock, Cash, Health, Armor, Wanted Stars, Radar, Zone)
 * ============================================================================ */
#include <stdint.h>

class CHud {
public:
    static void Initialise();
    static void SetBigMessage(const char* text, uint32_t durationMs);
    static void SetHelpMessage(const char* text, uint32_t durationMs);
    static void SetVehicleName(const char* name, uint32_t durationMs);
    static void Draw();
};
