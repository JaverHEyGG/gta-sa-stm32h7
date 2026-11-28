/* ============================================================================
 * Cortex-M7 ITCM Software 3D Rasterizer (320x240 RGB565 + Exact 1/z Z-Buffer)
 * Features:
 *  - Exact perspective-correct 1/z depth interpolation (zero road Z-fighting!)
 *  - 8-pixel perspective-correct UV spans + alpha color-key cutout (0xF81F)
 *  - Multi-band Los Santos Sky Dome + Fluffy Clouds + Downtown LS Skyline
 *  - PS2 GTA:SA warm golden distance fog & TimeCycle directional lighting
 * ============================================================================ */
#include "rw_rasterizer.h"
#include "stm32h7_hal.h"
#include <math.h>
#include <string.h>

namespace rw {

/* ============================================================================
 * Multi-Domain STM32H743 Frame & Depth Buffers
 *  - AXI SRAM D1 (512 KB): 2x 320x240 RGB565 framebuffers (300 KB)
 *  - D2 SRAM     (288 KB): 320x240 16-bit 1/z Z-buffer (150 KB)
 * ============================================================================ */
GTA_RAM_D1 static uint16_t s_fb0[FB_PIXELS];
GTA_RAM_D1 static uint16_t s_fb1[FB_PIXELS];
GTA_RAM_D2 static uint16_t s_zbuf[FB_PIXELS];

struct ClipVertex {
    float x, y, z;       /* View space (x=right, y=up, z=forward > 0) */
    float u, v;
    float r, g, b;
};

struct ScreenVertex {
    float sx, sy;
    float invZ;          /* 1.0f / z */
    float zDepth;        /* Exact perspective-linear 16-bit depth derived from 1/z! */
    float u, v;
    float r, g, b;
};

static constexpr uint32_t MAX_TRANSFORMED_VERTS = 4096;
GTA_SDRAM static ClipVertex s_xformCache[MAX_TRANSFORMED_VERTS];

static uint16_t* s_backBuf  = s_fb0;
static uint16_t* s_frontBuf = s_fb1;
static RwRenderStats s_stats{};
static uint32_t s_frameStartCycles = 0;

/* 5x7 compact bitmap font (ASCII 32..95) stored in Flash */
static const uint8_t s_font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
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
    const RwV3d& R = cam.frame.right;
    const RwV3d& F = cam.frame.up;
    const RwV3d& U = cam.frame.at;
    const RwV3d& P = cam.frame.pos;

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
    /* Hardware STM32H743 DMA2D Chrom-ART R2M instant Z-buffer clear (0xFFFF)! */
    stm32h7_dma2d_fill16(s_zbuf, FB_WIDTH, FB_HEIGHT, FB_WIDTH, 0xFFFFu);
    RenderSkyAndSun(cam, lighting);
}

/* ============================================================================
 * Authentic GTA:SA PS2 Sky Dome + Fluffy Sunset Clouds + Downtown LS Skyline
 * ============================================================================ */
