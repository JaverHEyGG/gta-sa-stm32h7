/* ============================================================================
 * Cortex-M7 ITCM Software 3D Rasterizer (240x160 RGB565 + DTCM Z-Buffer)
 * ============================================================================ */
#include "rw_rasterizer.h"
#include "stm32h7_hal.h"
#include <math.h>
#include <string.h>

namespace rw {

/* ============================================================================
 * Multi-Domain STM32H743 Frame & Depth Buffers
 * ============================================================================ */
GTA_RAM_D1 static uint16_t s_fb0[FB_PIXELS];             /* 76.8 KB AXI SRAM */
GTA_RAM_D1 static uint16_t s_fb1[FB_PIXELS];             /* 76.8 KB AXI SRAM */
GTA_DTCM_BSS static uint16_t s_zbuf[FB_PIXELS];          /* 76.8 KB DTCM (0 wait state!) */

struct ClipVertex {
    float x, y, z;       /* View space (x=right, y=up, z=forward depth > 0) */
    float u, v;          /* Texture coordinates */
    float r, g, b;       /* Lit + fogged RGB [0..255] */
};

struct ScreenVertex {
    float sx, sy;        /* Screen coordinates */
    float invZ;          /* 1.0f / z */
    float zDepth;        /* Normalized 16-bit depth [0..65535] */
    float u, v;          /* Texture coordinates */
    float r, g, b;       /* Lit RGB [0..255] */
};

static constexpr uint32_t MAX_TRANSFORMED_VERTS = 384;
GTA_RAM_D1 static ClipVertex s_xformCache[MAX_TRANSFORMED_VERTS];

static uint16_t* s_backBuf  = s_fb0;
static uint16_t* s_frontBuf = s_fb1;
static RwRenderStats s_stats{};
static uint32_t s_frameStartCycles = 0;

/* 5x7 compact bitmap font (ASCII 32..95) stored in Flash */
static const uint8_t s_font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* '\' */
    {0x00,0x41,0x41,0x7F,0x00}, /* ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* '^' */
    {0x40,0x40,0x40,0x40,0x40}, /* '_' */
};

static inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

