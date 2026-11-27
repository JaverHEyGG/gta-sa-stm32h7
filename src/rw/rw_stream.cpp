/* ============================================================================
 * Complete Binary GTA:SA 1.0 US Asset Loaders (.IMG VER2 / .DFF / .TXD / .COL)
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

static inline float rdF32(const uint8_t* p) {
    float v = 0.0f;
    memcpy(&v, p, 4);
    return v;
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
    if (!ReadChunkHeader(data, size, 0, root) || root.type != rwID_CLUMP) return false;
    out.rwVersion = root.version;
    size_t pos = 12, end = 12 + root.length;

    while (pos + 12 <= end) {
        RwChunkHeader ch{};
        if (!ReadChunkHeader(data, size, pos, ch)) break;
        size_t body = pos + 12;
        if (ch.type == rwID_STRUCT && ch.length >= 12) {
            out.numAtomics = rd32(data + body);
        } else if (ch.type == rwID_GEOMETRYLIST) {
            size_t gpos = body, gend = body + ch.length;
            while (gpos + 12 <= gend) {
                RwChunkHeader gch{};
                if (!ReadChunkHeader(data, size, gpos, gch)) break;
                if (gch.type == rwID_GEOMETRY) {
                    out.numGeometries++;
                    RwChunkHeader gs{};
                    if (ReadChunkHeader(data, size, gpos + 12, gs) && gs.type == rwID_STRUCT && gs.length >= 16) {
                        const uint8_t* p = data + gpos + 24;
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

/* Genuine RenderWare 3.6 Binary .DFF Geometry Decoder (rpGEOMETRY flags spec!) */
bool LoadDffFirstGeometry(const uint8_t* dffData, size_t dffSize,
                          RwV3d* outVerts, RwV3d* outNorms, RwV2d* outUvs, RwRGBA* outPrelit,
                          uint16_t maxVerts,
                          RpTriangle* outTris, uint16_t maxTris,
                          RpGeometry& outGeom) {
    outGeom = {};
    RwChunkHeader root{};
    if (!ReadChunkHeader(dffData, dffSize, 0, root) || root.type != rwID_CLUMP) return false;

    size_t pos = 12, end = 12 + root.length;
    while (pos + 12 <= end) {
        RwChunkHeader ch{};
        if (!ReadChunkHeader(dffData, dffSize, pos, ch)) break;
        if (ch.type == rwID_GEOMETRYLIST) {
            size_t gpos = pos + 12, gend = gpos + ch.length;
            while (gpos + 12 <= gend) {
                RwChunkHeader gch{};
                if (!ReadChunkHeader(dffData, dffSize, gpos, gch)) break;
                if (gch.type == rwID_GEOMETRY) {
                    RwChunkHeader gs{};
                    if (!ReadChunkHeader(dffData, dffSize, gpos + 12, gs) || gs.type != rwID_STRUCT || gs.length < 16)
                        return false;

                    const uint8_t* p = dffData + gpos + 24;
                    const uint8_t* pEnd = p + gs.length;
                    uint32_t flags    = rd32(p + 0);
                    uint32_t numTris  = rd32(p + 4);
                    uint32_t numVerts = rd32(p + 8);
                    p += 16; /* skip numMorphTargets */

                    if (numVerts > maxVerts || numTris > maxTris) return false;

                    /* rpGEOMETRYPRELIT (0x08) */
                    if (flags & 0x08u) {
                        if (p + numVerts * 4 > pEnd) return false;
                        for (uint32_t i = 0; i < numVerts; ++i) {
                            outPrelit[i] = {p[0], p[1], p[2], p[3]};
                            p += 4;
                        }
                    } else {
                        for (uint32_t i = 0; i < numVerts; ++i) outPrelit[i] = {255, 255, 255, 255};
                    }

                    /* rpGEOMETRYTEXTURED (0x04) / TEXTURED2 (0x80) */
                    uint32_t texSets = (flags >> 16) & 0xFFu;
                    if (texSets == 0 && (flags & 0x04u)) texSets = 1;
                    if (texSets > 0) {
                        if (p + numVerts * 8 * texSets > pEnd) return false;
                        for (uint32_t i = 0; i < numVerts; ++i) {
                            outUvs[i].x = rdF32(p + 0);
                            outUvs[i].y = rdF32(p + 4);
                            p += 8;
                        }
                        p += (texSets - 1) * numVerts * 8;
                    }

                    /* RenderWare RpTriangle layout: vert2, vert1, matId, vert3 (4x uint16) */
                    if (p + numTris * 8 > pEnd) return false;
                    for (uint32_t t = 0; t < numTris; ++t) {
                        outTris[t].vertIndex[1] = rd16(p + 0);
                        outTris[t].vertIndex[0] = rd16(p + 2);
                        outTris[t].matIndex     = rd16(p + 4);
                        outTris[t].vertIndex[2] = rd16(p + 6);
                        p += 8;
                    }

                    /* MorphTarget 0: boundingSphere (16B) + hasVerts (4B) + hasNorms (4B) */
                    if (p + 24 > pEnd) return false;
                    outGeom.boundingSphere.center.x = rdF32(p + 0);
                    outGeom.boundingSphere.center.y = rdF32(p + 4);
                    outGeom.boundingSphere.center.z = rdF32(p + 8);
                    outGeom.boundingSphere.radius   = rdF32(p + 12);
                    uint32_t hasVerts = rd32(p + 16);
                    uint32_t hasNorms = rd32(p + 20);
                    p += 24;

                    if (hasVerts) {
                        if (p + numVerts * 12 > pEnd) return false;
                        for (uint32_t i = 0; i < numVerts; ++i) {
                            outVerts[i] = {rdF32(p + 0), rdF32(p + 4), rdF32(p + 8)};
                            p += 12;
                        }
                    }
                    if (hasNorms) {
                        if (p + numVerts * 12 > pEnd) return false;
                        for (uint32_t i = 0; i < numVerts; ++i) {
                            outNorms[i] = {rdF32(p + 0), rdF32(p + 4), rdF32(p + 8)};
                            p += 12;
                        }
                    } else {
                        for (uint32_t i = 0; i < numVerts; ++i) outNorms[i] = {0.0f, 0.0f, 1.0f};
                    }

                    outGeom.vertices     = outVerts;
                    outGeom.normals      = outNorms;
                    outGeom.texCoords    = outUvs;
                    outGeom.preLitLum    = outPrelit;
                    outGeom.triangles    = outTris;
                    outGeom.numVertices  = (uint16_t)numVerts;
                    outGeom.numTriangles = (uint16_t)numTris;
                    return true;
                }
                gpos += 12 + gch.length;
            }
        }
        pos += 12 + ch.length;
    }
    return false;
}

