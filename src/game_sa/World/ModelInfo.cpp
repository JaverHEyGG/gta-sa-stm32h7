/* ============================================================================
 * PS2-Era GTA: San Andreas Asset Generator & Streaming Pool for STM32H743
 * - 12 high-detail 64x64 RGB565 textures (96 KB in AXI SRAM) incl. alpha-cutout
 * - Sloped multi-part PS2-era 3D vehicles (angled windshields, hoods, rims!)
 * - Authentic CJ's Johnson House (front porch pillars, garage door, gable!)
 * - Curved California Palm Trees with feathery alpha-cutout fronds!
 * ============================================================================ */
#include "ModelInfo.h"
#include "Streaming.h"
#include "rw_rasterizer.h"
#include "stm32h7_hal.h"
#include <math.h>
#include <string.h>

namespace {

static constexpr uint16_t TEX_SIZE = 64;
GTA_RAM_D1 static uint16_t  s_texPixels[TEX_COUNT][TEX_SIZE * TEX_SIZE]; /* 96 KB AXI SRAM */
GTA_RAM_D1 static RwRaster  s_rasters[TEX_COUNT];
GTA_RAM_D1 static RwTexture s_textures[TEX_COUNT];

/* Geometry/Collision Pool split cleanly across STM32H743 DTCM (128 KB) + D2 SRAM (288 KB):
 *  - DTCM (110 KB free): s_verts + s_norms (81.6 KB, zero-wait-state transform reads!)
 *  - D2 SRAM (134 KB free alongside 150 KB Z-buffer): s_uvs + s_colors + s_tris + s_mats */
static constexpr uint32_t MAX_POOL_VERTS = 3400;
static constexpr uint32_t MAX_POOL_TRIS  = 3800;
static constexpr uint32_t MAX_POOL_MATS  = 128;
static constexpr uint32_t MAX_POOL_CBOX  = 64;
static constexpr uint32_t MAX_MODELS     = 18;

GTA_DTCM_BSS static RwV3d      s_verts[MAX_POOL_VERTS];   /* 40.8 KB DTCM */
GTA_DTCM_BSS static RwV3d      s_norms[MAX_POOL_VERTS];   /* 40.8 KB DTCM */
GTA_RAM_D2   static RwV2d      s_uvs[MAX_POOL_VERTS];     /* 27.2 KB D2   */
GTA_RAM_D2   static RwRGBA     s_colors[MAX_POOL_VERTS];  /* 13.6 KB D2   */
GTA_RAM_D2   static RpTriangle s_tris[MAX_POOL_TRIS];     /* 30.4 KB D2   */
GTA_RAM_D2   static RpMaterial s_mats[MAX_POOL_MATS];     /*  3.1 KB D2   */
GTA_RAM_D2   static CColBox    s_colBoxes[MAX_POOL_CBOX]; /*  1.8 KB D2   */
GTA_RAM_D2   static CBaseModelInfo s_models[MAX_MODELS];  /*  1.4 KB D2   */

static uint32_t s_vCursor = 0, s_tCursor = 0, s_mCursor = 0, s_cCursor = 0;
static uint16_t s_modelCount = 0;

static inline uint32_t hash2d(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static inline uint8_t clampU8(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }
static inline int iabs(int v) { return v < 0 ? -v : v; }

static void generateTextures() {
    auto initTex = [](eTexId id, const char* name) {
        s_rasters[id].pixels = s_texPixels[id];
        s_rasters[id].width = TEX_SIZE;
        s_rasters[id].height = TEX_SIZE;
        s_rasters[id].widthMask = TEX_SIZE - 1;
        s_rasters[id].heightMask = TEX_SIZE - 1;
        s_rasters[id].widthShift = 6; /* log2(64) */
        s_textures[id].raster = &s_rasters[id];
        strncpy(s_textures[id].name, name, 15);
        s_textures[id].name[15] = '\0';
    };

    initTex(TEX_ASPHALT,     "la_asphalt64");
    initTex(TEX_SIDEWALK,    "la_sidewalk64");
    initTex(TEX_GRASS,       "la_grass64");
    initTex(TEX_HOUSE_WALL,  "cj_siding64");
    initTex(TEX_GARAGE_DOOR, "cj_garage64");
    initTex(TEX_ROOF_TILE,   "la_shingle64");
    initTex(TEX_BRICK_WALL,  "ganton_wall64");
    initTex(TEX_PALM_BARK,   "palm_bark64");
    initTex(TEX_PALM_FROND,  "palm_frond64");
    initTex(TEX_CONCRETE,    "la_bridge64");
    initTex(TEX_CAR_BODY,    "veh_envmap64");
    initTex(TEX_CAR_GLASS,   "veh_glass64");

    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            int n  = (int)(hash2d(x, y) & 31u) - 16;
            int n2 = (int)(hash2d(x >> 1, y >> 1) & 31u) - 16;

            /* 1. Weathered Los Santos Asphalt (fine aggregate + tire tracks + double yellow center line) */
            {
                int track = (iabs(x - 18) < 5 || iabs(x - 46) < 5) ? -7 : 0;
                int crack = (((x + y * 3) & 63) == 0 && (n > 4)) ? -18 : 0;
                int r = 64 + (n + n2)/3 + track + crack;
                int g = 65 + (n + n2)/3 + track + crack;
                int b = 70 + (n + n2)/3 + track + crack;
                if ((x == 30 || x == 33) && (y % 24 < 15)) {
                    r = 224 + n/4; g = 182 + n/4; b = 46; /* faded LA yellow divider */
                } else if (x <= 2 || x >= 61) {
                    r = 148 + n/4; g = 144 + n/4; b = 136 + n/4; /* concrete gutter curb */
                }
                s_texPixels[TEX_ASPHALT][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 2. Sun-Bleached Los Santos Sidewalk Concrete Slabs */
            {
                int seam = (x == 0 || y == 0 || y == 32) ? -32 : ((x == 1 || y == 1 || y == 33) ? 14 : 0);
                int r = 178 + (n + n2)/4 + seam;
                int g = 170 + (n + n2)/4 + seam;
                int b = 154 + (n + n2)/4 + seam;
                s_texPixels[TEX_SIDEWALK][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 3. Dry California Ganton Lawn Grass */
            {
                int blade = ((x * 5 + y * 11) & 7) == 0 ? 12 : -4;
                int patch = (n2 > 6) ? 14 : 0; /* sunny olive patch */
                int r = 84 + n/2 + patch;
                int g = 132 + n/2 + blade;
                int b = 52 + n/3;
                s_texPixels[TEX_GRASS][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 4. Authentic CJ Johnson House Clapboard Siding + Shuttered Sash Windows */
            {
                int plank = ((y & 3) == 0) ? -22 : (((y & 3) == 1) ? 8 : 0);
                int r = 212 + plank + n/5, g = 200 + plank + n/5, b = 172 + plank + n/5;
                /* Bottom concrete foundation trim */
                if (y >= 58) { r = 152 + n/4; g = 148 + n/4; b = 140 + n/4; }

                /* Twin double-hung windows with dark green LA shutters & mullions */
                auto drawWindow = [&](int wx0, int wx1, int wy0, int wy1) {
                    if (y >= wy0 && y <= wy1) {
                        /* Shutters left & right */
                        if ((x >= wx0 - 4 && x < wx0) || (x > wx1 && x <= wx1 + 4)) {
                            int slat = (y & 1) ? -14 : 8;
                            r = 48 + slat; g = 78 + slat; b = 56 + slat;
                        } else if (x >= wx0 && x <= wx1) {
                            bool frame = (x == wx0 || x == wx1 || y == wy0 || y == wy1 ||
                                          y == (wy0 + wy1)/2 || x == (wx0 + wx1)/2);
                            if (frame) { r = 240; g = 238; b = 232; }
                            else {
                                /* Reflective sky-tinted interior glass */
                                int grad = (y - wy0) * 2;
                                r = 46 + grad/2; g = 62 + grad/2; b = 78 + grad;
                            }
                        }
                    }
                };
                drawWindow(10, 24, 14, 42);
                drawWindow(40, 54, 14, 42);
                s_texPixels[TEX_HOUSE_WALL][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 5. Iconic CJ Save-Garage White Ribbed Roll-Up Door */
            {
                int panel = ((y % 12) == 0) ? -38 : (((y % 12) == 1) ? 14 : 0);
                int inset = (x > 6 && x < 58 && (y % 12) > 2 && (y % 12) < 10 &&
                             ((x % 14) == 0 || (x % 14) == 12)) ? -18 : 0;
                int grime = (y > 52) ? -(y - 52) * 2 : 0;
                int r = 228 + panel + inset + grime + n/6;
                int g = 225 + panel + inset + grime + n/6;
                int b = 216 + panel + inset + grime + n/6;
                /* Garage frame surround */
                if (x < 3 || x > 60 || y < 3) { r = 135; g = 128; b = 116; }
                /* Handle in bottom center */
                if (x >= 28 && x <= 36 && y >= 50 && y <= 52) { r = 60; g = 62; b = 66; }
                s_texPixels[TEX_GARAGE_DOOR][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 6. Detailed Overlapping Terracotta/Asphalt Shingle Roof */
            {
                int row = ((y & 7) == 0) ? -34 : (((y & 7) == 7) ? -14 : 0);
                int col = (((x + ((y >> 3) & 1) * 8) & 15) == 0) ? -22 : 0;
                int r = 132 + row + col + (n + n2)/3;
                int g = 84  + row + col + (n + n2)/3;
                int b = 62  + row + col + (n + n2)/4;
                s_texPixels[TEX_ROOF_TILE][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 7. Ganton Cinderblock Garden Wall with Subtle Grove St Green Accent */
            {
                int mortar = ((y & 7) == 0 || (((x + ((y >> 3) & 1) * 10) % 20) == 0)) ? -34 : 0;
                int r = 166 + mortar + n/3, g = 152 + mortar + n/3, b = 134 + mortar + n/3;
                if (y < 4) { r = 192; g = 184; b = 172; } /* top concrete coping */
                s_texPixels[TEX_BRICK_WALL][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 8. Diamond-Pattern California Palm Trunk Bark */
            {
                int diag = (((x + y) & 7) == 0 || ((x - y + 64) & 7) == 0) ? -28 : 0;
                int ring = ((y & 3) == 0) ? -14 : 0;
                int r = 128 + diag + ring + n/3;
                int g = 98  + diag + ring + n/3;
                int b = 72  + diag + ring + n/4;
                s_texPixels[TEX_PALM_BARK][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 9. Feathered Palm Frond with Alpha Cutout (0xF81F magenta = transparent!) */
            {
                float fx = ((float)x - 31.5f) / 31.5f; /* -1..+1 across frond width */
                float fy = (float)y / 63.0f;           /* 0=base .. 1=tip */
                float envWidth = sinf(fy * 3.14159f) * 0.95f + 0.08f;
                bool isStem = fabsf(fx) < 0.09f;
                /* Serrated leaflet blades radiating at 45 deg */
                int bladeGap = ((y + (int)(fabsf(fx) * 18.0f)) % 6);
                bool insideLeaf = (fabsf(fx) <= envWidth) && (isStem || bladeGap < 4);
                if (!insideLeaf) {
                    s_texPixels[TEX_PALM_FROND][y * TEX_SIZE + x] = rw::COLORKEY_TRANSPARENT;
                } else {
                    int rib = isStem ? 24 : (bladeGap == 0 ? -18 : 6);
                    int r = 46 + rib + n/4;
                    int g = 132 + rib + (int)(fy * 20.0f) + n/3;
                    int b = 38 + n/4;
                    s_texPixels[TEX_PALM_FROND][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
                }
            }

            /* 10. Weathered Ganton Concrete Bridge Overpass */
            {
                int seam = (x == 0 || x == 32 || y == 0 || y == 32) ? -22 : 0;
                int streak = (y > 40) ? -((y - 40) * 3) / 4 : 0;
                int r = 158 + seam + streak + (n + n2)/4;
                int g = 154 + seam + streak + (n + n2)/4;
                int b = 144 + seam + streak + (n + n2)/4;
                s_texPixels[TEX_CONCRETE][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }

            /* 11. PS2 GTA:SA Glossy Metallic Automotive Reflection Map (chrome horizon band!) */
            {
                int lum;
                if (y < 14)       lum = 228 + (14 - y) * 2;        /* sky reflection */
                else if (y < 22)  lum = 255;                        /* bright specular horizon highlight! */
                else if (y < 30)  lum = 180 + (30 - y) * 6;        /* crisp chrome reflection edge */
                else              lum = 195 + ((y - 30) * 3) / 4;  /* lower body ground sheen */
                if (y == 32 || y == 33) lum -= 28;                  /* classic side body trim molding */
                s_texPixels[TEX_CAR_BODY][y * TEX_SIZE + x] = rwRGB565(clampU8(lum), clampU8(lum), clampU8(lum));
            }

            /* 12. Reflective Automotive Tinted Glass (Sky-to-interior specular gradient) */
            {
                int refl = (y < 24) ? (120 - y * 3) : 44;
                int sheen = (iabs(x - y) < 8) ? 34 : 0; /* diagonal specular reflection streak */
                int r = 38 + refl/2 + sheen;
                int g = 52 + refl/2 + sheen;
                int b = 68 + (refl*2)/3 + sheen;
                s_texPixels[TEX_CAR_GLASS][y * TEX_SIZE + x] = rwRGB565(clampU8(r), clampU8(g), clampU8(b));
            }
        }
    }
}

struct MeshBuilder {
    uint32_t vBase, tBase, mBase, cBase;
    uint16_t vCount = 0, tCount = 0, mCount = 0, cCount = 0;
    float    maxRadiusSq = 1.0f;

    void Begin() { vBase = s_vCursor; tBase = s_tCursor; mBase = s_mCursor; cBase = s_cCursor; }

    uint16_t AddMaterial(eTexId texId, RwRGBA color, uint8_t flags = 0) {
        uint16_t idx = mCount++;
        RpMaterial& m = s_mats[s_mCursor++];
        m.texture = (texId < TEX_COUNT) ? &s_textures[texId] : nullptr;
        m.color = color; m.ambient = 1.0f; m.diffuse = 1.0f; m.specular = 0.0f; m.flags = flags;
        return idx;
    }

    uint16_t AddVert(float x, float y, float z, float nx, float ny, float nz,
                     float u, float v, RwRGBA col = {255,255,255,255}) {
        if (s_vCursor >= MAX_POOL_VERTS) return vCount ? (uint16_t)(vCount - 1) : 0;
        uint16_t idx = vCount++;
        uint32_t g = s_vCursor++;
        s_verts[g] = {x, y, z}; s_norms[g] = {nx, ny, nz}; s_uvs[g] = {u, v}; s_colors[g] = col;
        float r2 = x*x + y*y + z*z;
        if (r2 > maxRadiusSq) maxRadiusSq = r2;
        return idx;
    }

    void AddTri(uint16_t a, uint16_t b, uint16_t c, uint16_t mat) {
        if (s_tCursor >= MAX_POOL_TRIS) return;
        RpTriangle& t = s_tris[s_tCursor++];
        t.vertIndex[0] = a; t.vertIndex[1] = b; t.vertIndex[2] = c; t.matIndex = mat;
        tCount++;
    }

    void AddQuad(const RwV3d& p0, const RwV3d& p1, const RwV3d& p2, const RwV3d& p3,
                 const RwV3d& n, float uScale, float vScale, uint16_t mat,
                 RwRGBA col = {255,255,255,255}) {
        uint16_t i0 = AddVert(p0.x, p0.y, p0.z, n.x, n.y, n.z, 0.0f,   0.0f,   col);
        uint16_t i1 = AddVert(p1.x, p1.y, p1.z, n.x, n.y, n.z, uScale, 0.0f,   col);
        uint16_t i2 = AddVert(p2.x, p2.y, p2.z, n.x, n.y, n.z, uScale, vScale, col);
        uint16_t i3 = AddVert(p3.x, p3.y, p3.z, n.x, n.y, n.z, 0.0f,   vScale, col);
        AddTri(i0, i1, i2, mat);
        AddTri(i0, i2, i3, mat);
    }

    void AddTriPts(const RwV3d& p0, const RwV3d& p1, const RwV3d& p2,
                   const RwV3d& n, float u0, float v0, float u1, float v1, float u2, float v2,
                   uint16_t mat, RwRGBA col = {255,255,255,255}) {
        uint16_t i0 = AddVert(p0.x, p0.y, p0.z, n.x, n.y, n.z, u0, v0, col);
        uint16_t i1 = AddVert(p1.x, p1.y, p1.z, n.x, n.y, n.z, u1, v1, col);
        uint16_t i2 = AddVert(p2.x, p2.y, p2.z, n.x, n.y, n.z, u2, v2, col);
        AddTri(i0, i1, i2, mat);
    }

    void AddBox(float x0, float y0, float z0, float x1, float y1, float z1,
                uint16_t matSide, uint16_t matTop, float uvScale = 1.0f,
                RwRGBA col = {255,255,255,255}) {
        AddQuad({x0,y0,z1}, {x1,y0,z1}, {x1,y1,z1}, {x0,y1,z1}, {0,0,1}, uvScale, uvScale, matTop, col);
        AddQuad({x0,y0,z0}, {x1,y0,z0}, {x1,y0,z1}, {x0,y0,z1}, {0,-1,0}, uvScale, uvScale, matSide, col);
        AddQuad({x1,y1,z0}, {x0,y1,z0}, {x0,y1,z1}, {x1,y1,z1}, {0,1,0}, uvScale, uvScale, matSide, col);
        AddQuad({x0,y1,z0}, {x0,y0,z0}, {x0,y0,z1}, {x0,y1,z1}, {-1,0,0}, uvScale, uvScale, matSide, col);
        AddQuad({x1,y0,z0}, {x1,y1,z0}, {x1,y1,z1}, {x1,y0,z1}, {1,0,0}, uvScale, uvScale, matSide, col);
    }

    /* Sloped Frustum / Tapered Prism (for authentic sloped car hoods, windshields, cabins & limbs!) */
    void AddSlopedPrism(float bx0, float by0, float bx1, float by1, float bz,
                        float tx0, float ty0, float tx1, float ty1, float tz,
                        uint16_t matFront, uint16_t matBack, uint16_t matSide, uint16_t matTop) {
        /* Top */
        AddQuad({tx0,ty0,tz}, {tx1,ty0,tz}, {tx1,ty1,tz}, {tx0,ty1,tz}, {0,0,1}, 1.0f, 1.0f, matTop);
        /* Rear (-Y) */
        AddQuad({bx0,by0,bz}, {bx1,by0,bz}, {tx1,ty0,tz}, {tx0,ty0,tz}, {0,-0.8f,0.6f}, 1.0f, 1.0f, matBack);
        /* Front (+Y) */
        AddQuad({bx1,by1,bz}, {bx0,by1,bz}, {tx0,ty1,tz}, {tx1,ty1,tz}, {0, 0.8f,0.6f}, 1.0f, 1.0f, matFront);
        /* Left (-X) */
        AddQuad({bx0,by1,bz}, {bx0,by0,bz}, {tx0,ty0,tz}, {tx0,ty1,tz}, {-0.9f,0,0.4f}, 1.0f, 1.0f, matSide);
        /* Right (+X) */
        AddQuad({bx1,by0,bz}, {bx1,by1,bz}, {tx1,ty1,tz}, {tx1,ty0,tz}, { 0.9f,0,0.4f}, 1.0f, 1.0f, matSide);
    }

    /* Compact Shared-Vertex Octagonal 3D Car Wheel with Silver Alloy Rim (25 verts/wheel!) */
    void AddWheel(float cx, float cy, float cz, float halfWidth, float radius, uint16_t matTire, uint16_t matRim) {
        const int segs = 8;
        float xOut = (cx < 0.0f) ? (cx - halfWidth) : (cx + halfWidth);
        float xIn  = (cx < 0.0f) ? (cx + halfWidth) : (cx - halfWidth);
        float rimR = radius * 0.56f;
        float sideSign = (cx < 0.0f) ? -1.0f : 1.0f;

        uint16_t hub = AddVert(xOut, cy, cz, sideSign, 0, 0, 0.5f, 0.5f);
        uint16_t rRing[8], oRing[8], iRing[8];
        for (int i = 0; i < segs; ++i) {
            float a = (float)i * (GTA_TWO_PI / (float)segs);
            float c = cosf(a), s = sinf(a);
            rRing[i] = AddVert(xOut, cy + c*rimR,   cz + s*rimR,   sideSign, 0, 0, 0.5f, 0.5f);
            oRing[i] = AddVert(xOut, cy + c*radius, cz + s*radius, sideSign*0.5f, c*0.86f, s*0.86f, 0, 0);
            iRing[i] = AddVert(xIn,  cy + c*radius, cz + s*radius, 0, c, s, 0, 0);
        }
        for (int i = 0; i < segs; ++i) {
            int j = (i + 1) & 7;
            if (cx < 0.0f) {
                AddTri(hub, rRing[i], rRing[j], matRim);
                AddTri(rRing[i], oRing[i], oRing[j], matTire);
                AddTri(rRing[i], oRing[j], rRing[j], matTire);
                AddTri(iRing[i], iRing[j], oRing[j], matTire);
                AddTri(iRing[i], oRing[j], oRing[i], matTire);
            } else {
                AddTri(hub, rRing[j], rRing[i], matRim);
                AddTri(rRing[j], oRing[j], oRing[i], matTire);
                AddTri(rRing[j], oRing[i], rRing[i], matTire);
                AddTri(iRing[i], oRing[i], oRing[j], matTire);
                AddTri(iRing[i], oRing[j], iRing[j], matTire);
            }
        }
    }

    void AddColBox(float x0, float y0, float z0, float x1, float y1, float z1, eSurfaceType surf = SURFACE_CONCRETE) {
        s_colBoxes[s_cCursor++] = CColBox({x0,y0,z0}, {x1,y1,z1}, surf);
        cCount++;
    }

    void Finish(uint16_t modelId) {
        CBaseModelInfo& mi = s_models[s_modelCount++];
        mi.modelId = modelId;
        mi.loaded = true;
        mi.geometry.vertices     = &s_verts[vBase];
        mi.geometry.normals      = &s_norms[vBase];
        mi.geometry.texCoords    = &s_uvs[vBase];
        mi.geometry.preLitLum    = &s_colors[vBase];
        mi.geometry.triangles    = &s_tris[tBase];
        mi.geometry.materials    = &s_mats[mBase];
        mi.geometry.numVertices  = vCount;
        mi.geometry.numTriangles = tCount;
        mi.geometry.numMaterials = mCount;
        mi.geometry.boundingSphere = {{0,0,0}, sqrtf(maxRadiusSq)};

        mi.colModel.m_pBoxes = (cCount > 0) ? &s_colBoxes[cBase] : nullptr;
        mi.colModel.m_nNumBoxes = cCount;
        mi.colModel.m_boundSphere = CSphere({0,0,0}, mi.geometry.boundingSphere.radius);
    }
};

static void buildModels() {
    /* 1. MODEL_GROUND_ROAD: Wide Los Santos Boulevard + Concrete Sidewalks (60m x 14m) */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mAsph = mb.AddMaterial(TEX_ASPHALT,  {255,255,255,255}, 2);
        uint16_t mWalk = mb.AddMaterial(TEX_SIDEWALK, {255,255,255,255}, 2);
        for (int i = 0; i < 6; ++i) {
            float y0 = -30.0f + (float)i * 10.0f, y1 = y0 + 10.0f;
            mb.AddQuad({-5.5f,y0,0.08f}, {5.5f,y0,0.08f}, {5.5f,y1,0.08f}, {-5.5f,y1,0.08f}, {0,0,1}, 1.0f, 1.5f, mAsph);
            mb.AddQuad({-7.8f,y0,0.14f}, {-5.5f,y0,0.14f}, {-5.5f,y1,0.14f}, {-7.8f,y1,0.14f}, {0,0,1}, 1.0f, 3.0f, mWalk);
            mb.AddQuad({ 5.5f,y0,0.14f}, { 7.8f,y0,0.14f}, { 7.8f,y1,0.14f}, { 5.5f,y1,0.14f}, {0,0,1}, 1.0f, 3.0f, mWalk);
        }
        mb.Finish(MODEL_GROUND_ROAD);
    }

    /* 2. MODEL_GROUND_GRASS */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mGrass = mb.AddMaterial(TEX_GRASS, {245,245,235,255}, 2);
        const float step = 28.0f;
        for (int iy = -3; iy < 3; ++iy) {
            for (int ix = -3; ix < 3; ++ix) {
                float x0 = ix * step, x1 = x0 + step;
                float y0 = iy * step, y1 = y0 + step;
                mb.AddQuad({x0,y0,0.0f}, {x1,y0,0.0f}, {x1,y1,0.0f}, {x0,y1,0.0f}, {0,0,1}, 4.0f, 4.0f, mGrass);
            }
        }
        mb.Finish(MODEL_GROUND_GRASS);
    }

    /* 3. MODEL_GROUND_SIDEWALK: Smooth 24-segment Grove Street Cul-de-Sac Ring + Raised Curbs! */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mAsph  = mb.AddMaterial(TEX_ASPHALT,  {250,250,250,255}, 2);
        uint16_t mWalk  = mb.AddMaterial(TEX_SIDEWALK, {255,255,255,255}, 2);
        uint16_t mGrass = mb.AddMaterial(TEX_GRASS,    {255,255,242,255}, 2);
        const int segs = 24;
        const float rInner = 6.2f, rCurb = 6.7f, rOuter = 16.5f, rWalk = 19.6f;
        for (int i = 0; i < segs; ++i) {
            float a0 = (float)i * (GTA_TWO_PI / (float)segs);
            float a1 = (float)(i + 1) * (GTA_TWO_PI / (float)segs);
            float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
            /* Center raised grass island */
            uint16_t ic = mb.AddVert(0, 0, 0.22f, 0,0,1, 0.5f, 0.5f);
            uint16_t ia = mb.AddVert(c0*rInner, s0*rInner, 0.20f, 0,0,1, 0.5f+c0, 0.5f+s0);
            uint16_t ib = mb.AddVert(c1*rInner, s1*rInner, 0.20f, 0,0,1, 0.5f+c1, 0.5f+s1);
            mb.AddTri(ic, ia, ib, mGrass);
            /* Inner concrete curb ring */
            mb.AddQuad({c0*rInner, s0*rInner, 0.19f}, {c0*rCurb, s0*rCurb, 0.16f},
                       {c1*rCurb, s1*rCurb, 0.16f}, {c1*rInner, s1*rInner, 0.19f}, {0,0,1}, 0.5f, 0.5f, mWalk);
            /* Asphalt cul-de-sac roadway */
            mb.AddQuad({c0*rCurb, s0*rCurb, 0.10f}, {c0*rOuter, s0*rOuter, 0.10f},
                       {c1*rOuter, s1*rOuter, 0.10f}, {c1*rCurb, s1*rCurb, 0.10f}, {0,0,1}, 1.0f, 1.0f, mAsph);
            /* Skip West exit sector (a ~ PI) for outer sidewalk so Grove St boulevard joins seamlessly! */
            float midA = (a0 + a1) * 0.5f;
            if (fabsf(midA - GTA_PI) > 0.34f) {
                mb.AddQuad({c0*rOuter, s0*rOuter, 0.15f}, {c0*rWalk, s0*rWalk, 0.15f},
                           {c1*rWalk, s1*rWalk, 0.15f}, {c1*rOuter, s1*rOuter, 0.15f}, {0,0,1}, 1.0f, 1.0f, mWalk);
            }
        }
        mb.Finish(MODEL_GROUND_SIDEWALK);
    }

    /* 4. MODEL_DRIVEWAY: Concrete driveway slab */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mWalk = mb.AddMaterial(TEX_SIDEWALK, {240,238,232,255}, 2);
        mb.AddQuad({-2.2f,-4.5f,0.12f}, {2.2f,-4.5f,0.12f}, {2.2f,4.5f,0.12f}, {-2.2f,4.5f,0.12f}, {0,0,1}, 1.5f, 2.5f, mWalk);
        mb.Finish(MODEL_DRIVEWAY);
    }

    /* 5. MODEL_JOHNSON_HOUSE: Authentic 2-Story CJ Home w/ Porch Pillars, Garage Door, Gable & Chimney! */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mWall   = mb.AddMaterial(TEX_HOUSE_WALL,  {250, 244, 228, 255});
        uint16_t mGarage = mb.AddMaterial(TEX_GARAGE_DOOR, {255, 255, 255, 255});
        uint16_t mRoof   = mb.AddMaterial(TEX_ROOF_TILE,   {235, 212, 195, 255});
        uint16_t mTrim   = mb.AddMaterial(TEX_SIDEWALK,    {242, 240, 236, 255});
        uint16_t mDoor   = mb.AddMaterial(TEX_COUNT,       { 96,  62,  42, 255});
        uint16_t mChimn  = mb.AddMaterial(TEX_BRICK_WALL,  {182, 128, 108, 255});

        /* Main 2-story house body */
        mb.AddBox(-5.6f, -4.4f, 0.0f, 5.6f, 4.4f, 6.2f, mWall, mRoof, 2.0f);
        /* Triangular gable attic end walls (-X and +X) */
        mb.AddTriPts({-5.6f,-4.4f,6.2f}, {-5.6f, 4.4f,6.2f}, {-5.6f, 0.0f,8.8f}, {-1,0,0}, 0,0, 1,0, 0.5f,0.5f, mTrim);
        mb.AddTriPts({ 5.6f, 4.4f,6.2f}, { 5.6f,-4.4f,6.2f}, { 5.6f, 0.0f,8.8f}, { 1,0,0}, 0,0, 1,0, 0.5f,0.5f, mTrim);
        /* Overhanging pitched shingle roof */
        mb.AddQuad({-6.1f,-4.9f,6.1f}, {6.1f,-4.9f,6.1f}, {6.1f,0.0f,8.9f}, {-6.1f,0.0f,8.9f}, {0,-0.48f,0.88f}, 3.0f, 2.0f, mRoof);
        mb.AddQuad({ 6.1f, 4.9f,6.1f}, {-6.1f,4.9f,6.1f}, {-6.1f,0.0f,8.9f}, {6.1f,0.0f,8.9f}, {0, 0.48f,0.88f}, 3.0f, 2.0f, mRoof);
        /* Brick Chimney on roof */
        mb.AddBox(-3.6f, 1.2f, 6.4f, -2.5f, 2.3f, 9.5f, mChimn, mChimn, 1.0f);

        /* Iconic Front Porch (-Y): raised wooden deck, front steps, 4 slim white pillars, railing & pitched canopy */
        mb.AddBox(-4.6f, -6.7f, 0.0f,  4.6f, -4.4f, 0.48f, mTrim, mTrim, 1.5f);
        mb.AddBox(-1.4f, -7.4f, 0.0f,  1.4f, -6.7f, 0.25f, mTrim, mTrim, 1.0f); /* porch steps */
        mb.AddBox(-4.7f, -6.8f, 3.15f, 4.7f, -4.4f, 3.45f, mRoof, mRoof, 2.0f); /* canopy */
        /* 4 White Wooden Porch Columns */
        const float px[4] = {-4.4f, -1.6f, 1.6f, 4.4f};
        for (int i = 0; i < 4; ++i) {
            mb.AddBox(px[i]-0.11f, -6.65f, 0.48f, px[i]+0.11f, -6.43f, 3.15f, mTrim, mTrim, 1.0f);
        }
        /* Porch wooden balustrades */
        mb.AddBox(-4.4f, -6.58f, 1.15f, -1.6f, -6.48f, 1.32f, mTrim, mTrim, 1.0f);
        mb.AddBox( 1.6f, -6.58f, 1.15f,  4.4f, -6.48f, 1.32f, mTrim, mTrim, 1.0f);
        /* Front Door */
        mb.AddQuad({-0.72f,-4.44f,0.48f}, {0.72f,-4.44f,0.48f}, {0.72f,-4.44f,2.65f}, {-0.72f,-4.44f,2.65f}, {0,-1,0}, 1,1, mDoor);

        /* Iconic CJ Save-Garage on the Right (+X) with White Roll-Up Garage Door! */
        mb.AddBox(5.6f, -3.6f, 0.0f, 10.0f, 3.8f, 3.65f, mTrim, mRoof, 1.0f);
        mb.AddQuad({6.0f,-3.64f,0.1f}, {9.6f,-3.64f,0.1f}, {9.6f,-3.64f,2.95f}, {6.0f,-3.64f,2.95f}, {0,-1,0}, 1.0f, 1.0f, mGarage);

        mb.AddColBox(-5.7f, -4.5f, 0.0f,  5.7f, 4.5f, 8.8f, SURFACE_WOOD);
        mb.AddColBox( 5.6f, -3.7f, 0.0f, 10.1f, 3.9f, 3.8f, SURFACE_CONCRETE);
        mb.Finish(MODEL_JOHNSON_HOUSE);
    }

    /* 6. MODEL_GROVE_HOUSE: Sweet's / Ryder's / Ganton LA Bungalow */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mWall = mb.AddMaterial(TEX_HOUSE_WALL, {255, 255, 255, 255}); /* tintable per house */
        uint16_t mRoof = mb.AddMaterial(TEX_ROOF_TILE,  {220, 198, 180, 255});
        uint16_t mTrim = mb.AddMaterial(TEX_SIDEWALK,   {236, 234, 228, 255});
        uint16_t mDoor = mb.AddMaterial(TEX_COUNT,      { 86,  58,  40, 255});
        mb.AddBox(-4.8f, -4.0f, 0.0f, 4.8f, 4.0f, 3.85f, mWall, mRoof, 1.5f);
        mb.AddTriPts({-4.8f,-4.0f,3.85f}, {-4.8f, 4.0f,3.85f}, {-4.8f, 0.0f,6.1f}, {-1,0,0}, 0,0, 1,0, 0.5f,0.5f, mTrim);
        mb.AddTriPts({ 4.8f, 4.0f,3.85f}, { 4.8f,-4.0f,3.85f}, { 4.8f, 0.0f,6.1f}, { 1,0,0}, 0,0, 1,0, 0.5f,0.5f, mTrim);
        mb.AddQuad({-5.3f,-4.5f,3.75f}, {5.3f,-4.5f,3.75f}, {5.3f,0.0f,6.15f}, {-5.3f,0.0f,6.15f}, {0,-0.46f,0.89f}, 2.5f, 1.5f, mRoof);
        mb.AddQuad({ 5.3f, 4.5f,3.75f}, {-5.3f,4.5f,3.75f}, {-5.3f,0.0f,6.15f}, {5.3f,0.0f,6.15f}, {0, 0.46f,0.89f}, 2.5f, 1.5f, mRoof);
        mb.AddBox(-1.6f, -5.2f, 0.0f, 1.6f, -4.0f, 0.35f, mTrim, mTrim, 1.0f);
        mb.AddQuad({-0.6f,-4.04f,0.35f}, {0.6f,-4.04f,0.35f}, {0.6f,-4.04f,2.35f}, {-0.6f,-4.04f,2.35f}, {0,-1,0}, 1,1, mDoor);
        mb.AddColBox(-4.9f, -4.1f, 0.0f, 4.9f, 4.1f, 6.2f, SURFACE_WOOD);
        mb.Finish(MODEL_GROVE_HOUSE);
    }

    /* 7. MODEL_BRIDGE_OVERPASS: Iconic Ganton Concrete Bridge Overpass */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mConc = mb.AddMaterial(TEX_CONCRETE,   {235, 232, 224, 255});
        uint16_t mRail = mb.AddMaterial(TEX_BRICK_WALL, {212, 206, 196, 255});
        mb.AddBox(-16.5f, -4.4f, 5.4f, 16.5f, 4.4f, 6.9f, mConc, mConc, 3.0f);
        mb.AddBox(-16.5f, -4.4f, 6.9f, 16.5f, -3.8f, 7.95f, mRail, mConc, 2.0f);
        mb.AddBox(-16.5f,  3.8f, 6.9f, 16.5f,  4.4f, 7.95f, mRail, mConc, 2.0f);
        mb.AddBox(-16.0f, -4.1f, 0.0f, -8.8f, 4.1f, 5.4f, mConc, mConc, 1.5f);
        mb.AddBox(  8.8f, -4.1f, 0.0f, 16.0f, 4.1f, 5.4f, mConc, mConc, 1.5f);
        mb.AddColBox(-16.0f, -4.1f, 0.0f, -8.8f, 4.1f, 5.4f, SURFACE_CONCRETE);
        mb.AddColBox(  8.8f, -4.1f, 0.0f, 16.0f, 4.1f, 5.4f, SURFACE_CONCRETE);
        mb.Finish(MODEL_BRIDGE_OVERPASS);
    }

    /* 8. MODEL_GARDEN_WALL */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mBrick = mb.AddMaterial(TEX_BRICK_WALL, {245, 238, 228, 255});
        mb.AddBox(-5.0f, -0.22f, 0.0f, 5.0f, 0.22f, 1.55f, mBrick, mBrick, 2.0f);
        mb.AddColBox(-5.0f, -0.3f, 0.0f, 5.0f, 0.3f, 1.6f, SURFACE_CONCRETE);
        mb.Finish(MODEL_GARDEN_WALL);
    }

    /* 9. MODEL_PALM_TREE: Graceful Curved 4-Segment Trunk + 8 Feathered Alpha-Cutout Fronds! */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mBark = mb.AddMaterial(TEX_PALM_BARK,  {245, 235, 220, 255});
        uint16_t mLeaf = mb.AddMaterial(TEX_PALM_FROND, {240, 255, 230, 255}, 2 | 4); /* double-sided + alpha cutout! */
        /* Graceful LA curved trunk */
        mb.AddSlopedPrism(-0.32f,-0.32f, 0.32f,0.32f, 0.0f,  -0.18f,-0.26f, 0.34f,0.26f, 3.6f, mBark,mBark,mBark,mBark);
        mb.AddSlopedPrism(-0.18f,-0.26f, 0.34f,0.26f, 3.6f,   0.05f,-0.22f, 0.49f,0.22f, 7.2f, mBark,mBark,mBark,mBark);
        mb.AddSlopedPrism( 0.05f,-0.22f, 0.49f,0.22f, 7.2f,   0.22f,-0.17f, 0.56f,0.17f,10.8f, mBark,mBark,mBark,mBark);
        float topX = 0.39f, topY = 0.0f, topZ = 10.7f;
        /* 8 arched feathered fronds */
        for (int f = 0; f < 8; ++f) {
            float a = (float)f * (GTA_TWO_PI / 8.0f);
            float ca = cosf(a), sa = sinf(a);
            float px = -sa * 0.85f, py = ca * 0.85f;
            float droop = (f & 1) ? 0.55f : -0.25f;
            RwV3d b0{topX - px*0.2f, topY - py*0.2f, topZ};
            RwV3d b1{topX + px*0.2f, topY + py*0.2f, topZ};
            RwV3d m0{topX + ca*2.1f - px, topY + sa*2.1f - py, topZ + 0.9f + droop};
            RwV3d m1{topX + ca*2.1f + px, topY + sa*2.1f + py, topZ + 0.9f + droop};
            RwV3d t0{topX + ca*4.2f - px*0.45f, topY + sa*4.2f - py*0.45f, topZ - 0.8f + droop};
            RwV3d t1{topX + ca*4.2f + px*0.45f, topY + sa*4.2f + py*0.45f, topZ - 0.8f + droop};
            mb.AddQuad(b0, b1, m1, m0, {0,0,1}, 1.0f, 0.5f, mLeaf);
            mb.AddQuad(m0, m1, t1, t0, {0,0,1}, 1.0f, 0.5f, mLeaf);
        }
        mb.AddColBox(-0.35f, -0.35f, 0.0f, 0.45f, 0.35f, 6.0f, SURFACE_WOOD);
        mb.Finish(MODEL_PALM_TREE);
    }

    /* 10. MODEL_STREET_LAMP */
    {
        MeshBuilder mb; mb.Begin();
        uint16_t mPole = mb.AddMaterial(TEX_CONCRETE, {148, 152, 160, 255});
        uint16_t mGlow = mb.AddMaterial(TEX_COUNT,    {255, 232, 154, 255}, 1);
        mb.AddSlopedPrism(-0.14f,-0.14f, 0.14f,0.14f, 0.0f, -0.08f,-0.08f, 0.08f,0.08f, 6.4f, mPole,mPole,mPole,mPole);
        mb.AddBox(-0.08f, -0.08f, 6.2f, 1.55f, 0.08f, 6.38f, mPole, mPole, 1.0f);
        mb.AddBox( 1.20f, -0.22f, 5.95f, 1.68f, 0.22f, 6.22f, mGlow, mGlow, 1.0f);
        mb.AddColBox(-0.18f, -0.18f, 0.0f, 0.18f, 0.18f, 6.0f, SURFACE_METAL);
        mb.Finish(MODEL_STREET_LAMP);
    }

    /* 11. True Sloped Multi-Part PS2-Era GTA:SA Vehicles (Windshield, Hood, Bumpers, 8-Sided Alloy Wheels!) */
    auto buildPs2Car = [](uint16_t modelId, bool isSports, bool isSupercar, bool isPolice) {
        MeshBuilder mb; mb.Begin();
        uint16_t mPaint  = mb.AddMaterial(TEX_CAR_BODY,  {255, 255, 255, 255}); /* mat 0: tintable glossy env-map! */
        uint16_t mGlass  = mb.AddMaterial(TEX_CAR_GLASS, {245, 250, 255, 255}); /* reflective tinted glass */
        uint16_t mChrome = mb.AddMaterial(TEX_CAR_BODY,  {215, 220, 228, 255}); /* chrome bumpers & grille */
        uint16_t mWhite  = mb.AddMaterial(TEX_CAR_BODY,  {242, 244, 248, 255}); /* LAPD white doors/roof */
        uint16_t mTire   = mb.AddMaterial(TEX_COUNT,     { 28,  30,  34, 255});
        uint16_t mRim    = mb.AddMaterial(TEX_COUNT,     {192, 198, 208, 255});
        uint16_t mHead   = mb.AddMaterial(TEX_COUNT,     {255, 250, 205, 255}, 1);
        uint16_t mTail   = mb.AddMaterial(TEX_COUNT,     {248,  34,  28, 255}, 1);
        uint16_t mAmber  = mb.AddMaterial(TEX_COUNT,     {255, 168,  32, 255}, 1);
        uint16_t mPlate  = mb.AddMaterial(TEX_COUNT,     {235, 232, 212, 255});

        float hw = isSupercar ? 0.98f : 0.94f;
        float hl = isSupercar ? 2.26f : 2.38f;
        float bodyH = isSupercar ? 0.56f : (isSports ? 0.64f : 0.70f);
        float roofH = isSupercar ? 1.02f : (isSports ? 1.12f : 1.26f);

        /* Tapered Lower Chassis (wider at beltline, slightly tucked at rocker sills like real cars!) */
        mb.AddSlopedPrism(-hw+0.04f, -hl, hw-0.04f, hl, 0.04f,
                          -hw, -hl+0.06f, hw, hl-0.08f, bodyH,
                          mPaint, mPaint, isPolice ? mWhite : mPaint, mPaint);

        /* Sloped Wedge Hood (+Y) for sporty silhouette */
        if (isSupercar || isSports) {
            mb.AddSlopedPrism(-hw+0.08f, 0.55f, hw-0.08f, hl-0.08f, bodyH,
                              -hw+0.16f, 0.65f, hw-0.16f, hl-0.35f, bodyH + 0.08f,
                              mPaint, mPaint, mPaint, mPaint);
        }

        /* Authentic Angled Cabin Greenhouse (40-deg front windshield, angled rear glass, narrow roof!) */
        float cabFrontBase = isSupercar ?  0.72f :  0.88f;
        float cabRearBase  = isSupercar ? -1.35f : -1.42f;
        float cabFrontTop  = isSupercar ?  0.18f :  0.34f;
        float cabRearTop   = isSupercar ? -0.78f : -0.92f;
        float roofW        = hw - 0.24f;
        mb.AddSlopedPrism(-(hw-0.08f), cabRearBase,  (hw-0.08f), cabFrontBase, bodyH,
                          -roofW,      cabRearTop,    roofW,     cabFrontTop,  roofH,
                          mGlass, mGlass, mGlass, isPolice ? mWhite : mPaint);

        /* Chrome Front & Rear Bumpers + Radiator Grille + License Plate */
        mb.AddBox(-hw-0.02f,  hl-0.06f, 0.06f, hw+0.02f,  hl+0.07f, 0.24f, mChrome, mChrome, 1.0f);
        mb.AddBox(-hw-0.02f, -hl-0.07f, 0.06f, hw+0.02f, -hl+0.06f, 0.25f, mChrome, mChrome, 1.0f);
        mb.AddBox(-0.42f,     hl-0.04f, 0.28f, 0.42f,     hl+0.03f, 0.48f, mChrome, mChrome, 1.0f);
        mb.AddQuad({-0.22f,-hl-0.02f,0.32f}, {0.22f,-hl-0.02f,0.32f}, {0.22f,-hl-0.02f,0.46f}, {-0.22f,-hl-0.02f,0.46f}, {0,-1,0}, 1,1, mPlate);

        /* Twin Headlights (+Y) & Taillights + Amber Indicators (-Y) */
        mb.AddBox(-hw+0.08f,  hl-0.05f, 0.30f, -hw+0.44f,  hl+0.03f, 0.50f, mHead, mHead, 1.0f);
        mb.AddBox( hw-0.44f,  hl-0.05f, 0.30f,  hw-0.08f,  hl+0.03f, 0.50f, mHead, mHead, 1.0f);
        mb.AddBox(-hw+0.08f, -hl-0.03f, 0.34f, -hw+0.46f, -hl+0.04f, 0.52f, mTail, mTail, 1.0f);
        mb.AddBox( hw-0.46f, -hl-0.03f, 0.34f,  hw-0.08f, -hl+0.04f, 0.52f, mTail, mTail, 1.0f);
        mb.AddBox(-hw+0.46f, -hl-0.03f, 0.34f, -hw+0.58f, -hl+0.04f, 0.50f, mAmber, mAmber, 1.0f);
        mb.AddBox( hw-0.58f, -hl-0.03f, 0.34f,  hw-0.46f, -hl+0.04f, 0.50f, mAmber, mAmber, 1.0f);

        /* Rear Wing Spoiler (Sabre / Infernus) or LAPD Lightbar */
        if (isSports || isSupercar) {
            float wingH = isSupercar ? (bodyH + 0.30f) : (bodyH + 0.16f);
            mb.AddBox(-hw+0.06f, -hl+0.12f, bodyH, -hw+0.16f, -hl+0.30f, wingH, mPaint, mPaint, 1.0f);
            mb.AddBox( hw-0.16f, -hl+0.12f, bodyH,  hw-0.06f, -hl+0.30f, wingH, mPaint, mPaint, 1.0f);
            mb.AddBox(-hw,       -hl+0.05f, wingH,  hw,       -hl+0.34f, wingH+0.08f, mPaint, mPaint, 1.0f);
        } else if (isPolice) {
            uint16_t mBlue = mb.AddMaterial(TEX_COUNT, {42, 128, 255, 255}, 1);
            mb.AddBox(-0.58f, -0.26f, roofH, -0.05f, 0.04f, roofH + 0.16f, mTail, mTail, 1.0f);
            mb.AddBox( 0.05f, -0.26f, roofH,  0.58f, 0.04f, roofH + 0.16f, mBlue, mBlue, 1.0f);
        }

        /* 4 Authentic 8-Sided Cylindrical Wheels with Silver Alloy Rims! */
        const float wR = isSupercar ? 0.34f : 0.36f;
        mb.AddWheel(-hw + 0.02f,  1.38f, -0.10f, 0.13f, wR, mTire, mRim);
        mb.AddWheel( hw - 0.02f,  1.38f, -0.10f, 0.13f, wR, mTire, mRim);
        mb.AddWheel(-hw + 0.02f, -1.36f, -0.10f, 0.13f, wR, mTire, mRim);
        mb.AddWheel( hw - 0.02f, -1.36f, -0.10f, 0.13f, wR, mTire, mRim);

        mb.AddColBox(-hw, -hl, -0.45f, hw, hl, roofH, SURFACE_METAL);
        mb.Finish(modelId);
    };

    buildPs2Car(MODEL_CAR_SEDAN,    false, false, false); /* Sweet's Greenwood */
    buildPs2Car(MODEL_CAR_SPORTS,   true,  false, false); /* Red Sabre Muscle */
    buildPs2Car(MODEL_CAR_INFERNUS, true,  true,  false); /* Gold Infernus Supercar */
    buildPs2Car(MODEL_CAR_COPCARLA, false, false, true);  /* LAPD Black & White Cruiser */

    /* 12. Sculpted Multi-Part GTA:SA Characters (CJ & Grove Street Homies) */
    auto buildPed = [](uint16_t modelId, RwRGBA skinCol, RwRGBA pantsCol, RwRGBA shoeCol) {
        MeshBuilder mb; mb.Begin();
        uint16_t mShirt = mb.AddMaterial(TEX_COUNT, {255, 255, 255, 255}); /* mat 0: tintable! */
        uint16_t mSkin  = mb.AddMaterial(TEX_COUNT, skinCol);
        uint16_t mPants = mb.AddMaterial(TEX_COUNT, pantsCol);
        uint16_t mShoe  = mb.AddMaterial(TEX_COUNT, shoeCol);
        uint16_t mHair  = mb.AddMaterial(TEX_COUNT, {26, 22, 20, 255});
        /* Sneakers + Tapered Jeans Legs */
        mb.AddBox(-0.21f,-0.12f,-0.95f, -0.05f, 0.16f,-0.80f, mShoe,  mShoe,  1.0f);
        mb.AddBox( 0.05f,-0.12f,-0.95f,  0.21f, 0.16f,-0.80f, mShoe,  mShoe,  1.0f);
        mb.AddSlopedPrism(-0.19f,-0.10f,-0.05f,0.10f,-0.80f, -0.22f,-0.13f,-0.02f,0.13f,-0.06f, mPants,mPants,mPants,mPants);
        mb.AddSlopedPrism( 0.05f,-0.10f, 0.19f,0.10f,-0.80f,  0.02f,-0.13f, 0.22f,0.13f,-0.06f, mPants,mPants,mPants,mPants);
        /* Athletic V-Tapered Torso (waist -> broad shoulders!) */
        mb.AddSlopedPrism(-0.21f,-0.13f, 0.21f,0.13f,-0.06f, -0.27f,-0.15f, 0.27f,0.15f, 0.56f, mShirt,mShirt,mShirt,mShirt);
        /* Tapered Muscular Arms */
        mb.AddSlopedPrism(-0.37f,-0.07f,-0.26f,0.07f, 0.02f, -0.39f,-0.10f,-0.27f,0.10f, 0.53f, mSkin,mSkin,mSkin,mShirt);
        mb.AddSlopedPrism( 0.26f,-0.07f, 0.37f,0.07f, 0.02f,  0.27f,-0.10f, 0.39f,0.10f, 0.53f, mSkin,mSkin,mSkin,mShirt);
        /* Neck + Sculpted Head + Buzzcut */
        mb.AddBox(-0.07f,-0.07f, 0.56f,  0.07f, 0.07f, 0.64f, mSkin, mSkin, 1.0f);
        mb.AddSlopedPrism(-0.13f,-0.13f, 0.13f,0.14f, 0.64f, -0.14f,-0.14f, 0.14f,0.14f, 0.87f, mSkin,mSkin,mSkin,mHair);
        mb.AddSlopedPrism(-0.14f,-0.14f, 0.14f,0.14f, 0.85f, -0.11f,-0.11f, 0.11f,0.11f, 0.94f, mHair,mHair,mHair,mHair);
        mb.AddColBox(-0.35f,-0.35f,-0.95f, 0.35f,0.35f,0.95f, SURFACE_DEFAULT);
        mb.Finish(modelId);
    };

    buildPed(MODEL_PED_CJ,   {126, 80, 52, 255}, {56, 78, 122, 255}, {235, 235, 235, 255}); /* CJ white sneakers! */
    buildPed(MODEL_PED_FAM1, {112, 72, 48, 255}, {58, 56,  54, 255}, { 45,  45,  48, 255}); /* Grove St Homie */
}

} // anonymous namespace

void CModelInfo::Initialise() {
    s_vCursor = s_tCursor = s_mCursor = s_cCursor = 0;
    s_modelCount = 0;
    generateTextures();
    buildModels();
    uart_puts("[MODELS] Loaded verts="); uart_put_u32(s_vCursor);
    uart_putc('/'); uart_put_u32(MAX_POOL_VERTS);
    uart_puts(" tris="); uart_put_u32(s_tCursor);
    uart_putc('/'); uart_put_u32(MAX_POOL_TRIS);
    uart_puts(" mats="); uart_put_u32(s_mCursor);
    uart_putc('/'); uart_put_u32(MAX_POOL_MATS);
    uart_puts("\n");
}

const CBaseModelInfo* CModelInfo::GetModelInfo(uint16_t modelId) {
    /* Prefer real GTA:SA .DFF/.TXD streamed from SDMMC1 into 64 MB FMC SDRAM when mounted! */
    if (const CBaseModelInfo* streamed = CStreaming::GetStreamedModelInfo(modelId)) {
        return streamed;
    }
    for (uint16_t i = 0; i < s_modelCount; ++i) {
        if (s_models[i].modelId == modelId) return &s_models[i];
    }
    return nullptr;
}

RwTexture* CModelInfo::GetTexture(eTexId id) {
    return (id < TEX_COUNT) ? &s_textures[id] : nullptr;
}

uint32_t CModelInfo::GetStreamingMemoryUsedBytes() {
    uint32_t texBytes  = TEX_COUNT * TEX_SIZE * TEX_SIZE * sizeof(uint16_t);
    uint32_t geomBytes = s_vCursor * (sizeof(RwV3d) * 2 + sizeof(RwV2d) + sizeof(RwRGBA)) +
                         s_tCursor * sizeof(RpTriangle) +
                         s_mCursor * sizeof(RpMaterial) +
                         s_cCursor * sizeof(CColBox);
    return texBytes + geomBytes;
}

uint16_t CModelInfo::GetLoadedModelCount() { return s_modelCount; }
