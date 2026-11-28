/* ============================================================================
 * Ported from gta-reversed/source/game_sa/TimeCycle.cpp
 * Authentic GTA:SA Los Santos 8-time-slot atmosphere & sun arc interpolation
 * ============================================================================ */
#include "TimeCycle.h"
#include "game_sa/Core/General.h"
#include "upstream_compat/UpstreamBridge.h"

RwRenderLighting CTimeCycle::ms_lighting{};
uint32_t         CTimeCycle::ms_loadedDatSlots = 0;

/* Delegates directly to UNMODIFIED upstream gta-reversed Clock.cpp! */
void CGameClock::Initialise() {
    upstream_gtasa::ClockInit(1000u);
    upstream_gtasa::ClockSet(17, 15, 4);
    ms_nGameClockHours   = upstream_gtasa::ClockGetHours();
    ms_nGameClockMinutes = upstream_gtasa::ClockGetMinutes();
}

void CGameClock::SetGameClock(uint8_t h, uint8_t m) {
    upstream_gtasa::ClockSet(h % 24u, m % 60u, 4);
    ms_nGameClockHours   = upstream_gtasa::ClockGetHours();
    ms_nGameClockMinutes = upstream_gtasa::ClockGetMinutes();
}

void CGameClock::AdvanceOneHour() {
    SetGameClock((uint8_t)((ms_nGameClockHours + 1u) % 24u), ms_nGameClockMinutes);
}

void CGameClock::Update() {
    upstream_gtasa::ClockUpdate();
    ms_nGameClockHours   = upstream_gtasa::ClockGetHours();
    ms_nGameClockMinutes = upstream_gtasa::ClockGetMinutes();
}

const char* CWeather::GetWeatherName() {
    switch (NewWeatherType) {
        case WEATHER_EXTRASUNNY_LA: return "SUNNY LA";
        case WEATHER_SUNNY_SMOG_LA: return "SMOG LA";
        case WEATHER_CLOUDY_LA:     return "CLOUDY";
        case WEATHER_RAINY_LA:      return "RAINY";
        default: return "SUNNY";
    }
}

struct TimeSlotEntry {
    float  hour;
    RwRGBA amb;
    RwRGBA sun;
    RwRGBA skyTop;
    RwRGBA skyBot;
    RwRGBA sunCore;
    RwRGBA sunCorona;
    float  fogStart;
    float  farClip;
};

/* Authentic GTA:SA timecyc.dat Los Santos EXTRASUNNY_LA palette (overridden by real timecyc.dat on SDMMC1!) */
static TimeSlotEntry s_laSunnySlots[8] = {
    { 0.0f, { 26, 28, 42,255}, { 25, 30, 50,255}, {  8, 12, 28,255}, { 22, 26, 48,255}, { 60, 60, 80,255}, { 40, 40, 70,255}, 45.0f, 160.0f },
    { 5.0f, { 42, 40, 56,255}, { 80, 62, 55,255}, { 26, 38, 78,255}, {120, 82, 72,255}, {255,180,120,255}, {220,110, 65,255}, 50.0f, 170.0f },
    { 6.0f, { 68, 58, 56,255}, {165,120, 82,255}, { 52, 86,156,255}, {215,148, 96,255}, {255,215,150,255}, {255,140, 70,255}, 55.0f, 180.0f },
    { 7.0f, { 92, 86, 80,255}, {210,188,150,255}, { 44,112,208,255}, {195,185,155,255}, {255,245,205,255}, {255,205,130,255}, 65.0f, 195.0f },
    {12.0f, {118,116,108,255}, {235,222,190,255}, { 30,105,212,255}, {165,198,225,255}, {255,252,230,255}, {255,230,165,255}, 75.0f, 210.0f },
    {17.5f, {112, 92, 74,255}, {245,172, 95,255}, { 36, 78,162,255}, {242,158, 86,255}, {255,242,185,255}, {255,152, 62,255}, 60.0f, 195.0f },
    {20.0f, { 58, 46, 62,255}, {140, 82, 68,255}, { 28, 36, 86,255}, {182, 88, 72,255}, {255,155, 85,255}, {215, 78, 48,255}, 50.0f, 175.0f },
    {22.0f, { 30, 32, 48,255}, { 30, 34, 54,255}, { 10, 14, 34,255}, { 26, 30, 54,255}, { 60, 60, 80,255}, { 40, 40, 70,255}, 45.0f, 160.0f }
};