/* Native ARM Cortex-M7 DXT1 (BC1) -> RGB565 Decoder for GTA:SA .TXD Textures */
void DecodeDxt1ToRGB565(const uint8_t* dxt1Data, uint16_t width, uint16_t height, uint16_t* outRGB565) {
    uint16_t blocksX = width / 4;
    uint16_t blocksY = height / 4;
    const uint8_t* src = dxt1Data;

    for (uint16_t by = 0; by < blocksY; ++by) {
        for (uint16_t bx = 0; bx < blocksX; ++bx) {
            uint16_t c0 = rd16(src + 0);
            uint16_t c1 = rd16(src + 2);
            uint32_t bits = rd32(src + 4);
            src += 8;

            uint32_t r0 = (c0 >> 11) & 31u, g0 = (c0 >> 5) & 63u, b0 = c0 & 31u;
            uint32_t r1 = (c1 >> 11) & 31u, g1 = (c1 >> 5) & 63u, b1 = c1 & 31u;
            uint16_t pal[4];
            pal[0] = c0;
            pal[1] = c1;
            if (c0 > c1) {
                pal[2] = (uint16_t)((((2*r0 + r1)/3) << 11) | (((2*g0 + g1)/3) << 5) | ((2*b0 + b1)/3));
                pal[3] = (uint16_t)((((r0 + 2*r1)/3) << 11) | (((g0 + 2*g1)/3) << 5) | ((b0 + 2*b1)/3));
            } else {
                pal[2] = (uint16_t)((((r0 + r1)>>1) << 11) | (((g0 + g1)>>1) << 5) | ((b0 + b1)>>1));
                pal[3] = 0xF81Fu; /* 1-bit cutout transparency -> COLORKEY_TRANSPARENT */
            }

            for (uint16_t py = 0; py < 4; ++py) {
                uint16_t* dstRow = outRGB565 + (by * 4 + py) * width + bx * 4;
                for (uint16_t px = 0; px < 4; ++px) {
                    dstRow[px] = pal[bits & 3u];
                    bits >>= 2;
                }
            }
        }
    }
}

static int ciStrCmp(const char* a, const char* b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

bool FindInImgV2(const uint8_t* imgData, size_t imgSize, const char* fileName,
                 uint32_t& outByteOffset, uint32_t& outByteSize) {
    if (!imgData || imgSize < 8) return false;
    /* Magic "VER2" = 0x32524556 */
    if (rd32(imgData) != 0x32524556u) return false;
    uint32_t numEntries = rd32(imgData + 4);
    if (8u + (size_t)numEntries * 32u > imgSize) return false;

    for (uint32_t i = 0; i < numEntries; ++i) {
        const uint8_t* ent = imgData + 8u + i * 32u;
        char nameBuf[25];
        memcpy(nameBuf, ent + 8, 24);
        nameBuf[24] = '\0';
        if (ciStrCmp(nameBuf, fileName) == 0) {
            uint32_t offSec  = rd32(ent + 0);
            uint16_t sizeSec = rd16(ent + 4);
            if (sizeSec == 0) sizeSec = rd16(ent + 6);
            outByteOffset = offSec * 2048u;
            outByteSize   = (uint32_t)sizeSec * 2048u;
            return true;
        }
    }
    return false;
}

bool ParseColArchiveInfo(const uint8_t* data, size_t size, RwColHeaderInfo& out) {
    out = {};
    if (!data || size < 112) return false;
    uint32_t fourcc = rd32(data);
    if (fourcc != 0x4C4C4F43u && fourcc != 0x324C4F43u && fourcc != 0x334C4F43u) return false;
    out.fourCC = fourcc;
    memcpy(out.modelName, data + 8, 22);
    out.modelName[21] = '\0';
    out.modelId = rd16(data + 30);
    if (fourcc == 0x324C4F43u || fourcc == 0x334C4F43u) {
        out.numSpheres = rd16(data + 72);
        out.numBoxes   = rd16(data + 74);
        out.numFaces   = rd16(data + 76);
    } else {
        out.numSpheres = (uint16_t)rd32(data + 72);
    }
    out.valid = true;
    return true;
}

} // namespace rw
