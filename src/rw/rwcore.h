#pragma once
/* ============================================================================
 * Standalone RenderWare 3.6 Core & World API for STM32H743 (ARM Cortex-M7)
 * Replaces closed-source gta_sa.exe RenderWare 3.6 + Direct3D 9 backend
 * while keeping GTA:SA 1.0 US data structures & conventions intact.
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>

/* RenderWare 3.6 primitive types */
typedef int8_t   RwInt8;
typedef uint8_t  RwUInt8;
typedef int16_t  RwInt16;
typedef uint16_t RwUInt16;
typedef int32_t  RwInt32;
typedef uint32_t RwUInt32;
typedef float    RwReal;
typedef int32_t  RwBool;
typedef char     RwChar;

/* RenderWare binary stream chunk IDs (GTA:SA 3.6.0.3 / 0x1803FFFF) */
enum RwCorePluginID : RwUInt32 {
    rwID_NAOBJECT      = 0x00,
    rwID_STRUCT        = 0x01,
    rwID_STRING        = 0x02,
    rwID_EXTENSION     = 0x03,
    rwID_CAMERA        = 0x05,
    rwID_TEXTURE       = 0x06,
    rwID_MATERIAL      = 0x07,
    rwID_MATLIST       = 0x08,
    rwID_WORLD         = 0x0B,
    rwID_MATRIX        = 0x0D,
    rwID_FRAMELIST     = 0x0E,
    rwID_GEOMETRY      = 0x0F,
    rwID_CLUMP         = 0x10,
    rwID_LIGHT         = 0x12,
    rwID_ATOMIC        = 0x14,
    rwID_TEXTURENATIVE = 0x15,
    rwID_TEXDICTIONARY = 0x16,
    rwID_GEOMETRYLIST  = 0x1A,
};

struct RwV2d {
    RwReal x;
    RwReal y;
};

struct RwV3d {
    RwReal x;
    RwReal y;
    RwReal z;
};

struct RwRGBA {
    RwUInt8 red;
    RwUInt8 green;
    RwUInt8 blue;
    RwUInt8 alpha;
};

struct RwRGBAReal {
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal alpha;
};

struct RwSphere {
    RwV3d  center;
    RwReal radius;
};

struct RwBBox {
    RwV3d sup;
    RwV3d inf;
};

struct RwMatrix {
    RwV3d    right;
    RwUInt32 flags;
    RwV3d    up;     /* GTA:SA CMatrix::m_forward */
    RwUInt32 pad1;
    RwV3d    at;     /* GTA:SA CMatrix::m_up */
    RwUInt32 pad2;
    RwV3d    pos;
    RwUInt32 pad3;
};

/* RGB565 helpers (native STM32H7 LTDC pixel format) */
static inline uint16_t rwRGB565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8u) << 8) |
                      ((uint16_t)(g & 0xFCu) << 3) |
                      ((uint16_t)(b >> 3)));
}

static inline uint16_t rwRGBAto565(const RwRGBA& c) {
    return rwRGB565(c.red, c.green, c.blue);
}

struct RwRaster {
    uint16_t* pixels;     /* RGB565 pixel data (AXI SRAM, SDRAM or Flash) */
    uint16_t  width;
    uint16_t  height;
    uint16_t  widthMask;  /* width - 1 for power-of-2 wrapping (supports up to 1024px) */
    uint16_t  heightMask;
    uint8_t   widthShift; /* log2(width) */
    uint8_t   flags;
};

struct RwTexture {
    RwRaster* raster;
    char      name[32];
    uint8_t   filterMode;
    uint8_t   addressingU;
    uint8_t   addressingV;
    uint8_t   refCount;
};

struct RpMaterial {
    RwTexture* texture;
    RwRGBA     color;
    RwReal     ambient;
    RwReal     diffuse;
    RwReal     specular;
    uint8_t    flags; /* bit 0: unlit / emissive, bit 1: double-sided */
};

struct RpTriangle {
    uint16_t vertIndex[3];
    uint16_t matIndex;
};

/* Compact RenderWare Geometry (supports both Flash static const and D2 SRAM dynamic DFFs) */
struct RpGeometry {
    const RwV3d*      vertices;
    const RwV3d*      normals;
    const RwV2d*      texCoords;
    const RwRGBA*     preLitLum;   /* GTA:SA day/night baked vertex colors */
    const RpTriangle* triangles;
    const RpMaterial* materials;
    uint16_t          numVertices;
    uint16_t          numTriangles;
    uint16_t          numMaterials;
    uint16_t          flags;
    RwSphere          boundingSphere;
};

struct RwFrame {
    RwMatrix modelling;
    RwMatrix ltm;
    RwFrame* parent;
};

struct RpAtomic {
    RpGeometry* geometry;
    RwFrame*    frame;
    RwSphere    boundingSphere;
    uint8_t     flags;
    uint8_t     visible;
};

struct RpClump {
    RpAtomic* atomics[8];
    uint8_t   numAtomics;
    uint8_t   flags;
};

struct RwCamera {
    RwMatrix frame;        /* World-space camera transform (right, forward, up, pos) */
    RwMatrix viewMatrix;   /* Precomputed inverse transform (world -> view space) */
    RwReal   nearPlane;
    RwReal   farPlane;
    RwReal   fovDegrees;
    RwReal   projScaleX;
    RwReal   projScaleY;
    uint16_t width;
    uint16_t height;
};

struct RwRenderLighting {
    RwV3d   sunDirection;     /* Normalized world vector toward sun */
    RwRGBA  ambientColor;     /* TimeCycle static ambient */
    RwRGBA  sunColor;         /* TimeCycle directional light */
    RwRGBA  skyTopColor;      /* TimeCycle top sky */
    RwRGBA  skyBottomColor;   /* TimeCycle horizon / fog color */
    RwRGBA  sunCoreColor;
    RwRGBA  sunCoronaColor;
    RwReal  fogStart;
    RwReal  fogEnd;
    RwReal  directionalMult;
};

struct RwRenderStats {
    uint32_t submittedMeshes;
    uint32_t culledMeshes;
    uint32_t submittedTris;
    uint32_t clippedTris;
    uint32_t rasterizedTris;
    uint32_t pixelsDrawn;
    uint32_t renderCycles;
};
