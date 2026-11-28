/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Streaming.cpp & FileLoader.cpp
 * Streams authentic GTA:SA 1.0 US files from SDMMC1 directly into 64 MB SDRAM!
 * ============================================================================ */
#include "Streaming.h"
#include "World.h"
#include "TimeCycle.h"
#include "game_sa/FileMgr.h"
#include "game_sa/Entity/HandlingData.h"
#include "rw_stream.h"
#include "stm32h7_hal.h"
#include "upstream_compat/UpstreamBridge.h"
#include <math.h>
#include <string.h>

namespace {

/* ============================================================================
 * 64 MB FMC SDRAM (0xC0000000) Streaming Arenas (~17 MB used of 64 MB!)
 * ============================================================================ */
static constexpr uint32_t SDRAM_SCRATCH_BYTES = 2u * 1024u * 1024u;  /* 2 MB file read scratch */
static constexpr uint32_t MAX_IMG_ENTRIES     = 16384u;              /* Full gta3.img VER2 index (512 KB) */
static constexpr uint32_t MAX_SDRAM_TEXELS    = 4u * 1024u * 1024u;  /* 8 MB RGB565 texture pool */
static constexpr uint32_t MAX_SDRAM_TEXTURES  = 1024u;
static constexpr uint32_t MAX_SDRAM_VERTS     = 65536u;
static constexpr uint32_t MAX_SDRAM_TRIS      = 65536u;
static constexpr uint32_t MAX_SDRAM_MATS      = 2048u;
static constexpr uint32_t MAX_SDRAM_COLBOXES  = 512u;
static constexpr uint32_t MAX_SDRAM_MODELS    = 256u;
static constexpr uint32_t MAX_IDE_DEFS        = 512u;

struct IdeModelDef {
    uint16_t modelId;
    char     dffName[28];
    char     txdName[28];
    float    drawDist;
};

GTA_SDRAM static uint8_t        s_scratch[SDRAM_SCRATCH_BYTES];
GTA_SDRAM static rw::ImgV2Entry s_imgIndex[MAX_IMG_ENTRIES];
GTA_SDRAM static uint16_t       s_texPixels[MAX_SDRAM_TEXELS];
GTA_SDRAM static RwRaster       s_rasters[MAX_SDRAM_TEXTURES];
GTA_SDRAM static RwTexture      s_textures[MAX_SDRAM_TEXTURES];
GTA_SDRAM static uint32_t       s_texHashes[MAX_SDRAM_TEXTURES];
GTA_SDRAM static RwV3d          s_verts[MAX_SDRAM_VERTS];
GTA_SDRAM static RwV3d          s_norms[MAX_SDRAM_VERTS];
GTA_SDRAM static RwV2d          s_uvs[MAX_SDRAM_VERTS];
GTA_SDRAM static RwRGBA         s_colors[MAX_SDRAM_VERTS];
GTA_SDRAM static RpTriangle     s_tris[MAX_SDRAM_TRIS];
GTA_SDRAM static RpMaterial     s_mats[MAX_SDRAM_MATS];
GTA_SDRAM static CColBox        s_colBoxes[MAX_SDRAM_COLBOXES];
GTA_SDRAM static CBaseModelInfo s_models[MAX_SDRAM_MODELS];
GTA_SDRAM static IdeModelDef    s_ideDefs[MAX_IDE_DEFS];
GTA_SDRAM static char           s_loadedTxds[128][28];

static uint32_t s_imgEntryCount   = 0;
static uint32_t s_texPixelCursor  = 0;
static uint32_t s_texCursor       = 0;
static uint32_t s_vCursor         = 0;
static uint32_t s_tCursor         = 0;
static uint32_t s_mCursor         = 0;
static uint32_t s_cCursor         = 0;
static uint32_t s_modelCount      = 0;
static uint32_t s_ideCount        = 0;
static uint32_t s_loadedTxdCount  = 0;
static FILESTREAM s_gta3ImgHandle = 0;
static CStreamingStats s_stats{};

static inline uint32_t rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool ciEq(const char* a, const char* b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return false;
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

static void appendExt(char* out, size_t maxLen, const char* stem, const char* ext) {
    size_t i = 0;
    while (stem[i] && i + 5 < maxLen) { out[i] = stem[i]; ++i; }
    size_t j = 0;
    while (ext[j] && i + 1 < maxLen) { out[i++] = ext[j++]; }
    out[i] = '\0';
}

static bool findImgEntry(const char* fileName, uint32_t& outOffBytes, uint32_t& outLenBytes) {
    for (uint32_t i = 0; i < s_imgEntryCount; ++i) {
        char nameBuf[25];
        memcpy(nameBuf, s_imgIndex[i].name, 24);
        nameBuf[24] = '\0';
        if (ciEq(nameBuf, fileName)) {
            uint16_t secs = s_imgIndex[i].streamingSizeSectors;
            if (secs == 0) secs = s_imgIndex[i].sizeSectors;
            outOffBytes = s_imgIndex[i].offsetSectors * 2048u;
            outLenBytes = (uint32_t)secs * 2048u;
            return true;
        }
    }
    return false;
}

static RwTexture* lookupTexCallback(const char* name, void*) {
    return CStreaming::FindStreamedTexture(name);
}

static bool loadTxdFromImg(const char* txdStem) {
    if (!txdStem || !txdStem[0] || !s_gta3ImgHandle) return false;
    for (uint32_t i = 0; i < s_loadedTxdCount; ++i) {
        if (ciEq(s_loadedTxds[i], txdStem)) return true;
    }

    char fname[36];
    appendExt(fname, sizeof(fname), txdStem, ".txd");
    uint32_t off = 0, sz = 0;
    if (!findImgEntry(fname, off, sz) || sz == 0 || sz > SDRAM_SCRATCH_BYTES) return false;

    CFileMgr::Seek(s_gta3ImgHandle, (int32_t)off, CFileMgr::SEEK_SET_MODE);
    int32_t got = CFileMgr::Read(s_gta3ImgHandle, s_scratch, (int32_t)sz);
    if (got <= 12) return false;

    uint32_t before = s_texCursor;
    uint32_t decoded = rw::LoadTxdDictionary(s_scratch, (size_t)got,
                                             s_texPixels, MAX_SDRAM_TEXELS, s_texPixelCursor,
                                             s_rasters, s_textures,
                                             MAX_SDRAM_TEXTURES, s_texCursor);
    /* Hash decoded texture names using compiled UNMODIFIED upstream CKeyGen::GetUppercaseKey! */
    for (uint32_t i = before; i < s_texCursor; ++i) {
        s_texHashes[i] = upstream_gtasa::KeyGenUppercase(s_textures[i].name);
    }
    if (s_loadedTxdCount < 128u) {
        strncpy(s_loadedTxds[s_loadedTxdCount], txdStem, 27);
        s_loadedTxds[s_loadedTxdCount][27] = '\0';
        s_loadedTxdCount++;
    }
    s_stats.txdTexturesDecoded += decoded;
    return decoded > 0;
}

static bool loadDffModelFromImg(uint16_t modelId, const char* dffStem, const char* txdStem) {
    if (!s_gta3ImgHandle || s_modelCount >= MAX_SDRAM_MODELS) return false;
    if (CStreaming::GetStreamedModelInfo(modelId) != nullptr) return true;

    if (txdStem && txdStem[0]) {
        loadTxdFromImg(txdStem);
    }

    char fname[36];
    appendExt(fname, sizeof(fname), dffStem, ".dff");
    uint32_t off = 0, sz = 0;
    if (!findImgEntry(fname, off, sz) || sz == 0 || sz > SDRAM_SCRATCH_BYTES) return false;

    CFileMgr::Seek(s_gta3ImgHandle, (int32_t)off, CFileMgr::SEEK_SET_MODE);
    int32_t got = CFileMgr::Read(s_gta3ImgHandle, s_scratch, (int32_t)sz);
    if (got <= 24) return false;

    uint32_t maxV = (MAX_SDRAM_VERTS > s_vCursor) ? (MAX_SDRAM_VERTS - s_vCursor) : 0;
    uint32_t maxT = (MAX_SDRAM_TRIS  > s_tCursor) ? (MAX_SDRAM_TRIS  - s_tCursor) : 0;
    uint32_t maxM = (MAX_SDRAM_MATS  > s_mCursor) ? (MAX_SDRAM_MATS  - s_mCursor) : 0;
    if (maxV > 4096u) maxV = 4096u;
    if (maxT > 8192u) maxT = 8192u;
    if (maxM > 64u)   maxM = 64u;
    if (maxV < 3 || maxT < 1 || maxM < 1) return false;

    RpGeometry geom{};
    RwV3d bbMin{}, bbMax{};
    bool ok = rw::LoadDffFirstGeometry(
        s_scratch, (size_t)got,
        &s_verts[s_vCursor], &s_norms[s_vCursor], &s_uvs[s_vCursor], &s_colors[s_vCursor],
        (uint16_t)maxV,
        &s_tris[s_tCursor], (uint16_t)maxT,
        &s_mats[s_mCursor], (uint16_t)maxM,
        lookupTexCallback, nullptr,
        geom, &bbMin, &bbMax);
    if (!ok) return false;

    CBaseModelInfo& mi = s_models[s_modelCount++];
    mi = {};
    mi.modelId  = modelId;
    mi.geometry = geom;
    mi.loaded   = true;

    if (s_cCursor < MAX_SDRAM_COLBOXES) {
        s_colBoxes[s_cCursor] = CColBox(CVector(bbMin), CVector(bbMax), SURFACE_CONCRETE);
        mi.colModel.m_pBoxes      = &s_colBoxes[s_cCursor];
        mi.colModel.m_nNumBoxes   = 1;
        mi.colModel.m_boundBox    = CBox(CVector(bbMin), CVector(bbMax));
        mi.colModel.m_boundSphere = CSphere(CVector(geom.boundingSphere.center), geom.boundingSphere.radius);
        s_cCursor++;
    }

    s_vCursor += geom.numVertices;
    s_tCursor += geom.numTriangles;
    s_mCursor += geom.numMaterials;
    s_stats.dffModelsStreamed++;
    return true;
}

static void trimToken(char* dst, size_t maxLen, const char*& p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == ',')) ++p;
    size_t i = 0;
    while (p < end && *p != ',' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        if (i + 1 < maxLen) dst[i++] = *p;
        ++p;
    }
    dst[i] = '\0';
}

