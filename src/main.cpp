/* ============================================================================
 * Grand Theft Auto: San Andreas — STM32H743 Bare-Metal ARM Cortex-M7 Entry
 * Ported from gta-reversed (GTA:SA 1.0 US) for STM32H743 @ 480 MHz
 * Emulator: https://github.com/JaverHEyGG/stm32h7-emulator
 * ============================================================================ */
#include "stm32h7_hal.h"
#include "rw_rasterizer.h"
#include "game_sa/Game.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"
#include "game_sa/World/ModelInfo.h"
#include "game_sa/World/TimeCycle.h"
#include "game_sa/HUD/Pad.h"
#include "game_sa/HUD/Hud.h"

int main(void) {
    /* 1. Bring STM32H743 silicon up to 480 MHz PLL1 + FPv5-D16 + USART3 + LTDC */
    stm32h7_init_system_480mhz();

    uart_puts("\n====================================================================\n");
    uart_puts("  GRAND THEFT AUTO: SAN ANDREAS — STM32H743 ARM Cortex-M7 Port\n");
    uart_puts("  Based on gta-reversed (1.0 US) | 480 MHz PLL1 + FPv5-D16 Hard-FPU\n");
    uart_puts("  Target: STM32H743 / https://github.com/JaverHEyGG/stm32h7-emulator\n");
    uart_puts("====================================================================\n");

    uint32_t uid0 = *(volatile uint32_t*)(UID_BASE + 0);
    uint16_t flashKb = *(volatile uint16_t*)(FLASHSIZE_BASE);
    uart_puts("[HW] CPUID="); uart_put_hex(SCB->CPUID);
    uart_puts(" UID0="); uart_put_hex(uid0);
    uart_puts(" Flash="); uart_put_u32(flashKb); uart_puts(" KB\n");

    /* 2. Boot GTA:SA Engine (Handling, TimeCycle, RenderWare, Grove St, SCM) */
    CGame::Initialise();

    uart_puts("[MEM] Streaming Pool Used: ");
    uart_put_u32(CModelInfo::GetStreamingMemoryUsedBytes());
    uart_puts(" B (Models="); uart_put_u32(CModelInfo::GetLoadedModelCount());
    uart_puts(", FB=2x150KB AXI SRAM, ZBuf=150KB D2 SRAM, 320x240 RGB565)\n");

    /* 3. Run built-in hardware-executed self-diagnostics */
    bool diagOk = CGame::RunSelfDiagnostics();
    uart_puts(diagOk ? "[DIAG] ALL SUBSYSTEMS VERIFIED ON CORTEX-M7!\n" : "[DIAG] WARNING: CHECK FAILURES!\n");

    uart_puts("\n[CONTROLS] W/A/S/D:Move/Drive | F:Enter/Exit Car | SPACE:Jump/Drift\n");
    uart_puts("           C:Camera | T:+1 Hour | V:Weather | J:Shoot | P:Save | G:ANSI 3D | M:Dump RGB565\n");

    /* 4. Main GTA:SA Game Loop (20 ms fixed 50 Hz physics ticks) */
    bool ansiDisplayMode = false;
    uint32_t lastTelemetryFrame = 0;

    while (true) {
        CGame::ProcessFrame(20.0f);
        CGame::RenderFrame();

        CPad& pad = CPad::GetPad(0);
        if (pad.JustPressedToggleAnsi()) {
            ansiDisplayMode = !ansiDisplayMode;
            if (ansiDisplayMode) uart_puts("\x1b[2J");
        }

        if (pad.JustPressedDumpFrame()) {
            rw::DumpFrameHexUART("GROVE_ST");
        }

        if (pad.JustPressedQuit()) {
            uart_puts("\n[GTA-SA] Clean shutdown requested.\n");
            break;
        }

        if (ansiDisplayMode) {
            rw::PresentANSI(3, 4);
        } else if (CTimer::GetFrameCounter() - lastTelemetryFrame >= 25u) {
            lastTelemetryFrame = CTimer::GetFrameCounter();
            CPed* cj = CWorld::FindPlayerPed();
            const RwRenderStats& st = rw::GetStats();
            uart_puts("[F="); uart_put_u32(CTimer::GetFrameCounter());
            uart_puts("] ");
            if (cj) {
                uart_puts(cj->m_bInVehicle ? "CAR(" : "CJ(");
                uart_put_f32(cj->GetPosition().x, 1); uart_putc(',');
                uart_put_f32(cj->GetPosition().y, 1); uart_putc(',');
                uart_put_f32(cj->GetPosition().z, 1); uart_puts(") ");
                if (cj->m_bInVehicle && cj->m_pVehicle) {
                    uart_put_f32(cj->m_pVehicle->GetSpeedKmh(), 1);
                    uart_puts("kmh G");
                    uart_put_u32(cj->m_pVehicle->m_nCurrentGear);
                    uart_putc(' ');
                }
                uart_puts("$"); uart_put_i32(cj->m_nMoney);
            }
            uart_puts(" | "); uart_put_u32(CGameClock::ms_nGameClockHours);
            uart_putc(':'); if (CGameClock::ms_nGameClockMinutes < 10) uart_putc('0');
            uart_put_u32(CGameClock::ms_nGameClockMinutes);
            uart_puts(" | Tris="); uart_put_u32(st.rasterizedTris);
            uart_puts(" Frame="); uart_put_f32((float)st.renderCycles / 480000.0f, 2);
            uart_puts("ms\n");
        }
    }

    return 0;
}
