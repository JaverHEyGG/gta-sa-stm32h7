#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/TimeCycle.h, Clock.h & Weather.h
 * Authentic 8-slot Los Santos TimeCycle (EXTRASUNNY_LA, SMOG_LA, CLOUDY, RAINY)
 * ============================================================================ */
#include "rwcore.h"
#include "game_sa/Core/Vector.h"

enum eWeatherType : uint8_t {
    WEATHER_EXTRASUNNY_LA = 0,
    WEATHER_SUNNY_SMOG_LA = 1,
    WEATHER_CLOUDY_LA     = 2,
    WEATHER_RAINY_LA      = 3,
    WEATHER_COUNT
};

class CGameClock {
public:
    static inline uint8_t  ms_nGameClockHours   = 17;
    static inline uint8_t  ms_nGameClockMinutes = 15;

    static void Initialise();
    static void SetGameClock(uint8_t h, uint8_t m);
    static void AdvanceOneHour();
    static void Update();
};

class CWeather {
public:
    static inline eWeatherType OldWeatherType = WEATHER_EXTRASUNNY_LA;
    static inline eWeatherType NewWeatherType = WEATHER_EXTRASUNNY_LA;
    static inline float        InterpolationValue = 0.0f;

    static void ForceWeatherNow(eWeatherType w) {
        OldWeatherType = w;
        NewWeatherType = w;
        InterpolationValue = 0.0f;
    }

    static void CycleWeather() {
        eWeatherType nxt = (eWeatherType)(((uint8_t)NewWeatherType + 1u) % WEATHER_COUNT);
        ForceWeatherNow(nxt);
    }

    static const char* GetWeatherName();
};

class CTimeCycle {
public:
    static void Initialise();
    static uint32_t LoadFromTimecycDat(const char* text, size_t len);
    static void Update();
    static const RwRenderLighting& GetLighting() { return ms_lighting; }
    static uint32_t GetLoadedDatSlots() { return ms_loadedDatSlots; }

private:
    static RwRenderLighting ms_lighting;
    static uint32_t         ms_loadedDatSlots;
};