static float parseFloatTok(const char*& p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == ',')) ++p;
    bool neg = false;
    if (p < end && *p == '-') { neg = true; ++p; } else if (p < end && *p == '+') ++p;
    float v = 0.0f;
    while (p < end && *p >= '0' && *p <= '9') { v = v * 10.0f + (float)(*p - '0'); ++p; }
    if (p < end && *p == '.') {
        ++p;
        float f = 0.1f;
        while (p < end && *p >= '0' && *p <= '9') { v += (float)(*p - '0') * f; f *= 0.1f; ++p; }
    }
    return neg ? -v : v;
}

/* Genuine GTA:SA .IDE parser (objs / cars / peds sections) */
static void parseIdeFile(const char* relPath) {
    uint32_t n = CFileMgr::LoadEntireFile(relPath, s_scratch, SDRAM_SCRATCH_BYTES - 1);
    if (n == 0) return;
    s_scratch[n] = 0;

    enum Section { SEC_NONE, SEC_OBJS, SEC_CARS, SEC_PEDS } sec = SEC_NONE;
    const char* p = (const char*)s_scratch;
    const char* end = p + n;

    while (p < end && s_ideCount < MAX_IDE_DEFS) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
        if (p >= end) break;
        const char* lineEnd = p;
        while (lineEnd < end && *lineEnd != '\n') ++lineEnd;

        if (*p == '#' || *p == ';') { p = lineEnd; continue; }

        char tok0[32];
        const char* cur = p;
        trimToken(tok0, sizeof(tok0), cur, lineEnd);

        if (ciEq(tok0, "objs") || ciEq(tok0, "tobj")) { sec = SEC_OBJS; p = lineEnd; continue; }
        if (ciEq(tok0, "cars")) { sec = SEC_CARS; p = lineEnd; continue; }
        if (ciEq(tok0, "peds")) { sec = SEC_PEDS; p = lineEnd; continue; }
        if (ciEq(tok0, "end"))  { sec = SEC_NONE; p = lineEnd; continue; }

        if (sec != SEC_NONE && tok0[0] >= '0' && tok0[0] <= '9') {
            const char* idp = tok0;
            uint16_t id = (uint16_t)parseFloatTok(idp, tok0 + strlen(tok0));
            char dff[28], txd[28];
            trimToken(dff, sizeof(dff), cur, lineEnd);
            trimToken(txd, sizeof(txd), cur, lineEnd);
            float drawDist = (sec == SEC_OBJS) ? parseFloatTok(cur, lineEnd) : 150.0f;

            if (id > 0 && dff[0] != '\0') {
                IdeModelDef& d = s_ideDefs[s_ideCount++];
                d.modelId = id;
                strncpy(d.dffName, dff, 27); d.dffName[27] = '\0';
                strncpy(d.txdName, txd, 27); d.txdName[27] = '\0';
                d.drawDist = (drawDist > 10.0f) ? drawDist : 150.0f;
                s_stats.ideDefsLoaded++;
            }
        }
        p = lineEnd;
    }
}

