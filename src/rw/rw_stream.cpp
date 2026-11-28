/* ============================================================================
 * Complete Binary GTA:SA 1.0 US Asset Loaders (.IMG VER2 / .DFF / .TXD / .COL)
 * Supports authentic GTA:SA PC/PS2 RenderWare 3.6.0.3 (0x1803FFFF) binary streams!
 * ============================================================================ */
#include "rw_stream.h"
#include <math.h>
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

static inline uint8_t log2Pow2(uint16_t v) {
    uint8_t s = 0;
    while (v > 1u) { v >>= 1; s++; }
    return s;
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

/* Parse rwID_MATLIST inside rwID_GEOMETRY to extract diffuse colors & texture names */
static uint16_t parseMaterialList(const uint8_t* data, size_t size, size_t matListBody, size_t matListLen,
                                  RpMaterial* outMats, uint16_t maxMats,
                                  TextureLookupFn texLookup, void* texCtx) {
    if (!outMats || maxMats == 0) return 0;
    size_t pos = matListBody;
    size_t end = matListBody + matListLen;
    uint16_t matCount = 0;

    while (pos + 12 <= end && matCount < maxMats) {
        RwChunkHeader mch{};
        if (!ReadChunkHeader(data, size, pos, mch)) break;
        if (mch.type == rwID_MATERIAL) {
            RpMaterial& mat = outMats[matCount++];
            mat = {};
            mat.color   = {255, 255, 255, 255};
            mat.ambient = 1.0f;
            mat.diffuse = 1.0f;

            size_t sub = pos + 12;
            size_t subEnd = sub + mch.length;
            while (sub + 12 <= subEnd) {
                RwChunkHeader sch{};
                if (!ReadChunkHeader(data, size, sub, sch)) break;
                size_t sb = sub + 12;
                if (sch.type == rwID_STRUCT && sch.length >= 28) {
                    /* RpMaterial struct: flags(4), color RGBA(4), unused(4), isTextured(4), ambient(4), specular(4), diffuse(4) */
                    mat.color.red   = data[sb + 4];
                    mat.color.green = data[sb + 5];
                    mat.color.blue  = data[sb + 6];
                    mat.color.alpha = data[sb + 7];
                    mat.ambient     = rdF32(data + sb + 16);
                    mat.specular    = rdF32(data + sb + 20);
                    mat.diffuse     = rdF32(data + sb + 24);
                } else if (sch.type == rwID_TEXTURE) {
                    /* First rwID_STRING inside rwID_TEXTURE is the GTA:SA texture name! */
                    size_t tpos = sb;
                    size_t tend = sb + sch.length;
                    while (tpos + 12 <= tend) {
                        RwChunkHeader tch{};
                        if (!ReadChunkHeader(data, size, tpos, tch)) break;
                        if (tch.type == rwID_STRING && tch.length > 0) {
                            char nameBuf[36]{};
                            size_t copyLen = (tch.length < 35) ? tch.length : 35;
                            memcpy(nameBuf, data + tpos + 12, copyLen);
                            nameBuf[copyLen] = '\0';
                            if (texLookup && nameBuf[0] != '\0') {
                                mat.texture = texLookup(nameBuf, texCtx);
                                if (mat.texture && mat.texture->raster && (mat.texture->raster->flags & 1u)) {
                                    mat.flags |= 4u; /* Enable alpha cutout if TXD had alpha */
                                }
                            }
                            break;
                        }
                        tpos += 12 + tch.length;
                    }
                }
                sub += 12 + sch.length;
            }
        }
        pos += 12 + mch.length;
    }
    return matCount;
}

/* Genuine RenderWare 3.6 Binary .DFF Geometry + MaterialList Decoder */
bool LoadDffFirstGeometry(const uint8_t* dffData, size_t dffSize,
                          RwV3d* outVerts, RwV3d* outNorms, RwV2d* outUvs, RwRGBA* outPrelit,
                          uint16_t maxVerts,
                          RpTriangle* outTris, uint16_t maxTris,
                          RpMaterial* outMats, uint16_t maxMats,
                          TextureLookupFn texLookup, void* texCtx,
                          RpGeometry& outGeom,
                          RwV3d* outBBoxMin, RwV3d* outBBoxMax) {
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
                    size_t geomBody = gpos + 12;
                    size_t geomEnd  = geomBody + gch.length;
                    RwChunkHeader gs{};
                    if (!ReadChunkHeader(dffData, dffSize, geomBody, gs) || gs.type != rwID_STRUCT || gs.length < 16)
                        return false;

                    const uint8_t* p = dffData + geomBody + 12;
                    const uint8_t* pEnd = p + gs.length;
                    uint32_t flags    = rd32(p + 0);
                    uint32_t numTris  = rd32(p + 4);
                    uint32_t numVerts = rd32(p + 8);
                    p += 16; /* skip numMorphTargets */

                    if (numVerts == 0 || numVerts > maxVerts || numTris > maxTris) return false;

                    /* rpGEOMETRYNATIVE (0x01000000) not supported as uncompressed verts */
                    if (flags & 0x01000000u) return false;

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
                    } else {
                        for (uint32_t i = 0; i < numVerts; ++i) outUvs[i] = {0.0f, 0.0f};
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

                    RwV3d bbMin{1e9f, 1e9f, 1e9f}, bbMax{-1e9f, -1e9f, -1e9f};
                    if (hasVerts) {
                        if (p + numVerts * 12 > pEnd) return false;
                        for (uint32_t i = 0; i < numVerts; ++i) {
                            RwV3d v{rdF32(p + 0), rdF32(p + 4), rdF32(p + 8)};
                            outVerts[i] = v;
                            if (v.x < bbMin.x) bbMin.x = v.x;
                            if (v.x > bbMax.x) bbMax.x = v.x;
                            if (v.y < bbMin.y) bbMin.y = v.y;
                            if (v.y > bbMax.y) bbMax.y = v.y;
                            if (v.z < bbMin.z) bbMin.z = v.z;
                            if (v.z > bbMax.z) bbMax.z = v.z;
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

                    /* Recompute bounding sphere if zero */
                    if (outGeom.boundingSphere.radius <= 0.01f && hasVerts) {
                        outGeom.boundingSphere.center = {
                            (bbMin.x + bbMax.x) * 0.5f,
                            (bbMin.y + bbMax.y) * 0.5f,
                            (bbMin.z + bbMax.z) * 0.5f
                        };
                        float dx = bbMax.x - bbMin.x, dy = bbMax.y - bbMin.y, dz = bbMax.z - bbMin.z;
                        outGeom.boundingSphere.radius = sqrtf(dx*dx + dy*dy + dz*dz) * 0.5f + 0.1f;
                    }
                    if (outBBoxMin) *outBBoxMin = bbMin;
                    if (outBBoxMax) *outBBoxMax = bbMax;

                    /* Scan sibling chunks inside rwID_GEOMETRY for rwID_MATLIST */
                    uint16_t matCount = 0;
                    size_t subPos = geomBody + 12 + gs.length;
                    while (subPos + 12 <= geomEnd) {
                        RwChunkHeader subCh{};
                        if (!ReadChunkHeader(dffData, dffSize, subPos, subCh)) break;
                        if (subCh.type == rwID_MATLIST) {
                            matCount = parseMaterialList(dffData, dffSize, subPos + 12, subCh.length,
                                                         outMats, maxMats, texLookup, texCtx);
                            break;
                        }
                        subPos += 12 + subCh.length;
                    }
                    if (matCount == 0 && outMats && maxMats > 0) {
                        outMats[0] = {nullptr, {255, 255, 255, 255}, 1.0f, 1.0f, 0.0f, 0};
                        matCount = 1;
                    }

                    outGeom.vertices     = outVerts;
                    outGeom.normals      = outNorms;
                    outGeom.texCoords    = outUvs;
                    outGeom.preLitLum    = outPrelit;
                    outGeom.triangles    = outTris;
                    outGeom.materials    = outMats;
                    outGeom.numVertices  = (uint16_t)numVerts;
                    outGeom.numTriangles = (uint16_t)numTris;
                    outGeom.numMaterials = matCount;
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

/* Native ARM Cortex-M7 DXT3 (BC2) -> RGB565 + Cutout Alpha Decoder */
void DecodeDxt3ToRGB565(const uint8_t* dxt3Data, uint16_t width, uint16_t height, uint16_t* outRGB565) {
    uint16_t blocksX = width / 4;
    uint16_t blocksY = height / 4;
    const uint8_t* src = dxt3Data;

    for (uint16_t by = 0; by < blocksY; ++by) {
        for (uint16_t bx = 0; bx < blocksX; ++bx) {
            /* 8 bytes explicit 4-bit alpha + 8 bytes DXT1 color block */
            const uint8_t* alphaPtr = src;
            uint16_t c0 = rd16(src + 8);
            uint16_t c1 = rd16(src + 10);
            uint32_t bits = rd32(src + 12);
            src += 16;

            uint32_t r0 = (c0 >> 11) & 31u, g0 = (c0 >> 5) & 63u, b0 = c0 & 31u;
            uint32_t r1 = (c1 >> 11) & 31u, g1 = (c1 >> 5) & 63u, b1 = c1 & 31u;
            uint16_t pal[4];
            pal[0] = c0;
            pal[1] = c1;
            pal[2] = (uint16_t)((((2*r0 + r1)/3) << 11) | (((2*g0 + g1)/3) << 5) | ((2*b0 + b1)/3));
            pal[3] = (uint16_t)((((r0 + 2*r1)/3) << 11) | (((g0 + 2*g1)/3) << 5) | ((b0 + 2*b1)/3));

            for (uint16_t py = 0; py < 4; ++py) {
                uint16_t aRow = rd16(alphaPtr + py * 2);
                uint16_t* dstRow = outRGB565 + (by * 4 + py) * width + bx * 4;
                for (uint16_t px = 0; px < 4; ++px) {
                    uint8_t a4 = (uint8_t)((aRow >> (px * 4)) & 0xFu);
                    uint16_t col = pal[bits & 3u];
                    dstRow[px] = (a4 < 6u) ? 0xF81Fu : col;
                    bits >>= 2;
                }
            }
        }
    }
}

/* Genuine RenderWare 3.6 Binary .TXD Dictionary Loader (GTA:SA PC D3D9 Native Format!) */
uint32_t LoadTxdDictionary(const uint8_t* txdData, size_t txdSize,
                           uint16_t* pixelPool, uint32_t pixelPoolCapacity, uint32_t& pixelPoolCursor,
                           RwRaster* rasterPool, RwTexture* texPool,
                           uint32_t maxTextures, uint32_t& texCursor) {
    if (!txdData || !pixelPool || !rasterPool || !texPool) return 0;
    RwChunkHeader root{};
    if (!ReadChunkHeader(txdData, txdSize, 0, root) || root.type != rwID_TEXDICTIONARY) return 0;

    uint32_t loaded = 0;
    size_t pos = 12;
    size_t end = 12 + root.length;

    while (pos + 12 <= end && texCursor < maxTextures) {
        RwChunkHeader ch{};
        if (!ReadChunkHeader(txdData, txdSize, pos, ch)) break;

        if (ch.type == rwID_TEXTURENATIVE) {
            RwChunkHeader st{};
            if (ReadChunkHeader(txdData, txdSize, pos + 12, st) && st.type == rwID_STRUCT && st.length >= 92) {
                const uint8_t* p = txdData + pos + 24;
                const uint8_t* pEnd = p + st.length;
                /* GTA:SA PC rwID_TEXTURENATIVE struct layout (92 bytes header):
                 *  0: platformId (4B, 9=GTASA D3D9)
                 *  4: filter/wrap flags (4B)
                 *  8: name[32]
                 * 40: maskName[32]
                 * 72: rasterFormat (4B)
                 * 76: d3dFormat / hasAlpha (4B: 'DXT1'=0x31545844, 'DXT3'=0x33545844, etc.)
                 * 80: width (2B), 82: height (2B), 84: depth (1B), 85: numLevels (1B), 86: rasterType (1B), 87: compression/flags (1B)
                 * 88: level0Size (4B) + level0 pixel data! (or 1024B palette first if PAL8) */
                char texName[32]{};
                memcpy(texName, p + 8, 31);
                texName[31] = '\0';

                uint32_t rasterFmt   = rd32(p + 72);
                uint32_t d3dFourCC   = rd32(p + 76);
                uint16_t width       = rd16(p + 80);
                uint16_t height      = rd16(p + 82);
                uint8_t  depth       = p[84];
                uint8_t  compFlags   = p[87];

                /* Validate power-of-two dimensions within reasonable SDRAM budget (up to 512x512) */
                bool pow2W = (width >= 4 && width <= 512 && (width & (width - 1)) == 0);
                bool pow2H = (height >= 4 && height <= 512 && (height & (height - 1)) == 0);
                uint32_t numPx = (uint32_t)width * (uint32_t)height;

                if (pow2W && pow2H && pixelPoolCursor + numPx <= pixelPoolCapacity) {
                    uint16_t* dstPix = pixelPool + pixelPoolCursor;
                    const uint8_t* dataPtr = p + 88;
                    bool decoded = false;
                    bool hasAlpha = ((compFlags & 1u) != 0) || (p[40] != '\0');

                    if (d3dFourCC == 0x31545844u) { /* "DXT1" */
                        if (dataPtr + 4 <= pEnd) {
                            uint32_t dataSz = rd32(dataPtr);
                            dataPtr += 4;
                            if (dataPtr + dataSz <= pEnd && dataSz >= (numPx / 2u)) {
                                DecodeDxt1ToRGB565(dataPtr, width, height, dstPix);
                                decoded = true;
                            }
                        }
                    } else if (d3dFourCC == 0x33545844u) { /* "DXT3" */
                        if (dataPtr + 4 <= pEnd) {
                            uint32_t dataSz = rd32(dataPtr);
                            dataPtr += 4;
                            if (dataPtr + dataSz <= pEnd && dataSz >= numPx) {
                                DecodeDxt3ToRGB565(dataPtr, width, height, dstPix);
                                hasAlpha = true;
                                decoded = true;
                            }
                        }
                    } else if ((rasterFmt & 0x2000u) != 0 && depth == 8) { /* PAL8: 256*4B RGBA palette + 4B size + indices */
                        if (dataPtr + 1024 + 4 <= pEnd) {
                            const uint8_t* pal = dataPtr;
                            dataPtr += 1024;
                            uint32_t dataSz = rd32(dataPtr);
                            dataPtr += 4;
                            if (dataPtr + dataSz <= pEnd && dataSz >= numPx) {
                                for (uint32_t i = 0; i < numPx; ++i) {
                                    const uint8_t* c = pal + dataPtr[i] * 4u;
                                    dstPix[i] = (hasAlpha && c[3] < 96u) ? 0xF81Fu : rwRGB565(c[0], c[1], c[2]);
                                }
                                decoded = true;
                            }
                        }
                    } else if (depth == 32) { /* Uncompressed BGRA32 (D3D9) or RGBA32 */
                        if (dataPtr + 4 <= pEnd) {
                            uint32_t dataSz = rd32(dataPtr);
                            dataPtr += 4;
                            if (dataPtr + dataSz <= pEnd && dataSz >= numPx * 4u) {
                                for (uint32_t i = 0; i < numPx; ++i) {
                                    uint8_t b = dataPtr[i*4 + 0];
                                    uint8_t g = dataPtr[i*4 + 1];
                                    uint8_t r = dataPtr[i*4 + 2];
                                    uint8_t a = dataPtr[i*4 + 3];
                                    dstPix[i] = (hasAlpha && a < 96u) ? 0xF81Fu : rwRGB565(r, g, b);
                                }
                                decoded = true;
                            }
                        }
                    } else if (depth == 16) { /* RGB565 / ARGB1555 direct */
                        if (dataPtr + 4 <= pEnd) {
                            uint32_t dataSz = rd32(dataPtr);
                            dataPtr += 4;
                            if (dataPtr + dataSz <= pEnd && dataSz >= numPx * 2u) {
                                memcpy(dstPix, dataPtr, numPx * 2u);
                                decoded = true;
                            }
                        }
                    }

                    if (decoded) {
                        uint32_t idx = texCursor++;
                        RwRaster& r = rasterPool[idx];
                        r.pixels     = dstPix;
                        r.width      = width;
                        r.height     = height;
                        r.widthMask  = (uint16_t)(width - 1u);
                        r.heightMask = (uint16_t)(height - 1u);
                        r.widthShift = log2Pow2(width);
                        r.flags      = hasAlpha ? 1u : 0u;

                        RwTexture& t = texPool[idx];
                        t.raster = &r;
                        strncpy(t.name, texName, 31);
                        t.name[31] = '\0';
                        t.filterMode = 1;
                        t.addressingU = 1;
                        t.addressingV = 1;
                        t.refCount = 1;

                        pixelPoolCursor += numPx;
                        loaded++;
                    }
                }
            }
        }
        pos += 12 + ch.length;
    }
    return loaded;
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