void RenderSkyAndSun(const RwCamera& cam, const RwRenderLighting& lighting) {
    float horizonY = (float)FB_HEIGHT * 0.5f + cam.frame.up.z * cam.projScaleY;
    int32_t horRow = clampi((int32_t)horizonY, -60, (int32_t)FB_HEIGHT + 60);

    float tr = (float)lighting.skyTopColor.red;
    float tg = (float)lighting.skyTopColor.green;
    float tb = (float)lighting.skyTopColor.blue;
    float br = (float)lighting.skyBottomColor.red;
    float bg = (float)lighting.skyBottomColor.green;
    float bb = (float)lighting.skyBottomColor.blue;

    uint16_t hazeColor = rwRGB565(
        (uint8_t)(br * 0.52f),
        (uint8_t)(bg * 0.52f),
        (uint8_t)(bb * 0.50f)
    );

    for (int32_t y = 0; y < FB_HEIGHT; ++y) {
        uint16_t rowCol;
        if (y <= horRow) {
            float t = (horRow > 0) ? clampf((float)y / (float)horRow, 0.0f, 1.0f) : 1.0f;
            float s = t * t * (0.65f + 0.35f * t);
            uint8_t r = (uint8_t)clampf(tr + (br - tr) * s, 0.0f, 255.0f);
            uint8_t g = (uint8_t)clampf(tg + (bg - tg) * s, 0.0f, 255.0f);
            uint8_t b = (uint8_t)clampf(tb + (bb - tb) * s, 0.0f, 255.0f);
            rowCol = rwRGB565(r, g, b);
        } else {
            rowCol = hazeColor;
        }
        uint32_t pair = (uint32_t)rowCol | ((uint32_t)rowCol << 16);
        uint32_t* dst = (uint32_t*)(s_backBuf + y * FB_WIDTH);
        for (int32_t x = 0; x < FB_WIDTH / 2; ++x) dst[x] = pair;
    }

    /* Camera yaw in [0..2PI] for scrolling Los Santos clouds & Downtown skyline */
    float camYaw = atan2f(-cam.frame.up.x, cam.frame.up.y);
    int32_t yawPx = (int32_t)(camYaw * (320.0f / 1.570796f));

    /* 1. Soft Fluffy Los Santos Clouds (CClouds) tinted by horizon sunset */
    uint16_t cloudBright = rwRGB565(
        (uint8_t)clampf(br * 0.72f + 72.0f, 0.0f, 255.0f),
        (uint8_t)clampf(bg * 0.70f + 64.0f, 0.0f, 255.0f),
        (uint8_t)clampf(bb * 0.72f + 56.0f, 0.0f, 255.0f)
    );
    static const int16_t cloudPos[7][3] = {
        { 40, 26, 22}, {150, 18, 28}, {275, 32, 20},
        {410, 22, 26}, {560, 30, 24}, {710, 16, 30}, {860, 28, 22}
    };
    for (int i = 0; i < 7; ++i) {
        int32_t cx = ((cloudPos[i][0] + yawPx) % 960 + 960) % 960 - 60;
        int32_t cy = horRow - 58 - cloudPos[i][1];
        int32_t r  = cloudPos[i][2];
        if (cx > -50 && cx < FB_WIDTH + 50 && cy > -20 && cy < horRow - 12) {
            FillCircleAlpha(cx - r/2, cy + 2, r/2, cloudBright, 42);
            FillCircleAlpha(cx,       cy - 2, (r*2)/3, cloudBright, 56);
            FillCircleAlpha(cx + r/2, cy + 3, r/2, cloudBright, 42);
        }
    }

    /* 2. Los Santos Sun Core + Warm Corona */
    float sx = lighting.sunDirection.x * cam.viewMatrix.right.x +
               lighting.sunDirection.y * cam.viewMatrix.right.y +
               lighting.sunDirection.z * cam.viewMatrix.right.z;
    float sy = lighting.sunDirection.x * cam.viewMatrix.up.x +
               lighting.sunDirection.y * cam.viewMatrix.up.y +
               lighting.sunDirection.z * cam.viewMatrix.up.z;
    float sz = lighting.sunDirection.x * cam.viewMatrix.at.x +
               lighting.sunDirection.y * cam.viewMatrix.at.y +
               lighting.sunDirection.z * cam.viewMatrix.at.z;
    if (sz > 0.1f && lighting.sunDirection.z > -0.08f) {
        int32_t sunX = (int32_t)((float)FB_WIDTH * 0.5f + (sx / sz) * cam.projScaleX);
        int32_t sunY = (int32_t)((float)FB_HEIGHT * 0.5f - (sy / sz) * cam.projScaleY);
        if (sunX > -32 && sunX < FB_WIDTH + 32 && sunY > -32 && sunY < horRow + 16) {
            FillCircleAlpha(sunX, sunY, 24, rwRGBAto565(lighting.sunCoronaColor), 55);
            FillCircleAlpha(sunX, sunY, 14, rwRGBAto565(lighting.sunCoronaColor), 115);
            FillCircle(sunX, sunY, 7, rwRGBAto565(lighting.sunCoreColor));
        }
    }

    /* 3. Distant Vinewood Hills & Downtown Los Santos Skyline (Maze Bank / US Bank Tower!) */
    uint16_t hillCol = rwRGB565(
        (uint8_t)(br * 0.50f + tr * 0.18f),
        (uint8_t)(bg * 0.48f + tg * 0.18f),
        (uint8_t)(bb * 0.52f + tb * 0.22f)
    );
    uint16_t bldgCol = rwRGB565(
        (uint8_t)(br * 0.36f + tr * 0.16f),
        (uint8_t)(bg * 0.36f + tg * 0.16f),
        (uint8_t)(bb * 0.42f + tb * 0.22f)
    );
    uint16_t winCol = rwRGB565(255, 224, 152);
    bool isEvening = (lighting.skyTopColor.blue < 100);

    if (horRow > 10 && horRow < FB_HEIGHT + 20) {
        /* Rolling Mulholland / Vinewood hills ridge along horizon */
        for (int32_t x = 0; x < FB_WIDTH; ++x) {
            float ang = (float)(x - yawPx) * 0.015f;
            int32_t h = (int32_t)(7.0f + 5.5f * sinf(ang) + 3.0f * cosf(ang * 2.3f));
            int32_t y0 = clampi(horRow - h, 0, FB_HEIGHT - 1);
            int32_t y1 = clampi(horRow + 1, 0, FB_HEIGHT - 1);
            for (int32_t y = y0; y <= y1; ++y) {
                s_backBuf[y * FB_WIDTH + x] = hillCol;
            }
        }

        /* Iconic Downtown Los Santos Towers (US Bank / Maze Bank Tower + cluster to NW!) */
        static const int16_t towers[11][3] = {
            /* {worldX_px, width, height} */
            { 82, 10, 20}, { 94, 13, 30}, {109, 12, 46}, /* US Bank / Maze Bank cylindrical tower! */
            {123, 14, 34}, {139, 11, 24}, {152, 10, 18},
            {440, 14, 22}, {458, 12, 28}, {474, 16, 20},
            {690, 12, 19}, {706, 15, 25}
        };
        for (int i = 0; i < 11; ++i) {
            int32_t bx = ((towers[i][0] + yawPx) % 960 + 960) % 960 - 60;
            int32_t bw = towers[i][1];
            int32_t bh = towers[i][2];
            if (bx + bw < 0 || bx >= FB_WIDTH) continue;
            FillRect(bx, horRow - bh, bw, bh + 1, bldgCol);
            if (i == 2) {
                /* Maze Bank stepped crown + spire! */
                FillRect(bx + 2, horRow - bh - 5, bw - 4, 5, bldgCol);
                FillRect(bx + bw/2, horRow - bh - 11, 1, 6, bldgCol);
            }
            if (isEvening) {
                for (int32_t wy = horRow - bh + 4; wy < horRow - 4; wy += 5) {
                    for (int32_t wx = bx + 2; wx < bx + bw - 2; wx += 4) {
                        if (((wx * 7 + wy * 13) & 3) == 0) PutPixel(wx, wy, winCol);
                    }
                }
            }
        }
    }
}