static const IdeModelDef* findIdeDef(uint16_t modelId) {
    for (uint32_t i = 0; i < s_ideCount; ++i) {
        if (s_ideDefs[i].modelId == modelId) return &s_ideDefs[i];
    }
    return nullptr;
}

/* Genuine GTA:SA .IPL `inst` parser (places quaternion-rotated buildings into CWorld!) */
static void parseIplFile(const char* relPath) {
    uint32_t n = CFileMgr::LoadEntireFile(relPath, s_scratch, SDRAM_SCRATCH_BYTES - 1);
    if (n == 0) return;
    s_scratch[n] = 0;

    /* Copy IPL text out of scratch? No, collect parsed instances first so loadDffModelFromImg can use s_scratch! */
    struct PendingInst {
        uint16_t modelId;
        CVector  pos;
        float    qx, qy, qz, qw;
    };
    static constexpr uint32_t MAX_PENDING = 96;
    PendingInst pending[MAX_PENDING];
    uint32_t pendingCount = 0;

    bool inInst = false;
    const char* p = (const char*)s_scratch;
    const char* end = p + n;

    while (p < end && pendingCount < MAX_PENDING) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
        if (p >= end) break;
        const char* lineEnd = p;
        while (lineEnd < end && *lineEnd != '\n') ++lineEnd;

        if (*p == '#' || *p == ';') { p = lineEnd; continue; }

        char tok0[32];
        const char* cur = p;
        trimToken(tok0, sizeof(tok0), cur, lineEnd);

        if (ciEq(tok0, "inst")) { inInst = true;  p = lineEnd; continue; }
        if (ciEq(tok0, "end"))  { inInst = false; p = lineEnd; continue; }

        if (inInst && tok0[0] >= '0' && tok0[0] <= '9') {
            const char* idp = tok0;
            uint16_t modelId = (uint16_t)parseFloatTok(idp, tok0 + strlen(tok0));
            char nameTok[32];
            trimToken(nameTok, sizeof(nameTok), cur, lineEnd);
            int interior = (int)parseFloatTok(cur, lineEnd);
            float px = parseFloatTok(cur, lineEnd);
            float py = parseFloatTok(cur, lineEnd);
            float pz = parseFloatTok(cur, lineEnd);
            float qx = parseFloatTok(cur, lineEnd);
            float qy = parseFloatTok(cur, lineEnd);
            float qz = parseFloatTok(cur, lineEnd);
            float qw = parseFloatTok(cur, lineEnd);
            if (interior == 0 && modelId > 0) {
                /* Filter to local neighborhood around Grove Street (or local test coords [-150..+150]) */
                bool nearOrigin = (fabsf(px) < 160.0f && fabsf(py) < 160.0f);
                /* Real GTA:SA Grove Street world coordinates are near (2495, -1666, 13)! */
                bool nearRealGrove = (fabsf(px - 2495.0f) < 140.0f && fabsf(py - (-1666.0f)) < 140.0f);
                if (nearOrigin || nearRealGrove) {
                    if (nearRealGrove) {
                        px -= 2495.0f;
                        py -= (-1666.0f);
                        pz -= 13.3f;
                    }
                    pending[pendingCount++] = {modelId, {px, py, pz}, qx, qy, qz, qw};
                }
            }
        }
        p = lineEnd;
    }

    /* Stream .DFF/.TXD for each placed instance and spawn into CWorld! */
    for (uint32_t i = 0; i < pendingCount; ++i) {
        const PendingInst& inst = pending[i];
        const IdeModelDef* def = findIdeDef(inst.modelId);
        if (def) {
            if (loadDffModelFromImg(inst.modelId, def->dffName, def->txdName)) {
                /* Convert GTA:SA IPL quaternion (inverse conjugate convention) to CMatrix */
                float x = -inst.qx, y = -inst.qy, z = -inst.qz, w = inst.qw;
                float n2 = x*x + y*y + z*z + w*w;
                if (n2 > 1e-6f) {
                    float inv = 1.0f / sqrtf(n2);
                    x *= inv; y *= inv; z *= inv; w *= inv;
                } else {
                    x = y = z = 0.0f; w = 1.0f;
                }
                CMatrix mat;
                mat.m_right   = {1.0f - 2.0f*(y*y + z*z), 2.0f*(x*y + z*w),       2.0f*(x*z - y*w)};
                mat.m_forward = {2.0f*(x*y - z*w),        1.0f - 2.0f*(x*x + z*z),2.0f*(y*z + x*w)};
                mat.m_up      = {2.0f*(x*z + y*w),        2.0f*(y*z - x*w),       1.0f - 2.0f*(x*x + y*y)};
                mat.m_pos     = inst.pos;
                if (CWorld::AddBuildingMatrix(inst.modelId, mat) != nullptr) {
                    s_stats.iplInstancesPlaced++;
                }
            }
        }
    }
}

} // anonymous namespace

