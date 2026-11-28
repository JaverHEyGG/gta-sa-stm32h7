#pragma once
/* ============================================================================
 * Complete Binary GTA:SA 1.0 US Asset Loaders:
 *  - gta3.img VER2 Archive Directory Lookup
 *  - RenderWare 3.6 Binary .DFF Clump/Geometry + Multi-Material Texture Binding
 *  - RenderWare 3.6 Binary .TXD Dictionary Decoder (DXT1/DXT3/PAL8/BGRA32 -> RGB565)
 *  - GTA:SA Binary .COL (COLL/COL2/COL3) Parser
 * ============================================================================ */
#include "rwcore.h"

namespace rw {

struct RwChunkHeader {
    uint32_t type;
    uint32_t length;
    uint32_t version;
};

struct RwDffHeaderInfo {
    uint32_t rwVersion;
    uint32_t numAtomics;
    uint32_t numGeometries;
    uint32_t totalVertices;
    uint32_t totalTriangles;
    bool     valid;
};

struct RwColHeaderInfo {
    uint32_t fourCC;
    char     modelName[22];
    uint16_t modelId;
    uint16_t numSpheres;
    uint16_t numBoxes;
    uint16_t numVertices;
    uint16_t numFaces;
    bool     valid;
};

/* Authentic GTA:SA gta3.img VER2 directory entry (32 bytes, sector = 2048 B) */
struct ImgV2Entry {
    uint32_t offsetSectors;
    uint16_t streamingSizeSectors;
    uint16_t sizeSectors;
    char     name[24];
};

/* Callback to resolve a material texture name from loaded .TXD dictionary */
typedef RwTexture* (*TextureLookupFn)(const char* texName, void* userCtx);

bool ReadChunkHeader(const uint8_t* data, size_t size, size_t offset, RwChunkHeader& out);
bool ParseDffClumpInfo(const uint8_t* data, size_t size, RwDffHeaderInfo& out);

/* Full RenderWare 3.6 Binary .DFF Geometry + MaterialList + Texture Name Binding Loader */
bool LoadDffFirstGeometry(const uint8_t* dffData, size_t dffSize,
                          RwV3d* outVerts, RwV3d* outNorms, RwV2d* outUvs, RwRGBA* outPrelit,
                          uint16_t maxVerts,
                          RpTriangle* outTris, uint16_t maxTris,
                          RpMaterial* outMats, uint16_t maxMats,
                          TextureLookupFn texLookup, void* texCtx,
                          RpGeometry& outGeom,
                          RwV3d* outBBoxMin = nullptr, RwV3d* outBBoxMax = nullptr);

/* Decode DXT1 / DXT3 / RGBA32 / BGRA32 / PAL8 raster streams into RGB565 */
void DecodeDxt1ToRGB565(const uint8_t* dxt1Data, uint16_t width, uint16_t height, uint16_t* outRGB565);
void DecodeDxt3ToRGB565(const uint8_t* dxt3Data, uint16_t width, uint16_t height, uint16_t* outRGB565);

/* Full RenderWare 3.6 Binary .TXD Dictionary Loader (supports DXT1, DXT3, PAL8, BGRA32/RGBA32) */
uint32_t LoadTxdDictionary(const uint8_t* txdData, size_t txdSize,
                           uint16_t* pixelPool, uint32_t pixelPoolCapacity, uint32_t& pixelPoolCursor,
                           RwRaster* rasterPool, RwTexture* texPool,
                           uint32_t maxTextures, uint32_t& texCursor);

/* Lookup an asset inside an in-memory GTA:SA gta3.img VER2 archive image */
bool FindInImgV2(const uint8_t* imgData, size_t imgSize, const char* fileName,
                 uint32_t& outByteOffset, uint32_t& outByteSize);

bool ParseColArchiveInfo(const uint8_t* data, size_t size, RwColHeaderInfo& out);

} // namespace rw
