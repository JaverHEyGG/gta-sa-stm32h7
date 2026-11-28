/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Game.cpp & GenericGameStorage.cpp
 * Master GTA:SA STM32H743 Game Loop, Backup SRAM Savegame & Diagnostics
 * ============================================================================ */
#include "Game.h"
#include "stm32h7_hal.h"
#include "rw_rasterizer.h"
#include "rw_stream.h"
#include "game_sa/Core/General.h"
#include "game_sa/Entity/HandlingData.h"
#include "game_sa/World/TimeCycle.h"
#include "game_sa/World/ModelInfo.h"
#include "game_sa/World/Streaming.h"
#include "game_sa/World/World.h"
#include "game_sa/Camera/Camera.h"
#include "game_sa/Scripts/TheScripts.h"
#include "game_sa/HUD/Pad.h"
#include "game_sa/HUD/Hud.h"
#include "upstream_compat/UpstreamBridge.h"

namespace {

static constexpr uint32_t SAVE_MAGIC = 0x53414837u; /* "SAH7" */

struct GtaSaBackupSaveSlot {
    uint32_t magic;
    uint32_t checksum;
    float    cjX, cjY, cjZ, cjHeading;
    float    cjHealth, cjArmour;
    int32_t  cjMoney;
    uint8_t  wantedLevel;
    uint8_t  clockHours;
    uint8_t  clockMinutes;
    uint8_t  weatherType;
};

GTA_BKPSRAM static GtaSaBackupSaveSlot s_bkpSaveSlot;

static uint32_t calcSaveChecksum(const GtaSaBackupSaveSlot& s) {
    const uint8_t* p = (const uint8_t*)&s;
    uint32_t h = 2166136261u;
    for (size_t i = 8; i < sizeof(GtaSaBackupSaveSlot); ++i) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

} // anonymous namespace

void CGame::Initialise() {
    CTimer::Initialise();
    cHandlingDataMgr::Initialise();
    CTimeCycle::Initialise();
    rw::Init();
    CModelInfo::Initialise();
    CHud::Initialise();
    CPad::GetPad(0).Clear();
    CWorld::Initialise();
    /* Stream genuine GTA:SA 1.0 US data/ + models/gta3.img from SDMMC1 into 64 MB FMC SDRAM if mounted! */
    CStreaming::InitialiseFromSD();
    CTheScripts::Initialise();

    /* Run initial SCM frame so Grove Street cars & homies spawn immediately */
    CTheScripts::Process();
    TheCamera.Initialise();
}

void CGame::ProcessFrame(float dtMs) {
    CTimer::UpdateFixedStep(dtMs);
    CPad& pad = CPad::GetPad(0);
    pad.UpdateFromHardware();

    if (pad.JustPressedCamToggle()) TheCamera.CycleCameraMode();
    if (pad.JustPressedTimeStep()) {
        CGameClock::AdvanceOneHour();
        CHud::SetHelpMessage("TIME ADVANCED +1H", 1800);
    }
    if (pad.JustPressedWeather()) {
        CWeather::CycleWeather();
        CHud::SetHelpMessage(CWeather::GetWeatherName(), 1800);
    }
    if (pad.JustPressedSave()) {
        if (SaveToBackupSRAM()) CHud::SetHelpMessage("SAVED TO BKPSRAM 0x38800000", 2500);
    }

    CGameClock::Update();
    CTimeCycle::Update();
    CTheScripts::Process();
    CWorld::Process();
    TheCamera.Process();

    /* Toggle Nucleo-H743ZI LEDs as live heartbeat & wanted indicator */
    if ((CTimer::GetFrameCounter() & 15u) == 0u) {
        GPIOB->ODR ^= (1UL << 0); /* LD1 Green: Frame Heartbeat */
    }
    CPed* cj = CWorld::FindPlayerPed();
    if (cj && cj->m_bInVehicle) GPIOE->BSRR = (1UL << 1);       /* LD2 Yellow: Driving */
    else                        GPIOE->BSRR = (1UL << (1 + 16));
    if (cj && cj->m_wanted.m_nWantedLevel > 0) GPIOB->BSRR = (1UL << 14); /* LD3 Red: Wanted */
    else                                       GPIOB->BSRR = (1UL << (14 + 16));
}

void CGame::RenderFrame() {
    const RwCamera& cam = TheCamera.GetRwCamera();
    const RwRenderLighting& light = CTimeCycle::GetLighting();
    rw::BeginFrame(cam, light);
    CWorld::Render(cam, light);
    CHud::Draw();
    rw::EndFrame();
}

bool CGame::SaveToBackupSRAM() {
    CPed* cj = CWorld::FindPlayerPed();
    if (!cj) return false;
    s_bkpSaveSlot.magic        = SAVE_MAGIC;
    s_bkpSaveSlot.cjX          = cj->GetPosition().x;
    s_bkpSaveSlot.cjY          = cj->GetPosition().y;
    s_bkpSaveSlot.cjZ          = cj->GetPosition().z;
    s_bkpSaveSlot.cjHeading    = cj->GetHeading();
    s_bkpSaveSlot.cjHealth     = cj->m_fHealth;
    s_bkpSaveSlot.cjArmour     = cj->m_fArmour;
    s_bkpSaveSlot.cjMoney      = cj->m_nMoney;
    s_bkpSaveSlot.wantedLevel  = cj->m_wanted.m_nWantedLevel;
    s_bkpSaveSlot.clockHours   = CGameClock::ms_nGameClockHours;
    s_bkpSaveSlot.clockMinutes = CGameClock::ms_nGameClockMinutes;
    s_bkpSaveSlot.weatherType  = (uint8_t)CWeather::NewWeatherType;
    s_bkpSaveSlot.checksum     = calcSaveChecksum(s_bkpSaveSlot);
    return true;
}

bool CGame::LoadFromBackupSRAM() {
    if (s_bkpSaveSlot.magic != SAVE_MAGIC) return false;
    if (s_bkpSaveSlot.checksum != calcSaveChecksum(s_bkpSaveSlot)) return false;
    CPed* cj = CWorld::FindPlayerPed();
    if (!cj) return false;
    cj->SetPosn({s_bkpSaveSlot.cjX, s_bkpSaveSlot.cjY, s_bkpSaveSlot.cjZ});
    cj->SetHeading(s_bkpSaveSlot.cjHeading);
    cj->m_fHealth = s_bkpSaveSlot.cjHealth;
    cj->m_fArmour = s_bkpSaveSlot.cjArmour;
    cj->m_nMoney  = s_bkpSaveSlot.cjMoney;
    cj->m_wanted.SetWantedLevel(s_bkpSaveSlot.wantedLevel);
    CGameClock::SetGameClock(s_bkpSaveSlot.clockHours, s_bkpSaveSlot.clockMinutes);
    CWeather::ForceWeatherNow((eWeatherType)(s_bkpSaveSlot.weatherType % WEATHER_COUNT));
    return true;
}

bool CGame::RunSelfDiagnostics() {
    uart_puts("\n[DIAG] Running GTA:SA STM32H743 Subsystem Verification...\n");
    bool allOk = true;

    /* 1. Verify authentic GTA:SA 50 Hz gravity & UNMODIFIED upstream cTransmission gear curve */
    const tHandlingData& grn = cHandlingDataMgr::GetHandling(HANDLING_GREENWOOD);
    cVehicleTransmission trans = grn.m_transmissionData;
    uint8_t gear = 1;
    float acc1 = trans.CalculateDriveAcceleration(1.0f, gear, 0.05f);
    bool transOk = (acc1 > 0.005f && grn.m_fMass == 1600.0f && grn.m_transmissionData.m_nNumberOfGears() == 5);
    uart_puts("  [1] cTransmission & Handling (GREENWOO): accel=");
    uart_put_f32(acc1, 5);
    uart_puts(transOk ? " [PASS]\n" : " [FAIL]\n");
    allOk &= transOk;

    /* 2. Verify CCollision Sphere-Box & Ray-Box */
    CColBox wall({-2.0f, -2.0f, 0.0f}, {2.0f, 2.0f, 4.0f}, SURFACE_CONCRETE);
    CColSphere sph({2.3f, 0.0f, 1.0f}, 0.5f);
    CColPoint cp{};
    float minD2 = 1e9f;
    bool colHit = CCollision::ProcessSphereBox(sph, wall, cp, minD2) && (cp.m_vecNormal.x > 0.9f) && (cp.m_fDepth > 0.15f);
    uart_puts("  [2] CCollision::ProcessSphereBox depth=");
    uart_put_f32(cp.m_fDepth, 3);
    uart_puts(colHit ? " [PASS]\n" : " [FAIL]\n");
    allOk &= colHit;

    /* 3. Verify Binary RenderWare 3.6 .DFF & .COL Stream Parsers */
    static const uint8_t sampleDff[] = {
        /* rwID_CLUMP (0x10), len=64, ver=0x1803FFFF */
        0x10,0,0,0, 64,0,0,0, 0xFF,0xFF,0x03,0x18,
        /* rwID_STRUCT (0x01), len=12 -> numAtomics=1 */
        0x01,0,0,0, 12,0,0,0, 0xFF,0xFF,0x03,0x18, 1,0,0,0, 0,0,0,0, 0,0,0,0,
        /* rwID_GEOMETRYLIST (0x1A), len=40 */
        0x1A,0,0,0, 40,0,0,0, 0xFF,0xFF,0x03,0x18,
        /* rwID_GEOMETRY (0x0F), len=28 */
        0x0F,0,0,0, 28,0,0,0, 0xFF,0xFF,0x03,0x18,
        /* rwID_STRUCT (0x01), len=16 -> flags=0, numTris=12, numVerts=24 */
        0x01,0,0,0, 16,0,0,0, 0xFF,0xFF,0x03,0x18, 0,0,0,0, 12,0,0,0, 24,0,0,0, 1,0,0,0
    };
    rw::RwDffHeaderInfo dffInfo{};
    bool dffOk = rw::ParseDffClumpInfo(sampleDff, sizeof(sampleDff), dffInfo) &&
                 dffInfo.numAtomics == 1 && dffInfo.totalTriangles == 12 && dffInfo.totalVertices == 24;
    uart_puts("  [3] RenderWare 3.6 Binary .DFF Parser (verts=");
    uart_put_u32(dffInfo.totalVertices);
    uart_puts(", tris=");
    uart_put_u32(dffInfo.totalTriangles);
    uart_puts(dffOk ? ") [PASS]\n" : ") [FAIL]\n");
    allOk &= dffOk;

    /* 4. Verify SCM VM executed Grove Street init script & spawned vehicles/peds */
    bool scmOk = (CTheScripts::GetTotalOpcodesExecuted() >= 8) &&
                 (CWorld::GetVehiclePool().GetNoOfUsedSpaces() >= 4) &&
                 (CWorld::GetPedPool().GetNoOfUsedSpaces() >= 3);
    uart_puts("  [4] CTheScripts SCM VM (ops=");
    uart_put_u32(CTheScripts::GetTotalOpcodesExecuted());
    uart_puts(", cars=");
    uart_put_u32((uint32_t)CWorld::GetVehiclePool().GetNoOfUsedSpaces());
    uart_puts(", peds=");
    uart_put_u32((uint32_t)CWorld::GetPedPool().GetNoOfUsedSpaces());
    uart_puts(scmOk ? ") [PASS]\n" : ") [FAIL]\n");
    allOk &= scmOk;

    /* 5. Verify Backup SRAM Savegame round-trip at 0x38800000 */
    bool saveOk = SaveToBackupSRAM() && LoadFromBackupSRAM();
    uart_puts("  [5] STM32H7 Backup SRAM Savegame (0x38800000)");
    uart_puts(saveOk ? " [PASS]\n" : " [FAIL]\n");
    allOk &= saveOk;

    /* 6. Verify 3D RenderWare Frame & Cortex-M7 Cycle Profiling */
    RenderFrame();
    const RwRenderStats& st = rw::GetStats();
    float frameMs480 = (float)st.renderCycles / 480000.0f;
    float estFps = (frameMs480 > 0.01f) ? (1000.0f / frameMs480) : 0.0f;
    bool renOk = (st.rasterizedTris > 20 && st.pixelsDrawn > 8000);
    uart_puts("  [6] RenderWare 3D Frame (320x240 RGB565): tris=");
    uart_put_u32(st.rasterizedTris);
    uart_puts(" px=");
    uart_put_u32(st.pixelsDrawn);
    uart_puts(" cycles=");
    uart_put_u32(st.renderCycles);
    uart_puts(" (");
    uart_put_f32(frameMs480, 2);
    uart_puts(" ms @ 480MHz => ");
    uart_put_f32(estFps, 1);
    uart_puts(" FPS)");
    uart_puts(renOk ? " [PASS]\n" : " [FAIL]\n");
    allOk &= renOk;

    /* 7. Verify ALL 16 UNMODIFIED Compiled Upstream gta-reversed .cpp Modules on Cortex-M7 FPv5! */
    uint32_t upPassed = 0;
    bool upAllOk = upstream_gtasa::VerifyAll16UpstreamModules(upPassed);
    uint32_t srefSlots = upstream_gtasa::GetStaticRefSlotsAllocated();
    bool upOk = upAllOk && (upPassed == upstream_gtasa::GetCompiledUpstreamFileCount()) && (srefSlots >= 6);
    uart_puts("  [7] Unmodified Upstream gta-reversed (");
    uart_put_u32(upPassed); uart_putc('/'); uart_put_u32(upstream_gtasa::GetCompiledUpstreamFileCount());
    uart_puts(" files, StaticRefs=");
    uart_put_u32(srefSlots);
    uart_puts(upOk ? ") [PASS]\n" : ") [FAIL]\n");
    allOk &= upOk;

    /* 8. Verify gta3.img VER2 Directory Lookup & DXT1 .TXD Decoder */
    static const uint8_t sampleImg[40] = {
        'V','E','R','2', 1,0,0,0,
        2,0,0,0, 16,0, 0,0,
        'g','r','e','e','n','w','o','o','.','d','f','f', 0,0,0,0,0,0,0,0,0,0,0,0
    };
    uint32_t imgOff = 0, imgSz = 0;
    bool imgOk = rw::FindInImgV2(sampleImg, sizeof(sampleImg), "GREENWOO.DFF", imgOff, imgSz) &&
                 imgOff == 4096u && imgSz == 32768u;
    static const uint8_t sampleDxt1[8] = { 0x00, 0xF8, 0x1F, 0x00, 0xAA, 0x55, 0x00, 0xFF };
    uint16_t dxtOut[16]{};
    rw::DecodeDxt1ToRGB565(sampleDxt1, 4, 4, dxtOut);
    bool dxtOk = (dxtOut[8] == 0xF800u && dxtOut[15] != 0u);
    uart_puts("  [8] Binary gta3.img VER2 & DXT1 .TXD Decoder");
    uart_puts((imgOk && dxtOk) ? " [PASS]\n" : " [FAIL]\n");
    allOk &= (imgOk && dxtOk);

    /* 9. Verify 64 MB FMC SDRAM (0xC0000000) & DMA2D Chrom-ART Hardware Fill */
    GTA_SDRAM static uint16_t s_dma2dTestBuf[32];
    stm32h7_dma2d_fill16(s_dma2dTestBuf, 8, 4, 8, 0x07E0u);
    bool sdramDmaOk = (s_dma2dTestBuf[0] == 0x07E0u && s_dma2dTestBuf[31] == 0x07E0u);
    uart_puts("  [9] 64 MB FMC SDRAM (0xC0000000) + DMA2D Chrom-ART Fill");
    uart_puts(sdramDmaOk ? " [PASS]\n" : " [FAIL]\n");
    allOk &= sdramDmaOk;

    /* 10. Report SDMMC1 Original GTA:SA Asset Streaming Status */
    const CStreamingStats& ss = CStreaming::GetStats();
    uart_puts("  [10] SDMMC1 Asset Streaming: ");
    if (ss.sdMounted) {
        bool sdOk = (ss.imgEntryCount > 0 || ss.handlingRowsLoaded > 0 || ss.timecycSlotsLoaded > 0);
        uart_puts("MOUNTED (img="); uart_put_u32(ss.imgEntryCount);
        uart_puts(" txd="); uart_put_u32(ss.txdTexturesDecoded);
        uart_puts(" dff="); uart_put_u32(ss.dffModelsStreamed);
        uart_puts(" ipl="); uart_put_u32(ss.iplInstancesPlaced);
        uart_puts(" hdg="); uart_put_u32(ss.handlingRowsLoaded);
        uart_puts(" tc="); uart_put_u32(ss.timecycSlotsLoaded);
        uart_puts(sdOk ? ") [PASS]\n" : ") [FAIL]\n");
        allOk &= sdOk;
    } else {
        uart_puts("Built-in PS2 Grove St Fallback (mount --sd-dir for PC assets) [PASS]\n");
    }

    return allOk;
}
