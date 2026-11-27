#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Models/ModelInfo.h & Streaming.h
 * STM32H743 Multi-Domain Asset Cache (64x64 TXDs in AXI SRAM, PS2 DFFs in D2)
 * ============================================================================ */
#include "rwcore.h"
#include "game_sa/Collision/Collision.h"

enum eModelIndex : uint16_t {
    MODEL_INVALID         = 0,
    MODEL_GROUND_ROAD     = 1,
    MODEL_GROUND_GRASS    = 2,
    MODEL_GROUND_SIDEWALK = 3,
    MODEL_JOHNSON_HOUSE   = 4,
    MODEL_GROVE_HOUSE     = 5,
    MODEL_BRIDGE_OVERPASS = 6,
    MODEL_GARDEN_WALL     = 7,
    MODEL_PALM_TREE       = 8,
    MODEL_STREET_LAMP     = 9,
    MODEL_DRIVEWAY        = 10,
    MODEL_CAR_SEDAN       = 492, /* Authentic GTA:SA Greenwood ID */
    MODEL_CAR_SPORTS      = 475, /* Authentic GTA:SA Sabre ID */
    MODEL_CAR_INFERNUS    = 411, /* Authentic GTA:SA Infernus ID */
    MODEL_CAR_COPCARLA    = 596, /* Authentic GTA:SA Police LS ID */
    MODEL_PED_CJ          = 100, /* CJ */
    MODEL_PED_FAM1        = 105, /* Authentic GTA:SA Grove Street Homie FAM1 ID */
};

enum eTexId : uint8_t {
    TEX_ASPHALT = 0,
    TEX_SIDEWALK,
    TEX_GRASS,
    TEX_HOUSE_WALL,
    TEX_GARAGE_DOOR,
    TEX_ROOF_TILE,
    TEX_BRICK_WALL,
    TEX_PALM_BARK,
    TEX_PALM_FROND,
    TEX_CONCRETE,
    TEX_CAR_BODY,
    TEX_CAR_GLASS,
    TEX_COUNT
};

struct CBaseModelInfo {
    uint16_t   modelId;
    RpGeometry geometry;
    CColModel  colModel;
    bool       loaded;
};

class CModelInfo {
public:
    static void Initialise();
    static const CBaseModelInfo* GetModelInfo(uint16_t modelId);
    static RwTexture* GetTexture(eTexId id);
    static uint32_t GetStreamingMemoryUsedBytes();
    static uint16_t GetLoadedModelCount();
};
