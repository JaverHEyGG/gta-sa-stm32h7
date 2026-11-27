#pragma once
/* ============================================================================
 * Genuine Binary RenderWare 3.6 (.dff / .txd) & GTA:SA (.col) Stream Parsers
 * Parses real GTA:SA 1.0 US binary assets into STM32H743 D2 SRAM pools.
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
    uint32_t fourCC;      /* 'COLL', 'COL2', 'COL3' */
    char     modelName[22];
    uint16_t modelId;
    uint16_t numSpheres;
    uint16_t numBoxes;
    uint16_t numVertices;
    uint16_t numFaces;
    bool     valid;
};

/* Parse a RenderWare 3.6 binary chunk header from a memory buffer */
bool ReadChunkHeader(const uint8_t* data, size_t size, size_t offset, RwChunkHeader& out);

/* Inspect and decode a GTA:SA binary .dff Clump buffer */
bool ParseDffClumpInfo(const uint8_t* data, size_t size, RwDffHeaderInfo& out);

/* Inspect and decode a GTA:SA binary .col (COLL/COL2/COL3) buffer */
bool ParseColArchiveInfo(const uint8_t* data, size_t size, RwColHeaderInfo& out);

} // namespace rw