static float parseNum(const char*& p, const char* end, bool& ok) {
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    if (p >= end || (*p != '-' && *p != '+' && (*p < '0' || *p > '9'))) { ok = false; return 0.0f; }
    bool neg = false;
    if (*p == '-') { neg = true; ++p; } else if (*p == '+') ++p;
    float v = 0.0f;
    while (p < end && *p >= '0' && *p <= '9') { v = v * 10.0f + (float)(*p - '0'); ++p; }
    if (p < end && *p == '.') {
        ++p;
        float f = 0.1f;
        while (p < end && *p >= '0' && *p <= '9') { v += (float)(*p - '0') * f; f *= 0.1f; ++p; }
    }
    ok = true;
    return neg ? -v : v;
}

/* Genuine GTA:SA 1.0 US data/timecyc.dat parser (reads first 8 EXTRASUNNY_LA time slots!) */
uint32_t CTimeCycle::LoadFromTimecycDat(const char* text, size_t len) {
    if (!text || len == 0) return 0;
    const char* p = text;
    const char* end = text + len;
    uint32_t slot = 0;

    while (p < end && slot < 8) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
        if (p >= end) break;
        const char* lineEnd = p;
        while (lineEnd < end && *lineEnd != '\n') ++lineEnd;

        if (*p == '/' || *p == ';' || *p == '#') { p = lineEnd; continue; }

        /* Parse 29 standard GTA:SA timecyc.dat columns */
        const char* cur = p;
        bool ok = true;
        float vals[30]{};
        int count = 0;
        for (int i = 0; i < 29; ++i) {
            vals[i] = parseNum(cur, lineEnd, ok);
            if (!ok) break;
            count++;
        }
        if (count >= 28) {
            auto c8 = [](float x) -> uint8_t { return (uint8_t)(x < 0.0f ? 0 : (x > 255.0f ? 255 : (int)x)); };
            s_laSunnySlots[slot].amb       = { c8(vals[0]),  c8(vals[1]),  c8(vals[2]),  255 };
            /* vals[3..5] = AmbObj, vals[6..8] = Dir */
            s_laSunnySlots[slot].sun       = { c8(vals[6]),  c8(vals[7]),  c8(vals[8]),  255 };
            s_laSunnySlots[slot].skyTop    = { c8(vals[9]),  c8(vals[10]), c8(vals[11]), 255 };
            s_laSunnySlots[slot].skyBot    = { c8(vals[12]), c8(vals[13]), c8(vals[14]), 255 };
            s_laSunnySlots[slot].sunCore   = { c8(vals[15]), c8(vals[16]), c8(vals[17]), 255 };
            s_laSunnySlots[slot].sunCorona = { c8(vals[18]), c8(vals[19]), c8(vals[20]), 255 };
            /* vals[26] = FarClip, vals[27] = FogStart (clamped to crisp STM32H7 render range) */
            float farClp = vals[26];
            float fogSt  = vals[27];
            if (farClp >= 40.0f && farClp <= 1500.0f) s_laSunnySlots[slot].farClip = (farClp > 240.0f) ? 240.0f : farClp;
            if (fogSt  >= 5.0f  && fogSt  <= 600.0f)  s_laSunnySlots[slot].fogStart = (fogSt > 120.0f) ? 120.0f : fogSt;
            slot++;
        }
        p = lineEnd;
    }

    ms_loadedDatSlots = slot;
    if (slot > 0) Update();
    return slot;
}

static inline uint8_t lerpU8(uint8_t a, uint8_t b, float t) {
    return (uint8_t)((float)a + ((float)b - (float)a) * t);
}

static inline RwRGBA lerpRGBA(const RwRGBA& a, const RwRGBA& b, float t) {
    return { lerpU8(a.red, b.red, t), lerpU8(a.green, b.green, t), lerpU8(a.blue, b.blue, t), 255 };
}