/* ============================================================================
 * ITCM Hot-Path Triangle Rasterizer (Exact 1/z Depth + Alpha Cutout + 8px Span)
 * ============================================================================ */
static inline ScreenVertex projectClipVert(const ClipVertex& cv, const RwCamera& cam) {
    ScreenVertex sv;
    float invZ = 1.0f / cv.z;
    sv.sx   = (float)FB_WIDTH * 0.5f + cv.x * invZ * cam.projScaleX;
    sv.sy   = (float)FB_HEIGHT * 0.5f - cv.y * invZ * cam.projScaleY;
    sv.invZ = invZ;
    /* Exact screen-space-linear hyperbolic depth (1 - near/z): ZERO road Z-fighting! */
    float hypZ = 1.0f - (cam.nearPlane * invZ);
    sv.zDepth = clampf(hypZ, 0.0f, 1.0f) * 65534.0f;
    sv.u = cv.u;
    sv.v = cv.v;
    sv.r = cv.r;
    sv.g = cv.g;
    sv.b = cv.b;
    return sv;
}

GTA_ITCM_FUNC static void rasterizeTriangleITCM(
    const ScreenVertex& a, const ScreenVertex& b, const ScreenVertex& c,
    const RwRaster* tex, bool depthWrite, bool alphaCutout, uint32_t* pixelsOut)
{
    float minXf = a.sx; if (b.sx < minXf) minXf = b.sx; if (c.sx < minXf) minXf = c.sx;
    float maxXf = a.sx; if (b.sx > maxXf) maxXf = b.sx; if (c.sx > maxXf) maxXf = c.sx;
    float minYf = a.sy; if (b.sy < minYf) minYf = b.sy; if (c.sy < minYf) minYf = c.sy;
    float maxYf = a.sy; if (b.sy > maxYf) maxYf = b.sy; if (c.sy > maxYf) maxYf = c.sy;

    int32_t minX = clampi((int32_t)floorf(minXf), 0, FB_WIDTH - 1);
    int32_t maxX = clampi((int32_t)ceilf(maxXf),  0, FB_WIDTH - 1);
    int32_t minY = clampi((int32_t)floorf(minYf), 0, FB_HEIGHT - 1);
    int32_t maxY = clampi((int32_t)ceilf(maxYf),  0, FB_HEIGHT - 1);
    if (minX > maxX || minY > maxY) return;

    float area = (b.sx - a.sx) * (c.sy - a.sy) - (b.sy - a.sy) * (c.sx - a.sx);
    if (fabsf(area) < 0.25f) return;
    float invArea = 1.0f / area;

    float A0 = (b.sy - c.sy) * invArea, B0 = (c.sx - b.sx) * invArea;
    float A1 = (c.sy - a.sy) * invArea, B1 = (a.sx - c.sx) * invArea;

    float startX = (float)minX + 0.5f;
    float startY = (float)minY + 0.5f;

    float w0Row = ((b.sx - startX) * (c.sy - startY) - (b.sy - startY) * (c.sx - startX)) * invArea;
    float w1Row = ((c.sx - startX) * (a.sy - startY) - (c.sy - startY) * (a.sx - startX)) * invArea;

    float dz0 = a.zDepth - c.zDepth, dz1 = b.zDepth - c.zDepth;
    float dr0 = a.r - c.r, dr1 = b.r - c.r;
    float dg0 = a.g - c.g, dg1 = b.g - c.g;
    float db0 = a.b - c.b, db1 = b.b - c.b;

    float aInvZ = a.invZ, bInvZ = b.invZ, cInvZ = c.invZ;
    float di0 = aInvZ - cInvZ, di1 = bInvZ - cInvZ;
    float aUz = a.u * aInvZ, bUz = b.u * bInvZ, cUz = c.u * cInvZ;
    float aVz = a.v * aInvZ, bVz = b.v * bInvZ, cVz = c.v * cInvZ;
    float du0 = aUz - cUz, du1 = bUz - cUz;
    float dv0 = aVz - cVz, dv1 = bVz - cVz;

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

            int32_t x = minX;
            while (x <= maxX) {
                int32_t spanEnd = x + 7;
                if (spanEnd > maxX) spanEnd = maxX;
                int32_t spanLen = spanEnd - x;

                float recZ0 = 1.0f / iz;
                float u0 = uz * recZ0 * twF;
                float v0 = vz * recZ0 * thF;
                float duStep = 0.0f, dvStep = 0.0f;
                if (spanLen > 0) {
                    float fLen = (float)spanLen;
                    float recZ1 = 1.0f / (iz + dIZdx * fLen);
                    float u1 = (uz + dUZdx * fLen) * recZ1 * twF;
                    float v1 = (vz + dVZdx * fLen) * recZ1 * thF;
                    float invLen = 1.0f / fLen;
                    duStep = (u1 - u0) * invLen;
                    dvStep = (v1 - v0) * invLen;
                }

                float cu = u0, cv = v0;
                for (; x <= spanEnd; ++x) {
                    if (w0 >= 0.0f && w1 >= 0.0f && (w0 + w1) <= 1.0f) {
                        uint16_t zi = (uint16_t)clampi((int32_t)z, 0, 65534);
                        if (zi < zbRow[x]) {
                            uint32_t tu = ((uint32_t)(int32_t)cu) & twMask;
                            uint32_t tv = ((uint32_t)(int32_t)cv) & thMask;
                            uint16_t texel = texPix[(tv << tShift) | tu];
                            if (!alphaCutout || texel != COLORKEY_TRANSPARENT) {
                                if (depthWrite) zbRow[x] = zi;
                                uint32_t lr = (uint32_t)clampi((int32_t)r,  0, 255);
                                uint32_t lg = (uint32_t)clampi((int32_t)g,  0, 255);
                                uint32_t lb = (uint32_t)clampi((int32_t)bl, 0, 255);
                                fbRow[x] = modulateRGB565(texel, lr, lg, lb);
                                drawn++;
                            }
                        }
                    }
                    w0 += A0; w1 += A1;
                    z  += dZdx;
                    r  += dRdx; g += dGdx; bl += dBdx;
                    iz += dIZdx; uz += dUZdx; vz += dVZdx;
                    cu += duStep; cv += dvStep;
                }
            }
            w0Row += B0;
            w1Row += B1;
        }
    } else {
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
    return {
        a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
        a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t,
        a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t
    };
}

