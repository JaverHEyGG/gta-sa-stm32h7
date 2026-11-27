#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Game.h & GenericGameStorage.h
 * ============================================================================ */
#include <stdint.h>

class CGame {
public:
    static void Initialise();
    static void ProcessFrame(float dtMs);
    static void RenderFrame();

    /* Persistent GTA:SA Savegame in STM32H743 Backup SRAM (0x38800000) */
    static bool SaveToBackupSRAM();
    static bool LoadFromBackupSRAM();

    /* Run comprehensive automated physics, SCM, RenderWare & memory diagnostics */
    static bool RunSelfDiagnostics();
};
