#pragma once
/* ============================================================================
 * Complete Binary GTA:SA 1.0 US Asset Loaders:
 *  - gta3.img VER2 Archive Directory Lookup
 *  - RenderWare 3.6 Binary .DFF Clump/Geometry Full Mesh Loader (verts/tris/UVs)
 *  - RenderWare 3.6 Binary .TXD Raster Decoder (RGBA32/BGRA32/DXT1 -> RGB565)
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

bool ReadChunkHeader(const uint8_t* data, size_t size, size_t offset, RwChunkHeader& out);
bool ParseDffClumpInfo(const uint8_t* data, size_t size, RwDffHeaderInfo& out);

/* Full RenderWare 3.6 Binary .DFF Geometry Loader into caller-supplied SRAM buffers */
bool LoadDffFirstGeometry(const uint8_t* dffData, size_t dffSize,
                          RwV3d* outVerts, RwV3d* outNorms, RwV2d* outUvs, RwRGBA* outPrelit,
                          uint16_t maxVerts,
                          RpTriangle* outTris, uint16_t maxTris,
                          RpGeometry& outGeom);

/* Decode a DXT1 4x4 compressed block or RGBA32 stream from a GTA:SA .TXD into RGB565 */
void DecodeDxt1ToRGB565(const uint8_t* dxt1Data, uint16_t width, uint16_t height, uint16_t* outRGB565);

/* Lookup an asset inside a GTA:SA gta3.img VER2 archive image */
bool FindInImgV2(const uint8_t* imgData, size_t imgSize, const char* fileName,
                 uint32_t& outByteOffset, uint32_t& outByteSize);

bool ParseColArchiveInfo(const uint8_t* data, size_t size, RwColHeaderInfo& out);

} // namespace rw