static void submitClippedTriangle(const ClipVertex& v0, const ClipVertex& v1, const ClipVertex& v2,
                                  const RwCamera& cam, const RwRaster* tex,
                                  bool doubleSided, bool depthWrite, bool alphaCutout) {
    s_stats.submittedTris++;
    const float zNear = cam.nearPlane;
    const float zFar  = cam.farPlane;
    if (v0.z > zFar && v1.z > zFar && v2.z > zFar) return;

    ClipVertex inV[3] = {v0, v1, v2};
    ClipVertex outV[4];
    int outCnt = 0;

    for (int i = 0; i < 3; ++i) {
        const ClipVertex& cur = inV[i];
        const ClipVertex& nxt = inV[(i + 1) % 3];
        bool curIn = (cur.z >= zNear);
        bool nxtIn = (nxt.z >= zNear);
        if (curIn) outV[outCnt++] = cur;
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
    for (int i = 0; i < outCnt; ++i) sv[i] = projectClipVert(outV[i], cam);

    for (int t = 1; t < outCnt - 1; ++t) {
        const ScreenVertex& a = sv[0];
        const ScreenVertex& b = sv[t];
        const ScreenVertex& c = sv[t + 1];
        float cross = (b.sx - a.sx) * (c.sy - a.sy) - (b.sy - a.sy) * (c.sx - a.sx);
        if (!doubleSided && cross >= 0.0f) continue;
        s_stats.rasterizedTris++;
        rasterizeTriangleITCM(a, b, c, tex, depthWrite, alphaCutout, &s_stats.pixelsDrawn);
    }
}

void RenderGeometry(const RpGeometry& geom,
                    const RwMatrix& worldMat,
                    const RwCamera& cam,
                    const RwRenderLighting& lighting,
                    const RwRGBA* tintOverride) {
    s_stats.submittedMeshes++;

    RwV3d wsCenter{
        worldMat.pos.x + geom.boundingSphere.center.x,
        worldMat.pos.y + geom.boundingSphere.center.y,
        worldMat.pos.z + geom.boundingSphere.center.z
    };

    float vz = wsCenter.x * cam.viewMatrix.at.x + wsCenter.y * cam.viewMatrix.at.y +
               wsCenter.z * cam.viewMatrix.at.z + cam.viewMatrix.pos.z;
    float rad = geom.boundingSphere.radius;
    if (vz + rad < cam.nearPlane || vz - rad > cam.farPlane) {
        s_stats.culledMeshes++;
        return;
    }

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

    for (uint16_t i = 0; i < numV; ++i) {
        const RwV3d& lv = geom.vertices[i];
        float wx = lv.x * worldMat.right.x + lv.y * worldMat.up.x + lv.z * worldMat.at.x + worldMat.pos.x;
        float wy = lv.x * worldMat.right.y + lv.y * worldMat.up.y + lv.z * worldMat.at.y + worldMat.pos.y;
        float wz = lv.x * worldMat.right.z + lv.y * worldMat.up.z + lv.z * worldMat.at.z + worldMat.pos.z;

        ClipVertex& cv = s_xformCache[i];
        cv.x = wx * cam.viewMatrix.right.x + wy * cam.viewMatrix.right.y + wz * cam.viewMatrix.right.z + cam.viewMatrix.pos.x;
        cv.y = wx * cam.viewMatrix.up.x    + wy * cam.viewMatrix.up.y    + wz * cam.viewMatrix.up.z    + cam.viewMatrix.pos.y;
        cv.z = wx * cam.viewMatrix.at.x    + wy * cam.viewMatrix.at.y    + wz * cam.viewMatrix.at.z    + cam.viewMatrix.pos.z;

        if (geom.texCoords) { cv.u = geom.texCoords[i].x; cv.v = geom.texCoords[i].y; }
        else                { cv.u = 0.0f; cv.v = 0.0f; }

        float ndl = 0.55f;
        if (geom.normals) {
            const RwV3d& ln = geom.normals[i];
            float wnx = ln.x * worldMat.right.x + ln.y * worldMat.up.x + ln.z * worldMat.at.x;
            float wny = ln.x * worldMat.right.y + ln.y * worldMat.up.y + ln.z * worldMat.at.y;
            float wnz = ln.x * worldMat.right.z + ln.y * worldMat.up.z + ln.z * worldMat.at.z;
            /* Hemispherical wrap lighting (PS2 GTA:SA warm wrap shading so shadows aren't pitch black!) */
            float rawDot = wnx * lighting.sunDirection.x + wny * lighting.sunDirection.y + wnz * lighting.sunDirection.z;
            ndl = clampf(rawDot * 0.78f + 0.22f, 0.0f, 1.0f);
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

    for (uint16_t t = 0; t < geom.numTriangles; ++t) {
        const RpTriangle& tri = geom.triangles[t];
        uint16_t i0 = tri.vertIndex[0], i1 = tri.vertIndex[1], i2 = tri.vertIndex[2];
        if (i0 >= numV || i1 >= numV || i2 >= numV) continue;

        const RpMaterial* mat = (geom.materials && tri.matIndex < geom.numMaterials)
            ? &geom.materials[tri.matIndex] : nullptr;

        ClipVertex c0 = s_xformCache[i0], c1 = s_xformCache[i1], c2 = s_xformCache[i2];
        const RwRaster* raster = (mat && mat->texture) ? mat->texture->raster : nullptr;
        bool unlit       = mat && ((mat->flags & 1u) != 0);
        bool doubleSided = mat && ((mat->flags & 2u) != 0);
        bool alphaCutout = mat && ((mat->flags & 4u) != 0);

        RwRGBA mcol = mat ? mat->color : RwRGBA{255, 255, 255, 255};
        if (tintOverride && tri.matIndex == 0) mcol = *tintOverride;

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

        submitClippedTriangle(c0, c1, c2, cam, raster, doubleSided, true, alphaCutout);
    }
}

void RenderWorldQuad(const RwV3d& p0, const RwV3d& p1, const RwV3d& p2, const RwV3d& p3,
                     RwRGBA color, const RwCamera& cam, const RwRenderLighting&, bool depthWrite) {
    auto xform = [&](const RwV3d& p) -> ClipVertex {
        return {
            p.x * cam.viewMatrix.right.x + p.y * cam.viewMatrix.right.y + p.z * cam.viewMatrix.right.z + cam.viewMatrix.pos.x,
            p.x * cam.viewMatrix.up.x    + p.y * cam.viewMatrix.up.y    + p.z * cam.viewMatrix.up.z    + cam.viewMatrix.pos.y,
            p.x * cam.viewMatrix.at.x    + p.y * cam.viewMatrix.at.y    + p.z * cam.viewMatrix.at.z    + cam.viewMatrix.pos.z,
            0.0f, 0.0f, (float)color.red, (float)color.green, (float)color.blue
        };
    };
    ClipVertex c0 = xform(p0), c1 = xform(p1), c2 = xform(p2), c3 = xform(p3);
    submitClippedTriangle(c0, c1, c2, cam, nullptr, true, depthWrite, false);
    submitClippedTriangle(c0, c2, c3, cam, nullptr, true, depthWrite, false);
}

void EndFrame() {
    s_stats.renderCycles = stm32h7_get_cycles() - s_frameStartCycles;
    uint16_t* tmp = s_frontBuf;
    s_frontBuf = s_backBuf;
    s_backBuf  = tmp;
    stm32h7_ltdc_set_fb((uint32_t)(uintptr_t)s_frontBuf);
}

uint16_t* GetBackBuffer()  { return s_backBuf; }
uint16_t* GetFrontBuffer() { return s_frontBuf; }
const RwRenderStats& GetStats() { return s_stats; }

/* ============================================================================
 * 2D HUD Primitives (RGB565)
 * ============================================================================ */
void PutPixel(int32_t x, int32_t y, uint16_t color) {
    if ((uint32_t)x < FB_WIDTH && (uint32_t)y < FB_HEIGHT) s_backBuf[y * FB_WIDTH + x] = color;
}

void FillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    int32_t x0 = clampi(x, 0, FB_WIDTH),  y0 = clampi(y, 0, FB_HEIGHT);
    int32_t x1 = clampi(x + w, 0, FB_WIDTH), y1 = clampi(y + h, 0, FB_HEIGHT);
    int32_t rw = x1 - x0, rh = y1 - y0;
    if (rw <= 0 || rh <= 0) return;
    if (rw * rh >= 64) {
        stm32h7_dma2d_fill16(s_backBuf + y0 * FB_WIDTH + x0, (uint16_t)rw, (uint16_t)rh, FB_WIDTH, color);
        return;
    }
    for (int32_t py = y0; py < y1; ++py) {
        uint16_t* row = s_backBuf + py * FB_WIDTH;
        for (int32_t px = x0; px < x1; ++px) row[px] = color;
    }
}

void FillRectAlpha(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color, uint8_t alpha8) {
    int32_t x0 = clampi(x, 0, FB_WIDTH),  y0 = clampi(y, 0, FB_HEIGHT);
    int32_t x1 = clampi(x + w, 0, FB_WIDTH), y1 = clampi(y + h, 0, FB_HEIGHT);
    for (int32_t py = y0; py < y1; ++py) {
        uint16_t* row = s_backBuf + py * FB_WIDTH;
        for (int32_t px = x0; px < x1; ++px) row[px] = blendRGB565(row[px], color, alpha8);
    }
}

void DrawRectOutline(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    FillRect(x, y, w, 1, color);
    FillRect(x, y + h - 1, w, 1, color);
    FillRect(x, y, 1, h, color);
    FillRect(x + w - 1, y, 1, h, color);
}

void DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color) {
    int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1), sx = (x0 < x1) ? 1 : -1;
    int32_t dy = -((y1 > y0) ? (y1 - y0) : (y0 - y1)), sy = (y0 < y1) ? 1 : -1;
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
                if ((uint32_t)px < FB_WIDTH) row[px] = blendRGB565(row[px], color, alpha8);
            }
        }
    }
}

