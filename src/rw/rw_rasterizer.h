#pragma once
/* ============================================================================
 * Cortex-M7 ITCM Software 3D Rasterizer & 2D ImGui/HUD Engine (240x160 RGB565)
 * - Double-buffered RGB565 framebuffers in AXI SRAM (0x24000000, LTDC-ready)
 * - Full 240x160 16-bit Z-buffer in zero-wait-state DTCM RAM (0x20000000)
 * - Perspective-correct near-plane clipper, Gouraud + TimeCycle lighting + fog
 * ============================================================================ */
#include "rwcore.h"

namespace rw {

static constexpr uint16_t FB_WIDTH  = 240;
static constexpr uint16_t FB_HEIGHT = 160;
static constexpr uint32_t FB_PIXELS = FB_WIDTH * FB_HEIGHT;

void Init();
void BeginFrame(const RwCamera& cam, const RwRenderLighting& lighting);
void RenderSkyAndSun(const RwCamera& cam, const RwRenderLighting& lighting);

/* Transform and render an RpGeometry with world transform matrix (M = model -> world) */
void RenderGeometry(const RpGeometry& geom,
                    const RwMatrix& worldMat,
                    const RwCamera& cam,
                    const RwRenderLighting& lighting,
                    const RwRGBA* tintOverride = nullptr);

/* Render a single world-space textured/colored quad (shadows, headlights, road decals) */
void RenderWorldQuad(const RwV3d& p0, const RwV3d& p1, const RwV3d& p2, const RwV3d& p3,
                     RwRGBA color, const RwCamera& cam, const RwRenderLighting& lighting,
                     bool depthWrite = false);

void EndFrame();

/* Direct backbuffer access */
uint16_t* GetBackBuffer();
uint16_t* GetFrontBuffer();
const RwRenderStats& GetStats();

/* 2D Immediate-mode HUD & Radar primitives (RGB565) */
void PutPixel(int32_t x, int32_t y, uint16_t color);
void FillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void FillRectAlpha(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color, uint8_t alpha8);
void DrawRectOutline(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);
void DrawCircleOutline(int32_t cx, int32_t cy, int32_t r, uint16_t color);
void FillCircle(int32_t cx, int32_t cy, int32_t r, uint16_t color);
void FillCircleAlpha(int32_t cx, int32_t cy, int32_t r, uint16_t color, uint8_t alpha8);
void DrawChar5x7(int32_t x, int32_t y, char ch, uint16_t color, int32_t scale = 1);
void DrawString(int32_t x, int32_t y, const char* s, uint16_t color, int32_t scale = 1, bool dropShadow = true);

/* Present frontbuffer to USART3 ANSI 24-bit terminal (works in stm32h7-emulator!) */
void PresentANSI(int32_t stepX = 3, int32_t stepY = 4);

/* Emit exact raw RGB565 frame over USART3 framed with markers for PNG capture */
void DumpFrameHexUART(const char* tag);

/* Camera matrix builder from GTA:SA basis (right, forward, up, pos) */
void BuildCameraViewMatrix(RwCamera& cam);

} // namespace rw