void CStreaming::InitialiseFromSD() {
    s_imgEntryCount  = 0;
    s_texPixelCursor = 0;
    s_texCursor      = 0;
    s_vCursor = s_tCursor = s_mCursor = s_cCursor = 0;
    s_modelCount     = 0;
    s_ideCount       = 0;
    s_loadedTxdCount = 0;
    s_gta3ImgHandle  = 0;
    s_stats          = {};

    CFileMgr::Initialise();
    if (!CFileMgr::IsSdMounted()) {
        uart_puts("[SDMMC1] No external SD card mounted -> using built-in PS2 Grove Street assets.\n");
        return;
    }

    s_stats.sdMounted = true;
    uart_puts("[SDMMC1] Virtual SD Card DETECTED! Streaming GTA:SA 1.0 US assets into 64 MB FMC SDRAM (0xC0000000)...\n");

    /* 1. Stream data/handling.cfg */
    uint32_t hLen = CFileMgr::LoadEntireFile("data/handling.cfg", s_scratch, SDRAM_SCRATCH_BYTES - 1);
    if (hLen > 0) {
        s_scratch[hLen] = 0;
        s_stats.handlingRowsLoaded = cHandlingDataMgr::LoadFromHandlingCfgText((const char*)s_scratch, hLen);
    }

    /* 2. Stream data/timecyc.dat */
    uint32_t tLen = CFileMgr::LoadEntireFile("data/timecyc.dat", s_scratch, SDRAM_SCRATCH_BYTES - 1);
    if (tLen > 0) {
        s_scratch[tLen] = 0;
        s_stats.timecycSlotsLoaded = CTimeCycle::LoadFromTimecycDat((const char*)s_scratch, tLen);
    }

    /* 3. Index models/gta3.img (VER2) directly into 64 MB FMC SDRAM */
    s_gta3ImgHandle = CFileMgr::OpenFile("models/gta3.img", "rb");
    if (s_gta3ImgHandle) {
        uint8_t hdr[8]{};
        if (CFileMgr::Read(s_gta3ImgHandle, hdr, 8) == 8 && rd32(hdr) == 0x32524556u) { /* "VER2" */
            uint32_t cnt = rd32(hdr + 4);
            if (cnt > MAX_IMG_ENTRIES) cnt = MAX_IMG_ENTRIES;
            int32_t dirBytes = CFileMgr::Read(s_gta3ImgHandle, s_imgIndex, (int32_t)(cnt * sizeof(rw::ImgV2Entry)));
            s_imgEntryCount = (dirBytes > 0) ? ((uint32_t)dirBytes / sizeof(rw::ImgV2Entry)) : 0u;
            s_stats.imgEntryCount = s_imgEntryCount;
        }
    }

    /* 4. Parse GTA:SA .IDE definitions (Los Santos East / Grove Street + vehicles + peds) */
    parseIdeFile("data/vehicles.ide");
    parseIdeFile("data/peds.ide");
    parseIdeFile("data/maps/LA/LAe2.ide");
    parseIdeFile("data/maps/LA/LAe.ide");

    /* Stream active vehicle models if present in gta3.img (overrides procedural cars with genuine .DFF/.TXD!) */
    static const uint16_t activeVehIds[] = {
        MODEL_CAR_SEDAN, MODEL_CAR_SPORTS, MODEL_CAR_INFERNUS, MODEL_CAR_COPCARLA,
        MODEL_PED_CJ, MODEL_PED_FAM1
    };
    for (uint32_t i = 0; i < sizeof(activeVehIds) / sizeof(activeVehIds[0]); ++i) {
        const IdeModelDef* def = findIdeDef(activeVehIds[i]);
        if (def) {
            loadDffModelFromImg(def->modelId, def->dffName, def->txdName);
        }
    }

    /* 5. Parse GTA:SA .IPL world placements & stream their .DFF/.TXD meshes! */
    parseIplFile("data/maps/LA/LAe2.ipl");
    parseIplFile("data/maps/LA/LAe.ipl");

    /* 6. Probe data/script/main.scm */
    uint32_t scmSz = stm32h7_sd_stat("data/script/main.scm");
    if (scmSz != 0xFFFFFFFFUL) {
        s_stats.mainScmBytes = scmSz;
    }

    s_stats.sdramBytesUsed =
        s_imgEntryCount * sizeof(rw::ImgV2Entry) +
        s_texPixelCursor * sizeof(uint16_t) +
        s_vCursor * (sizeof(RwV3d) * 2 + sizeof(RwV2d) + sizeof(RwRGBA)) +
        s_tCursor * sizeof(RpTriangle) +
        s_mCursor * sizeof(RpMaterial);

    uart_puts("[SDMMC1] Streamed: handling="); uart_put_u32(s_stats.handlingRowsLoaded);
    uart_puts(" timecyc="); uart_put_u32(s_stats.timecycSlotsLoaded);
    uart_puts(" imgEntries="); uart_put_u32(s_stats.imgEntryCount);
    uart_puts(" ide="); uart_put_u32(s_stats.ideDefsLoaded);
    uart_puts(" txd="); uart_put_u32(s_stats.txdTexturesDecoded);
    uart_puts(" dff="); uart_put_u32(s_stats.dffModelsStreamed);
    uart_puts(" ipl="); uart_put_u32(s_stats.iplInstancesPlaced);
    uart_puts(" main.scm="); uart_put_u32(s_stats.mainScmBytes);
    uart_puts("B | SDRAM="); uart_put_u32(s_stats.sdramBytesUsed / 1024u);
    uart_puts(" KB\n");
}

const CBaseModelInfo* CStreaming::GetStreamedModelInfo(uint16_t modelId) {
    for (uint32_t i = 0; i < s_modelCount; ++i) {
        if (s_models[i].modelId == modelId) return &s_models[i];
    }
    return nullptr;
}

RwTexture* CStreaming::FindStreamedTexture(const char* name) {
    if (!name || !name[0]) return nullptr;
    uint32_t h = upstream_gtasa::KeyGenUppercase(name);
    for (uint32_t i = 0; i < s_texCursor; ++i) {
        if (s_texHashes[i] == h) return &s_textures[i];
    }
    return nullptr;
}

const CStreamingStats& CStreaming::GetStats() {
    return s_stats;
}
