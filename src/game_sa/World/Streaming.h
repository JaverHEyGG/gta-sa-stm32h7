#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Streaming.h & FileLoader.h
 * 64 MB FMC SDRAM (0xC0000000) Original GTA:SA 1.0 US Asset Streaming Engine!
 *
 * When a GTA:SA folder is mounted via SDMMC1 (--sd-dir <dir>):
 *  - Loads data/handling.cfg -> cHandlingDataMgr
 *  - Loads data/timecyc.dat  -> CTimeCycle
 *  - Indexes models/gta3.img (VER2) up to 16,384 assets in FMC SDRAM
 *  - Parses data/maps/LA/LAe2.ide, data/vehicles.ide & data/maps/LA/LAe2.ipl
 *  - Streams genuine RenderWare 3.6 .TXD (DXT1/DXT3/PAL8/BGRA32) & .DFF meshes
 *  - Probes data/script/main.scm
 * ============================================================================ */
#include "ModelInfo.h"
#include "game_sa/Core/Matrix.h"
#include <stdint.h>

struct CStreamingStats {
    bool     sdMounted;
    uint32_t handlingRowsLoaded;
    uint32_t timecycSlotsLoaded;
    uint32_t imgEntryCount;
    uint32_t ideDefsLoaded;
    uint32_t txdTexturesDecoded;
    uint32_t dffModelsStreamed;
    uint32_t iplInstancesPlaced;
    uint32_t mainScmBytes;
    uint32_t sdramBytesUsed;
};

class CStreaming {
public:
    static void InitialiseFromSD();
    static const CBaseModelInfo* GetStreamedModelInfo(uint16_t modelId);
    static RwTexture* FindStreamedTexture(const char* name);
    static const CStreamingStats& GetStats();
};
