/* ============================================================================
 * Genuine Binary RenderWare 3.6 (.dff / .txd) & GTA:SA (.col) Stream Parsers
 * ============================================================================ */
#include "rw_stream.h"
#include <string.h>

namespace rw {

static inline uint16_t rd16(const uint8_t* p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool ReadChunkHeader(const uint8_t* data, size_t size, size_t offset, RwChunkHeader& out) {
    if (!data || offset + 12 > size) return false;
    out.type    = rd32(data + offset + 0);
    out.length  = rd32(data + offset + 4);
    out.version = rd32(data + offset + 8);
    return (offset + 12 + out.length <= size);
}

bool ParseDffClumpInfo(const uint8_t* data, size_t size, RwDffHeaderInfo& out) {
    out = {};
    RwChunkHeader root{};
    if (!ReadChunkHeader(data, size, 0, root) || root.type != rwID_CLUMP) {
        return false;
    }
    out.rwVersion = root.version;
    size_t pos = 12;
    size_t end = 12 + root.length;

    while (pos + 12 <= end) {
        RwChunkHeader ch{};
        if (!ReadChunkHeader(data, size, pos, ch)) break;
        size_t body = pos + 12;

        if (ch.type == rwID_STRUCT && ch.length >= 12) {
            out.numAtomics = rd32(data + body);
        } else if (ch.type == rwID_GEOMETRYLIST) {
            size_t gpos = body;
            size_t gend = body + ch.length;
            while (gpos + 12 <= gend) {
                RwChunkHeader gch{};
                if (!ReadChunkHeader(data, size, gpos, gch)) break;
                if (gch.type == rwID_GEOMETRY) {
                    out.numGeometries++;
                    RwChunkHeader gs{};
                    if (ReadChunkHeader(data, size, gpos + 12, gs) && gs.type == rwID_STRUCT && gs.length >= 16) {
                        const uint8_t* p = data + gpos + 24;
                        /* flags = rd32(p), numTris = rd32(p+4), numVerts = rd32(p+8) */
                        out.totalTriangles += rd32(p + 4);
                        out.totalVertices  += rd32(p + 8);
                    }
                }
                gpos += 12 + gch.length;
            }
        }
        pos += 12 + ch.length;
    }
    out.valid = (out.numGeometries > 0 || out.numAtomics > 0);
    return out.valid;
}

bool ParseColArchiveInfo(const uint8_t* data, size_t size, RwColHeaderInfo& out) {
    out = {};
    if (!data || size < 112) return false;
    uint32_t fourcc = rd32(data);
    /* 'COLL'=0x4C4C4F43, 'COL2'=0x324C4F43, 'COL3'=0x334C4F43 */
    if (fourcc != 0x4C4C4F43u && fourcc != 0x324C4F43u && fourcc != 0x334C4F43u) {
        return false;
    }
    out.fourCC = fourcc;
    memcpy(out.modelName, data + 8, 22);
    out.modelName[21] = '\0';
    out.modelId = rd16(data + 30);

    if (fourcc == 0x324C4F43u || fourcc == 0x334C4F43u) {
        /* COL2 / COL3 compact header (GTA:SA format) at offset 72 (after 40-byte bounding volume) */
        out.numSpheres  = rd16(data + 72);
        out.numBoxes    = rd16(data + 74);
        out.numFaces    = rd16(data + 76);
        out.numVertices = 0; /* Derived from face indices in COL2/COL3 */
    } else {
        out.numSpheres = (uint16_t)rd32(data + 72);
    }
    out.valid = true;
    return true;
}

} // namespace rw