static inline uint16_t blendRGB565(uint16_t bg, uint16_t fg, uint8_t alpha8) {
    uint32_t inv = 255u - alpha8;
    uint32_t br = (bg >> 11) & 0x1Fu, bg_ = (bg >> 5) & 0x3Fu, bb = bg & 0x1Fu;
    uint32_t fr = (fg >> 11) & 0x1Fu, fg_ = (fg >> 5) & 0x3Fu, fb = fg & 0x1Fu;
    uint32_t r = (fr * alpha8 + br * inv) >> 8;
    uint32_t g = (fg_ * alpha8 + bg_ * inv) >> 8;
    uint32_t b = (fb * alpha8 + bb * inv) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* Modulate an RGB565 texel by Gouraud RGB lighting [0..255] */
static inline uint16_t modulateRGB565(uint16_t texel, uint32_t lr, uint32_t lg, uint32_t lb) {
    uint32_t tr = (texel >> 11) & 0x1Fu;
    uint32_t tg = (texel >> 5)  & 0x3Fu;
    uint32_t tb = texel & 0x1Fu;
    uint32_t r = (tr * lr) >> 8; if (r > 31u) r = 31u;
    uint32_t g = (tg * lg) >> 8; if (g > 63u) g = 63u;
    uint32_t b = (tb * lb) >> 8; if (b > 31u) b = 31u;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

void Init() {
    s_backBuf  = s_fb0;
    s_frontBuf = s_fb1;
    memset(s_fb0, 0, sizeof(s_fb0));
    memset(s_fb1, 0, sizeof(s_fb1));
    memset(s_zbuf, 0xFF, sizeof(s_zbuf));
    stm32h7_ltdc_init(FB_WIDTH, FB_HEIGHT, (uint32_t)(uintptr_t)s_frontBuf);
}

void BuildCameraViewMatrix(RwCamera& cam) {
    /* GTA:SA camera frame: right = X, up = Y (forward!), at = Z (world up!) */
    const RwV3d& R = cam.frame.right;
    const RwV3d& F = cam.frame.up;
    const RwV3d& U = cam.frame.at;
    const RwV3d& P = cam.frame.pos;

    /* View-space axes: vx = dot(d, R), vy = dot(d, U), vz = dot(d, F) */
    cam.viewMatrix.right = R;
    cam.viewMatrix.up    = U;
    cam.viewMatrix.at    = F;
    cam.viewMatrix.pos.x = -(R.x * P.x + R.y * P.y + R.z * P.z);
    cam.viewMatrix.pos.y = -(U.x * P.x + U.y * P.y + U.z * P.z);
    cam.viewMatrix.pos.z = -(F.x * P.x + F.y * P.y + F.z * P.z);

    float fovRad = cam.fovDegrees * (3.14159265f / 180.0f);
    float halfTan = tanf(fovRad * 0.5f);
    float aspect = (float)cam.width / (float)cam.height;
    cam.projScaleY = ((float)cam.height * 0.5f) / halfTan;
    cam.projScaleX = ((float)cam.width  * 0.5f) / (halfTan * aspect);
}

void BeginFrame(const RwCamera& cam, const RwRenderLighting& lighting) {
    s_frameStartCycles = stm32h7_get_cycles();
    s_stats = {};
    /* Clear 16-bit DTCM Z-buffer to 0xFFFF (fast 32-bit word fill) */
    uint32_t* z32 = (uint32_t*)s_zbuf;
    for (uint32_t i = 0; i < FB_PIXELS / 2; ++i) {
        z32[i] = 0xFFFFFFFFu;
    }
    RenderSkyAndSun(cam, lighting);
}

void RenderSkyAndSun(const RwCamera& cam, const RwRenderLighting& lighting) {
    /* Horizon screen Y based on camera pitch (cam.frame.up.z = forward.z) */
    float horizonY = (float)FB_HEIGHT * 0.5f + cam.frame.up.z * cam.projScaleY;
    int32_t horRow = clampi((int32_t)horizonY, -40, (int32_t)FB_HEIGHT + 40);

    float tr = (float)lighting.skyTopColor.red;
    float tg = (float)lighting.skyTopColor.green;
    float tb = (float)lighting.skyTopColor.blue;
    float br = (float)lighting.skyBottomColor.red;
    float bg = (float)lighting.skyBottomColor.green;
    float bb = (float)lighting.skyBottomColor.blue;

    /* Below-horizon atmospheric ground haze */
    uint16_t hazeColor = rwRGB565(
        (uint8_t)(br * 0.55f),
        (uint8_t)(bg * 0.55f),
        (uint8_t)(bb * 0.55f)
    );

    for (int32_t y = 0; y < FB_HEIGHT; ++y) {
        uint16_t rowCol;
        if (y <= horRow) {
            float t = (horRow > 0) ? clampf((float)y / (float)horRow, 0.0f, 1.0f) : 1.0f;
            /* Non-linear sky curve like GTA:SA sky dome */
            float s = t * t;
            uint8_t r = (uint8_t)(tr + (br - tr) * s);
            uint8_t g = (uint8_t)(tg + (bg - tg) * s);
            uint8_t b = (uint8_t)(tb + (bb - tb) * s);
            rowCol = rwRGB565(r, g, b);
        } else {
            rowCol = hazeColor;
        }
        uint32_t pair = (uint32_t)rowCol | ((uint32_t)rowCol << 16);
        uint32_t* dst = (uint32_t*)(s_backBuf + y * FB_WIDTH);
        for (int32_t x = 0; x < FB_WIDTH / 2; ++x) {
            dst[x] = pair;
        }
    }

    /* Project sun direction to screen for GTA:SA Sun Core + Corona */
    float sx = lighting.sunDirection.x * cam.viewMatrix.right.x +
               lighting.sunDirection.y * cam.viewMatrix.right.y +
               lighting.sunDirection.z * cam.viewMatrix.right.z;
    float sy = lighting.sunDirection.x * cam.viewMatrix.up.x +
               lighting.sunDirection.y * cam.viewMatrix.up.y +
               lighting.sunDirection.z * cam.viewMatrix.up.z;
    float sz = lighting.sunDirection.x * cam.viewMatrix.at.x +
               lighting.sunDirection.y * cam.viewMatrix.at.y +
               lighting.sunDirection.z * cam.viewMatrix.at.z;

    if (sz > 0.1f && lighting.sunDirection.z > -0.05f) {
        int32_t sunX = (int32_t)((float)FB_WIDTH * 0.5f + (sx / sz) * cam.projScaleX);
        int32_t sunY = (int32_t)((float)FB_HEIGHT * 0.5f - (sy / sz) * cam.projScaleY);
        if (sunX > -24 && sunX < FB_WIDTH + 24 && sunY > -24 && sunY < horRow + 12) {
            FillCircleAlpha(sunX, sunY, 16, rwRGBAto565(lighting.sunCoronaColor), 75);
            FillCircleAlpha(sunX, sunY, 10, rwRGBAto565(lighting.sunCoronaColor), 140);
            FillCircle(sunX, sunY, 5, rwRGBAto565(lighting.sunCoreColor));
        }
    }
}

/* ============================================================================
 * ITCM Hot-Path Triangle Rasterizer (Zero-Wait-State Cortex-M7 Loop!)
 * ============================================================================ */
static inline ScreenVertex projectClipVert(const ClipVertex& cv, const RwCamera& cam) {
    ScreenVertex sv;
    float invZ = 1.0f / cv.z;
    sv.sx   = (float)FB_WIDTH * 0.5f + cv.x * invZ * cam.projScaleX;
    sv.sy   = (float)FB_HEIGHT * 0.5f - cv.y * invZ * cam.projScaleY;
    sv.invZ = invZ;
    /* Hyperbolic 16-bit depth: high precision near camera, reaches farPlane */
    float normZ = (cv.z - cam.nearPlane) / (cam.farPlane - cam.nearPlane);
    sv.zDepth = clampf(normZ, 0.0f, 1.0f) * 65534.0f;
    sv.u = cv.u;
    sv.v = cv.v;
    sv.r = cv.r;
    sv.g = cv.g;
    sv.b = cv.b;
    return sv;
}

GTA_ITCM_FUNC static void rasterizeTriangleITCM(
    const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
    const RwRaster* tex, bool depthWrite, uint32_t* pixelsOut)
{
    /* Screen-space bounding box */
    float minXf = a.sx; if (b.sx < minXf) minXf = b.sx; if (c.sx < minXf) minXf = c.sx;
    float maxXf = a.sx; if (b.sx > maxXf) maxXf = b.sx; if (c.sx > maxXf) maxXf = c.sx;
    float minYf = a.sy; if (b.sy < minYf) minYf = b.sy; if (c.sy < minYf) minYf = c.sy;
    float maxYf = a.sy; if (b.sy > maxYf) maxYf = b.sy; if (c.sy > maxYf) maxYf = c.sy;

    int32_t minX = clampi((int32_t)floorf(minXf), 0, FB_WIDTH - 1);
    int32_t maxX = clampi((int32_t)ceilf(maxXf),  0, FB_WIDTH - 1);
    int32_t minY = clampi((int32_t)floorf(minYf), 0, FB_HEIGHT - 1);
    int32_t maxY = clampi((int32_t)ceilf(maxYf),  0, FB_HEIGHT - 1);
    if (minX > maxX || minY > maxY) return;

    /* Twice signed area */
    float area = (b.sx - a.sx) * (c.sy - a.sy) - (b.sy - a.sy) * (c.sx - a.sx);
    if (fabsf(area) < 0.25f) return;
    float invArea = 1.0f / area;

    /* Edge function gradients (pixel center +0.5f) */
    float A0 = (b.sy - c.sy) * invArea, B0 = (c.sx - b.sx) * invArea;
    float A1 = (c.sy - a.sy) * invArea, B1 = (a.sx - c.sx) * invArea;

    float startX = (float)minX + 0.5f;
    float startY = (float)minY + 0.5f;

    float w0Row = ((b.sx - startX) * (c.sy - startY) - (b.sy - startY) * (c.sx - startX)) * invArea;
    float w1Row = ((c.sx - startX) * (a.sy - startY) - (c.sy - startY) * (a.sx - startX)) * invArea;

    /* Attribute deltas wrt w0, w1 (since w2 = 1 - w0 - w1) */
    float dz0 = a.zDepth - c.zDepth, dz1 = b.zDepth - c.zDepth;
    float dr0 = a.r - c.r, dr1 = b.r - c.r;
    float dg0 = a.g - c.g, dg1 = b.g - c.g;
    float db0 = a.b - c.b, db1 = b.b - c.b;

    /* Perspective-correct UV setup (u/z, v/z, 1/z) */
    float aInvZ = a.invZ, bInvZ = b.invZ, cInvZ = c.invZ;
    float di0 = aInvZ - cInvZ, di1 = bInvZ - cInvZ;
    float aUz = a.u * aInvZ, bUz = b.u * bInvZ, cUz = c.u * cInvZ;
    float aVz = a.v * aInvZ, bVz = b.v * bInvZ, cVz = c.v * cInvZ;
    float du0 = aUz - cUz, du1 = bUz - cUz;
    float dv0 = aVz - cVz, dv1 = bVz - cVz;

    /* Precompute per-pixel X steps for zero-multiply inner loop */
    float dZdx  = A0 * dz0 + A1 * dz1;
    float dRdx  = A0 * dr0 + A1 * dr1;
    float dGdx  = A0 * dg0 + A1 * dg1;
    float dBdx  = A0 * db0 + A1 * db1;
    float dIZdx = A0 * di0 + A1 * di1;
    float dUZdx = A0 * du0 + A1 * du1;
    float dVZdx = A0 * dv0 + A1 * dv1;

    uint32_t drawn = 0;

    if (tex && tex->pixels) {
        const uint16_t* texPix = tex->pixels;
        const uint32_t twMask = tex->widthMask;
        const uint32_t thMask = tex->heightMask;
        const uint32_t tShift = tex->widthShift;
        const float twF = (float)tex->width;
        const float thF = (float)tex->height;

        for (int32_t y = minY; y <= maxY; ++y) {
            float w0 = w0Row;
            float w1 = w1Row;
            uint16_t* fbRow = s_backBuf + y * FB_WIDTH;
            uint16_t* zbRow = s_zbuf    + y * FB_WIDTH;

            float z  = c.zDepth + w0 * dz0 + w1 * dz1;
            float r  = c.r + w0 * dr0 + w1 * dr1;
            float g  = c.g + w0 * dg0 + w1 * dg1;
            float bl = c.b + w0 * db0 + w1 * db1;
            float iz = cInvZ + w0 * di0 + w1 * di1;
            float uz = cUz + w0 * du0 + w1 * du1;
            float vz = cVz + w0 * dv0 + w1 * dv1;

            for (int32_t x = minX; x <= maxX; ++x) {
                if (w0 >= 0.0f && w1 >= 0.0f && (w0 + w1) <= 1.0f) {
                    uint16_t zi = (uint16_t)clampi((int32_t)z, 0, 65534);
                    if (zi < zbRow[x]) {
                        if (depthWrite) zbRow[x] = zi;
                        float recZ = 1.0f / iz;
                        uint32_t tu = ((uint32_t)(int32_t)(uz * recZ * twF)) & twMask;
                        uint32_t tv = ((uint32_t)(int32_t)(vz * recZ * thF)) & thMask;
                        uint16_t texel = texPix[(tv << tShift) | tu];
                        uint32_t lr = (uint32_t)clampi((int32_t)r,  0, 255);
                        uint32_t lg = (uint32_t)clampi((int32_t)g,  0, 255);
                        uint32_t lb = (uint32_t)clampi((int32_t)bl, 0, 255);
                        fbRow[x] = modulateRGB565(texel, lr, lg, lb);
                        drawn++;
                    }
                }
                w0 += A0; w1 += A1;
                z  += dZdx;
                r  += dRdx; g += dGdx; bl += dBdx;
                iz += dIZdx; uz += dUZdx; vz += dVZdx;
            }
            w0Row += B0;
            w1Row += B1;
        }
    } else {
        /* Untextured Gouraud-shaded Z-buffered triangle */
        for (int32_t y = minY; y <= maxY; ++y) {
            float w0 = w0Row;
            float w1 = w1Row;
            uint16_t* fbRow = s_backBuf + y * FB_WIDTH;
            uint16_t* zbRow = s_zbuf    + y * FB_WIDTH;

            float z  = c.zDepth + w0 * dz0 + w1 * dz1;
            float r  = c.r + w0 * dr0 + w1 * dr1;
            float g  = c.g + w0 * dg0 + w1 * dg1;
            float bl = c.b + w0 * db0 + w1 * db1;

            for (int32_t x = minX; x <= maxX; ++x) {
                if (w0 >= 0.0f && w1 >= 0.0f && (w0 + w1) <= 1.0f) {
                    uint16_t zi = (uint16_t)clampi((int32_t)z, 0, 65534);
                    if (zi < zbRow[x]) {
                        if (depthWrite) zbRow[x] = zi;
                        uint8_t ri = (uint8_t)clampi((int32_t)r,  0, 255);
                        uint8_t gi = (uint8_t)clampi((int32_t)g,  0, 255);
                        uint8_t bi = (uint8_t)clampi((int32_t)bl, 0, 255);
                        fbRow[x] = rwRGB565(ri, gi, bi);
                        drawn++;
                    }
                }
                w0 += A0; w1 += A1;
                z  += dZdx;
                r  += dRdx; g += dGdx; bl += dBdx;
            }
            w0Row += B0;
            w1Row += B1;
        }
    }
    *pixelsOut += drawn;
}

static inline ClipVertex lerpClipVert(const ClipVertex& a, const ClipVertex& b, float t) {
    ClipVertex o;
    o.x = a.x + (b.x - a.x) * t;
    o.y = a.y + (b.y - a.y) * t;
    o.z = a.z + (b.z - a.z) * t;
    o.u = a.u + (b.u - a.u) * t;
    o.v = a.v + (b.v - a.v) * t;
    o.r = a.r + (b.r - a.r) * t;
    o.g = a.g + (b.g - a.g) * t;
    o.b = a.b + (b.b - a.b) * t;
    return o;
}

static void submitClippedTriangle(const ClipVertex& v0, const ClipVertex& v1, const ClipVertex& v2,
                                  const RwCamera& cam, const RwRaster* tex, bool doubleSided, bool depthWrite) {
    s_stats.submittedTris++;

    const float zNear = cam.nearPlane;
    const float zFar  = cam.farPlane;
    if (v0.z > zFar && v1.z > zFar && v2.z > zFar) return;

    /* Near-plane Sutherland-Hodgman clip against z >= zNear */
    ClipVertex inV[3] = {v0, v1, v2};
    ClipVertex outV[4];
    int outCnt = 0;

    for (int i = 0; i < 3; ++i) {
        const ClipVertex& cur = inV[i];
        const ClipVertex& nxt = inV[(i + 1) % 3];
        bool curIn = (cur.z >= zNear);
        bool nxtIn = (nxt.z >= zNear);
        if (curIn) {
            outV[outCnt++] = cur;
        }
        if (curIn != nxtIn) {
            float t = (zNear - cur.z) / (nxt.z - cur.z);
            outV[outCnt++] = lerpClipVert(cur, nxt, t);
        }
    }

    if (outCnt < 3) {
        s_stats.clippedTris++;
        return;
    }

    ScreenVertex sv[4];
    for (int i = 0; i < outCnt; ++i) {
        sv[i] = projectClipVert(outV[i], cam);
    }

    for (int t = 1; t < outCnt - 1; ++t) {
        const ScreenVertex& a = sv[0];
        const ScreenVertex& b = sv[t];
        const ScreenVertex& c = sv[t + 1];
        /* Backface culling (CW/CCW screen cross) */
        float cross = (b.sx - a.sx) * (c.sy - a.sy) - (b.sy - a.sy) * (c.sx - a.sx);
        if (!doubleSided && cross <= 0.0f) continue;
        s_stats.rasterizedTris++;
        rasterizeTriangleITCM(a, b, c, tex, depthWrite, &s_stats.pixelsDrawn);
    }
}

void RenderGeometry(const RpGeometry& geom,
                    const RwMatrix& worldMat,
                    const RwCamera& cam,
                    const RwRenderLighting& lighting,
                    const RwRGBA* tintOverride) {
    s_stats.submittedMeshes++;

    /* Bounding sphere frustum & distance cull */
    RwV3d wsCenter;
    wsCenter.x = worldMat.pos.x + geom.boundingSphere.center.x;
    wsCenter.y = worldMat.pos.y + geom.boundingSphere.center.y;
    wsCenter.z = worldMat.pos.z + geom.boundingSphere.center.z;

    float vz = wsCenter.x * cam.viewMatrix.at.x + wsCenter.y * cam.viewMatrix.at.y +
               wsCenter.z * cam.viewMatrix.at.z + cam.viewMatrix.pos.z;
    float rad = geom.boundingSphere.radius;
    if (vz + rad < cam.nearPlane || vz - rad > cam.farPlane) {
        s_stats.culledMeshes++;
        return;
    }

    /* Horizontal frustum coarse reject */
    float vx = wsCenter.x * cam.viewMatrix.right.x + wsCenter.y * cam.viewMatrix.right.y +
               wsCenter.z * cam.viewMatrix.right.z + cam.viewMatrix.pos.x;
    if (vz > 1.0f && fabsf(vx) - rad > vz * 1.15f) {
        s_stats.culledMeshes++;
        return;
    }

    uint16_t numV = geom.numVertices;
    if (numV > MAX_TRANSFORMED_VERTS) numV = MAX_TRANSFORMED_VERTS;

    const float fogStart = lighting.fogStart;
    const float fogInvRange = 1.0f / ((lighting.fogEnd - fogStart) > 1.0f ? (lighting.fogEnd - fogStart) : 1.0f);
    const float ambR = (float)lighting.ambientColor.red   / 255.0f;
    const float ambG = (float)lighting.ambientColor.green / 255.0f;
    const float ambB = (float)lighting.ambientColor.blue  / 255.0f;
    const float sunR = (float)lighting.sunColor.red   / 255.0f * lighting.directionalMult;
    const float sunG = (float)lighting.sunColor.green / 255.0f * lighting.directionalMult;
    const float sunB = (float)lighting.sunColor.blue  / 255.0f * lighting.directionalMult;
    const float fogR = (float)lighting.skyBottomColor.red;
    const float fogG = (float)lighting.skyBottomColor.green;
    const float fogB = (float)lighting.skyBottomColor.blue;

    /* Transform + light all vertices once (Model -> World -> View) */
    for (uint16_t i = 0; i < numV; ++i) {
        const RwV3d& lv = geom.vertices[i];
        /* World space position: lv.x*right + lv.y*up(fwd) + lv.z*at(up) + pos */
        float wx = lv.x * worldMat.right.x + lv.y * worldMat.up.x + lv.z * worldMat.at.x + worldMat.pos.x;
        float wy = lv.x * worldMat.right.y + lv.y * worldMat.up.y + lv.z * worldMat.at.y + worldMat.pos.y;
        float wz = lv.x * worldMat.right.z + lv.y * worldMat.up.z + lv.z * worldMat.at.z + worldMat.pos.z;

        /* View space position */
        ClipVertex& cv = s_xformCache[i];
        cv.x = wx * cam.viewMatrix.right.x + wy * cam.viewMatrix.right.y + wz * cam.viewMatrix.right.z + cam.viewMatrix.pos.x;
        cv.y = wx * cam.viewMatrix.up.x    + wy * cam.viewMatrix.up.y    + wz * cam.viewMatrix.up.z    + cam.viewMatrix.pos.y;
        cv.z = wx * cam.viewMatrix.at.x    + wy * cam.viewMatrix.at.y    + wz * cam.viewMatrix.at.z    + cam.viewMatrix.pos.z;

        if (geom.texCoords) {
            cv.u = geom.texCoords[i].x;
            cv.v = geom.texCoords[i].y;
        } else {
            cv.u = 0.0f;
            cv.v = 0.0f;
        }

        /* World space normal for directional sunlight */
        float ndl = 0.6f;
        if (geom.normals) {
            const RwV3d& ln = geom.normals[i];
            float wnx = ln.x * worldMat.right.x + ln.y * worldMat.up.x + ln.z * worldMat.at.x;
            float wny = ln.x * worldMat.right.y + ln.y * worldMat.up.y + ln.z * worldMat.at.y;
            float wnz = ln.x * worldMat.right.z + ln.y * worldMat.up.z + ln.z * worldMat.at.z;
            ndl = wnx * lighting.sunDirection.x + wny * lighting.sunDirection.y + wnz * lighting.sunDirection.z;
            if (ndl < 0.0f) ndl = 0.0f;
        }

        float baseR = 255.0f, baseG = 255.0f, baseB = 255.0f;
        if (geom.preLitLum) {
            baseR = (float)geom.preLitLum[i].red;
            baseG = (float)geom.preLitLum[i].green;
            baseB = (float)geom.preLitLum[i].blue;
        }

        float litR = baseR * (ambR + sunR * ndl);
        float litG = baseG * (ambG + sunG * ndl);
        float litB = baseB * (ambB + sunB * ndl);

        /* GTA:SA linear atmospheric distance fog */
        if (cv.z > fogStart) {
            float f = clampf((cv.z - fogStart) * fogInvRange, 0.0f, 0.85f);
            litR = litR + (fogR - litR) * f;
            litG = litG + (fogG - litG) * f;
            litB = litB + (fogB - litB) * f;
        }

        cv.r = clampf(litR, 0.0f, 255.0f);
        cv.g = clampf(litG, 0.0f, 255.0f);
        cv.b = clampf(litB, 0.0f, 255.0f);
    }

    /* Submit triangles with per-material texture & color tint */
    for (uint16_t t = 0; t < geom.numTriangles; ++t) {
        const RpTriangle& tri = geom.triangles[t];
        uint16_t i0 = tri.vertIndex[0];
        uint16_t i1 = tri.vertIndex[1];
        uint16_t i2 = tri.vertIndex[2];
        if (i0 >= numV || i1 >= numV || i2 >= numV) continue;

        const RpMaterial* mat = (geom.materials && tri.matIndex < geom.numMaterials)
            ? &geom.materials[tri.matIndex]
            : nullptr;

        ClipVertex c0 = s_xformCache[i0];
        ClipVertex c1 = s_xformCache[i1];
        ClipVertex c2 = s_xformCache[i2];

        const RwRaster* raster = (mat && mat->texture) ? mat->texture->raster : nullptr;
        bool doubleSided = mat && ((mat->flags & 2u) != 0);
        bool unlit = mat && ((mat->flags & 1u) != 0);

        RwRGBA mcol = mat ? mat->color : RwRGBA{255, 255, 255, 255};
        if (tintOverride && tri.matIndex == 0) {
            mcol = *tintOverride;
        }

        if (unlit) {
            c0.r = c1.r = c2.r = (float)mcol.red;
            c0.g = c1.g = c2.g = (float)mcol.green;
            c0.b = c1.b = c2.b = (float)mcol.blue;
        } else if (mcol.red != 255 || mcol.green != 255 || mcol.blue != 255) {
            float mr = (float)mcol.red   * (1.0f / 255.0f);
            float mg = (float)mcol.green * (1.0f / 255.0f);
            float mb = (float)mcol.blue  * (1.0f / 255.0f);
            c0.r *= mr; c0.g *= mg; c0.b *= mb;
            c1.r *= mr; c1.g *= mg; c1.b *= mb;
            c2.r *= mr; c2.g *= mg; c2.b *= mb;
        }

        submitClippedTriangle(c0, c1, c2, cam, raster, doubleSided, true);
    }
}

void RenderWorldQuad(const RwV3d& p0, const RwV3d& p1, const RwV3d& p2, const RwV3d& p3,
                     RwRGBA color, const RwCamera& cam, const RwRenderLighting&, bool depthWrite) {
    auto xform = [&](const RwV3d& p) -> ClipVertex {
        ClipVertex cv;
        cv.x = p.x * cam.viewMatrix.right.x + p.y * cam.viewMatrix.right.y + p.z * cam.viewMatrix.right.z + cam.viewMatrix.pos.x;
        cv.y = p.x * cam.viewMatrix.up.x    + p.y * cam.viewMatrix.up.y    + p.z * cam.viewMatrix.up.z    + cam.viewMatrix.pos.y;
        cv.z = p.x * cam.viewMatrix.at.x    + p.y * cam.viewMatrix.at.y    + p.z * cam.viewMatrix.at.z    + cam.viewMatrix.pos.z;
        cv.u = cv.v = 0.0f;
        cv.r = (float)color.red;
        cv.g = (float)color.green;
        cv.b = (float)color.blue;
        return cv;
    };
    ClipVertex c0 = xform(p0), c1 = xform(p1), c2 = xform(p2), c3 = xform(p3);
    submitClippedTriangle(c0, c1, c2, cam, nullptr, true, depthWrite);
    submitClippedTriangle(c0, c2, c3, cam, nullptr, true, depthWrite);
}

void EndFrame() {
    s_stats.renderCycles = stm32h7_get_cycles() - s_frameStartCycles;
    /* Swap LTDC double buffers */
    uint16_t* tmp = s_frontBuf;
    s_frontBuf = s_backBuf;
    s_backBuf  = tmp;
    stm32h7_ltdc_set_fb((uint32_t)(uintptr_t)s_frontBuf);
}

uint16_t* GetBackBuffer()  { return s_backBuf; }
uint16_t* GetFrontBuffer() { return s_frontBuf; }
const RwRenderStats& GetStats() { return s_stats; }

/* ============================================================================
 * 2D HUD Primitives (draws into s_backBuf before EndFrame)
 * ============================================================================ */
void PutPixel(int32_t x, int32_t y, uint16_t color) {
    if ((uint32_t)x < FB_WIDTH && (uint32_t)y < FB_HEIGHT) {
        s_backBuf[y * FB_WIDTH + x] = color;
    }
}

void FillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    int32_t x0 = clampi(x, 0, FB_WIDTH);
    int32_t y0 = clampi(y, 0, FB_HEIGHT);
    int32_t x1 = clampi(x + w, 0, FB_WIDTH);
    int32_t y1 = clampi(y + h, 0, FB_HEIGHT);
    for (int32_t py = y0; py < y1; ++py) {
        uint16_t* row = s_backBuf + py * FB_WIDTH;
        for (int32_t px = x0; px < x1; ++px) row[px] = color;
    }
}

void FillRectAlpha(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color, uint8_t alpha8) {
    int32_t x0 = clampi(x, 0, FB_WIDTH);
    int32_t y0 = clampi(y, 0, FB_HEIGHT);
    int32_t x1 = clampi(x + w, 0, FB_WIDTH);
    int32_t y1 = clampi(y + h, 0, FB_HEIGHT);
    for (int32_t py = y0; py < y1; ++py) {
        uint16_t* row = s_backBuf + py * FB_WIDTH;
        for (int32_t px = x0; px < x1; ++px) {
            row[px] = blendRGB565(row[px], color, alpha8);
        }
    }
}

void DrawRectOutline(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    FillRect(x, y, w, 1, color);
    FillRect(x, y + h - 1, w, 1, color);
    FillRect(x, y, 1, h, color);
    FillRect(x + w - 1, y, 1, h, color);
}

void DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color) {
    int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int32_t sx = (x0 < x1) ? 1 : -1;
    int32_t dy = -((y1 > y0) ? (y1 - y0) : (y0 - y1));
    int32_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx + dy;
    while (true) {
        PutPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void DrawCircleOutline(int32_t cx, int32_t cy, int32_t r, uint16_t color) {
    int32_t x = r, y = 0, err = 1 - r;
    while (x >= y) {
        PutPixel(cx + x, cy + y, color); PutPixel(cx + y, cy + x, color);
        PutPixel(cx - y, cy + x, color); PutPixel(cx - x, cy + y, color);
        PutPixel(cx - x, cy - y, color); PutPixel(cx - y, cy - x, color);
        PutPixel(cx + y, cy - x, color); PutPixel(cx + x, cy - y, color);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x + 1); }
    }
}