void CTimeCycle::Initialise() {
    CGameClock::Initialise();
    CWeather::ForceWeatherNow(WEATHER_EXTRASUNNY_LA);
    Update();
}

void CTimeCycle::Update() {
    float curHour = (float)CGameClock::ms_nGameClockHours + (float)CGameClock::ms_nGameClockMinutes / 60.0f;

    /* Find surrounding time slots */
    int i0 = 7, i1 = 0;
    float t = 0.0f;
    for (int i = 0; i < 8; ++i) {
        int nxt = (i + 1) & 7;
        float h0 = s_laSunnySlots[i].hour;
        float h1 = (nxt == 0) ? 24.0f : s_laSunnySlots[nxt].hour;
        if (curHour >= h0 && curHour <= h1) {
            i0 = i;
            i1 = nxt;
            t = (h1 > h0) ? ((curHour - h0) / (h1 - h0)) : 0.0f;
            break;
        }
    }

    const TimeSlotEntry& a = s_laSunnySlots[i0];
    const TimeSlotEntry& b = s_laSunnySlots[i1];

    ms_lighting.ambientColor   = lerpRGBA(a.amb,       b.amb,       t);
    ms_lighting.sunColor       = lerpRGBA(a.sun,       b.sun,       t);
    ms_lighting.skyTopColor    = lerpRGBA(a.skyTop,    b.skyTop,    t);
    ms_lighting.skyBottomColor = lerpRGBA(a.skyBot,    b.skyBot,    t);
    ms_lighting.sunCoreColor   = lerpRGBA(a.sunCore,   b.sunCore,   t);
    ms_lighting.sunCoronaColor = lerpRGBA(a.sunCorona, b.sunCorona, t);
    ms_lighting.fogStart       = a.fogStart + (b.fogStart - a.fogStart) * t;
    ms_lighting.fogEnd         = a.farClip  + (b.farClip  - a.farClip)  * t;
    ms_lighting.directionalMult = 0.92f;

    /* Weather atmosphere modifiers (matching GTA:SA Los Santos smog/cloudy/rainy) */
    if (CWeather::NewWeatherType == WEATHER_SUNNY_SMOG_LA) {
        ms_lighting.skyBottomColor = lerpRGBA(ms_lighting.skyBottomColor, {235, 165, 92, 255}, 0.55f);
        ms_lighting.fogStart *= 0.65f;
        ms_lighting.fogEnd   *= 0.78f;
    } else if (CWeather::NewWeatherType == WEATHER_CLOUDY_LA) {
        ms_lighting.skyTopColor    = lerpRGBA(ms_lighting.skyTopColor,    {110, 122, 138, 255}, 0.65f);
        ms_lighting.skyBottomColor = lerpRGBA(ms_lighting.skyBottomColor, {160, 168, 176, 255}, 0.60f);
        ms_lighting.directionalMult = 0.50f;
    } else if (CWeather::NewWeatherType == WEATHER_RAINY_LA) {
        ms_lighting.skyTopColor    = lerpRGBA(ms_lighting.skyTopColor,    { 54,  62,  76, 255}, 0.80f);
        ms_lighting.skyBottomColor = lerpRGBA(ms_lighting.skyBottomColor, { 95, 104, 116, 255}, 0.75f);
        ms_lighting.ambientColor   = lerpRGBA(ms_lighting.ambientColor,   { 70,  78,  88, 255}, 0.55f);
        ms_lighting.directionalMult = 0.30f;
        ms_lighting.fogStart *= 0.50f;
        ms_lighting.fogEnd   *= 0.65f;
    }

    /* Sun trajectory across Los Santos sky (rises East +X at 6:00, sets West -X at 19:30) */
    float dayFrac = (curHour - 6.0f) / 13.5f;
    float sunAngle = dayFrac * GTA_PI;
    CVector sunDir(cosf(sunAngle), -0.35f, sinf(sunAngle));
    sunDir.Normalise();
    ms_lighting.sunDirection = sunDir;
}