void DrawStar5(int32_t cx, int32_t cy, int32_t r, uint16_t fillCol, uint16_t borderCol) {
    /* Crisp 5-pointed GTA:SA Wanted Star bitmap pattern (9x9) */
    static const uint16_t mask[9] = {
        0b000010000,
        0b000111000,
        0b111111111,
        0b011111110,
        0b001111100,
        0b011111110,
        0b011000110,
        0b110000011,
        0b000000000
    };
    (void)r;
    /* 1px black outline */
    for (int dy = -4; dy <= 4; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            if (mask[dy + 4] & (1u << (8 - (dx + 4)))) {
                PutPixel(cx + dx - 1, cy + dy, borderCol);
                PutPixel(cx + dx + 1, cy + dy, borderCol);
                PutPixel(cx + dx, cy + dy - 1, borderCol);
                PutPixel(cx + dx, cy + dy + 1, borderCol);
            }
        }
    }
    for (int dy = -4; dy <= 4; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            if (mask[dy + 4] & (1u << (8 - (dx + 4)))) {
                PutPixel(cx + dx, cy + dy, fillCol);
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
                if (scale == 1) PutPixel(x + col, y + row, color);
                else            FillRect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

void DrawString(int32_t x, int32_t y, const char* s, uint16_t color, int32_t scale, bool dropShadow) {
    int32_t cx = x;
    while (*s) {
        if (dropShadow) DrawChar5x7(cx + scale, y + scale, *s, 0x0000, scale);
        DrawChar5x7(cx, y, *s, color, scale);
        cx += 6 * scale;
        s++;
    }
}

void DrawStringOutlined(int32_t x, int32_t y, const char* s, uint16_t color, int32_t scale) {
    /* Authentic GTA:SA thick black-outlined HUD typography! */
    int32_t cx = x;
    while (*s) {
        DrawChar5x7(cx - 1, y,     *s, 0x0000, scale);
        DrawChar5x7(cx + 1, y,     *s, 0x0000, scale);
        DrawChar5x7(cx,     y - 1, *s, 0x0000, scale);
        DrawChar5x7(cx,     y + 1, *s, 0x0000, scale);
        DrawChar5x7(cx + 1, y + 1, *s, 0x0000, scale);
        DrawChar5x7(cx,     y,     *s, color,  scale);
        cx += 6 * scale;
        s++;
    }
}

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
            uint8_t tr = (uint8_t)(((top >> 11) & 0x1Fu) << 3), tg = (uint8_t)(((top >> 5) & 0x3Fu) << 2), tb = (uint8_t)((top & 0x1Fu) << 3);
            uint8_t br = (uint8_t)(((bot >> 11) & 0x1Fu) << 3), bg = (uint8_t)(((bot >> 5) & 0x3Fu) << 2), bb = (uint8_t)((bot & 0x1Fu) << 3);
            uart_puts("\x1b[38;2;"); put_u8_dec(tr); uart_putc(';'); put_u8_dec(tg); uart_putc(';'); put_u8_dec(tb);
            uart_puts(";48;2;");     put_u8_dec(br); uart_putc(';'); put_u8_dec(bg); uart_putc(';'); put_u8_dec(bb);
            uart_putc('m');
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