void FillCircle(int32_t cx, int32_t cy, int32_t r, uint16_t color) {
    int32_t r2 = r * r;
    for (int32_t dy = -r; dy <= r; ++dy) {
        int32_t py = cy + dy;
        if ((uint32_t)py >= FB_HEIGHT) continue;
        for (int32_t dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r2) {
                int32_t px = cx + dx;
                if ((uint32_t)px < FB_WIDTH) s_backBuf[py * FB_WIDTH + px] = color;
            }
        }
    }
}

void FillCircleAlpha(int32_t cx, int32_t cy, int32_t r, uint16_t color, uint8_t alpha8) {
    int32_t r2 = r * r;
    for (int32_t dy = -r; dy <= r; ++dy) {
        int32_t py = cy + dy;
        if ((uint32_t)py >= FB_HEIGHT) continue;
        uint16_t* row = s_backBuf + py * FB_WIDTH;
        for (int32_t dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r2) {
                int32_t px = cx + dx;
                if ((uint32_t)px < FB_WIDTH) {
                    row[px] = blendRGB565(row[px], color, alpha8);
                }
            }
        }
    }
}

void DrawChar5x7(int32_t x, int32_t y, char ch, uint16_t color, int32_t scale) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 95) ch = ' ';
    const uint8_t* glyph = s_font5x7[ch - 32];
    for (int col = 0; col < 5; ++col) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; ++row) {
            if (bits & (1u << row)) {
                if (scale == 1) {
                    PutPixel(x + col, y + row, color);
                } else {
                    FillRect(x + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
    }
}

void DrawString(int32_t x, int32_t y, const char* s, uint16_t color, int32_t scale, bool dropShadow) {
    int32_t cx = x;
    while (*s) {
        if (dropShadow) {
            DrawChar5x7(cx + scale, y + scale, *s, 0x0000, scale);
        }
        DrawChar5x7(cx, y, *s, color, scale);
        cx += 6 * scale;
        s++;
    }
}

/* ============================================================================
 * USART3 ANSI 24-Bit TrueColor Presenter & Raw Frame Hex Dumper
 * ============================================================================ */
static void put_u8_dec(uint8_t v) {
    if (v >= 100) { uart_putc((char)('0' + v / 100)); v %= 100; uart_putc((char)('0' + v / 10)); uart_putc((char)('0' + v % 10)); }
    else if (v >= 10) { uart_putc((char)('0' + v / 10)); uart_putc((char)('0' + v % 10)); }
    else { uart_putc((char)('0' + v)); }
}

void PresentANSI(int32_t stepX, int32_t stepY) {
    uart_puts("\x1b[H");
    const uint16_t* fb = s_frontBuf;
    for (int32_t y = 0; y < FB_HEIGHT; y += stepY * 2) {
        for (int32_t x = 0; x < FB_WIDTH; x += stepX) {
            uint16_t top = fb[y * FB_WIDTH + x];
            int32_t y2 = (y + stepY < FB_HEIGHT) ? (y + stepY) : (FB_HEIGHT - 1);
            uint16_t bot = fb[y2 * FB_WIDTH + x];
            uint8_t tr = (uint8_t)(((top >> 11) & 0x1Fu) << 3);
            uint8_t tg = (uint8_t)(((top >> 5)  & 0x3Fu) << 2);
            uint8_t tb = (uint8_t)((top & 0x1Fu) << 3);
            uint8_t br = (uint8_t)(((bot >> 11) & 0x1Fu) << 3);
            uint8_t bg = (uint8_t)(((bot >> 5)  & 0x3Fu) << 2);
            uint8_t bb = (uint8_t)((bot & 0x1Fu) << 3);
            uart_puts("\x1b[38;2;"); put_u8_dec(tr); uart_putc(';'); put_u8_dec(tg); uart_putc(';'); put_u8_dec(tb);
            uart_puts(";48;2;");     put_u8_dec(br); uart_putc(';'); put_u8_dec(bg); uart_putc(';'); put_u8_dec(bb);
            uart_putc('m');
            /* UTF-8 Upper Half Block U+2580 (E2 96 80) */
            uart_putc((char)0xE2); uart_putc((char)0x96); uart_putc((char)0x80);
        }
        uart_puts("\x1b[0m\n");
    }
}

void DumpFrameHexUART(const char* tag) {
    static const char hex[] = "0123456789ABCDEF";
    uart_puts("\n<<<GTASA_FB_BEGIN:");
    uart_puts(tag);
    uart_putc(':');
    uart_put_u32(FB_WIDTH);
    uart_putc('x');
    uart_put_u32(FB_HEIGHT);
    uart_puts(">>>\n");
    const uint16_t* fb = s_frontBuf;
    for (uint32_t y = 0; y < FB_HEIGHT; ++y) {
        const uint16_t* row = fb + y * FB_WIDTH;
        for (uint32_t x = 0; x < FB_WIDTH; ++x) {
            uint16_t p = row[x];
            uart_putc(hex[(p >> 12) & 0xFu]);
            uart_putc(hex[(p >> 8)  & 0xFu]);
            uart_putc(hex[(p >> 4)  & 0xFu]);
            uart_putc(hex[p & 0xFu]);
        }
        uart_putc('\n');
    }
    uart_puts("<<<GTASA_FB_END>>>\n");
}

} // namespace rw
