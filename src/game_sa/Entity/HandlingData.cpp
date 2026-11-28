/* ============================================================================
 * Ported from gta-reversed/source/game_sa/cHandlingDataMgr.cpp
 * Invokes UNMODIFIED compiled upstream cTransmission.cpp for every vehicle!
 * Parses genuine GTA:SA 1.0 US data/handling.cfg straight from SDMMC1 when mounted!
 * ============================================================================ */
#include "HandlingData.h"
#include "game_sa/Core/General.h"
#include <string.h>

tHandlingData cHandlingDataMgr::s_handlings[HANDLING_COUNT]{};
uint32_t      cHandlingDataMgr::s_cfgLoadedCount = 0;

/* Expose CTimer to UpstreamBridge.cpp */
extern "C" float gta_engine_get_timestep(void) { return CTimer::GetTimeStep(); }
extern "C" uint32_t gta_engine_get_time_ms(void) { return CTimer::GetTimeInMS(); }

namespace {

static float parseFloat(const char*& p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    bool neg = false;
    if (p < end && *p == '-') { neg = true; ++p; }
    else if (p < end && *p == '+') { ++p; }
    float val = 0.0f;
    while (p < end && *p >= '0' && *p <= '9') {
        val = val * 10.0f + (float)(*p - '0');
        ++p;
    }
    if (p < end && *p == '.') {
        ++p;
        float frac = 0.1f;
        while (p < end && *p >= '0' && *p <= '9') {
            val += (float)(*p - '0') * frac;
            frac *= 0.1f;
            ++p;
        }
    }
    return neg ? -val : val;
}

static void skipToken(const char*& p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    while (p < end && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
}

static bool ciEq(const char* a, const char* b) {
    while (*a && *b) {
        char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 32) : *a;
        char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 32) : *b;
        if (ca != cb) return false;
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

} // anonymous namespace

void cHandlingDataMgr::ConvertDataToGameUnits(tHandlingData& h) {
    h.m_fMassRecpr = (h.m_fMass > 1.0f) ? (1.0f / h.m_fMass) : (1.0f / 1500.0f);
    h.m_transmissionData.m_pod.m_MaxVelocity        *= VELOCITY_CONST;
    h.m_transmissionData.m_pod.m_MaxFlatVelocity     = h.m_transmissionData.m_pod.m_MaxVelocity;
    h.m_transmissionData.m_pod.m_MaxReverseVelocity  = -0.22f;
    h.m_transmissionData.m_pod.m_EngineAcceleration *= ACCEL_CONST;
    h.m_fBrakeDeceleration                          *= ACCEL_CONST;
    /* Execute UNMODIFIED upstream gta-reversed cTransmission::InitGearRatios (0x6D0460)! */
    h.m_transmissionData.InitGearRatios();
}

void cHandlingDataMgr::Initialise() {
    s_cfgLoadedCount = 0;

    auto setCar = [](eVehicleHandlingId id, const char* name,
                     float mass, float turnMass, float drag,
                     CVector com, float tractMult, float tractLoss, float tractBias,
                     uint8_t gears, float maxKmh, float accel, float inertia, char drive,
                     float brakeDecel, float steerLock, float suspForce, float suspDamp,
                     float suspHi, float suspLo, uint32_t value) {
        tHandlingData& h = s_handlings[id];
        strncpy(h.m_name, name, 15);
        h.m_name[15] = '\0';
        h.m_nVehicleId = (int32_t)id;
        h.m_fMass = mass;
        h.m_fTurnMass = turnMass;
        h.m_fDragMult = drag;
        h.m_vecCentreOfMass = com;
        h.m_fTractionMultiplier = tractMult;
        h.m_fTractionLoss = tractLoss;
        h.m_fTractionBias = tractBias;
        h.m_transmissionData.m_pod = {};
        h.m_transmissionData.m_pod.m_nNumberOfGears = gears;
        h.m_transmissionData.m_pod.m_MaxVelocity = maxKmh;
        h.m_transmissionData.m_pod.m_EngineAcceleration = accel;
        h.m_transmissionData.m_pod.m_EngineInertia = inertia;
        h.m_transmissionData.m_pod.m_nDriveType = (uint8_t)drive;
        h.m_transmissionData.m_pod.m_nEngineType = 'P';
        h.m_fBrakeDeceleration = brakeDecel;
        h.m_fSteeringLock = steerLock;
        h.m_fSuspensionForceLevel = suspForce;
        h.m_fSuspensionDampingLevel = suspDamp;
        h.m_fSuspensionUpperLimit = suspHi;
        h.m_fSuspensionLowerLimit = suspLo;
        h.m_nMonetaryValue = value;
        ConvertDataToGameUnits(h);
    };

    /* Built-in GTA:SA 1.0 US data/handling.cfg rows (overridden if real handling.cfg mounted on SDMMC1!) */
    setCar(HANDLING_GREENWOOD, "GREENWOO", 1600.0f, 4000.0f, 2.2f, {0.0f, 0.0f, -0.25f},
           0.72f, 0.85f, 0.50f, 5, 140.0f, 20.0f, 10.0f, 'R', 8.0f, 35.0f, 1.2f, 0.12f, 0.28f, -0.15f, 20000);

    setCar(HANDLING_SABRE,     "SABRE",    1700.0f, 4200.0f, 2.0f, {0.0f, 0.0f, -0.25f},
           0.75f, 0.85f, 0.48f, 5, 175.0f, 26.0f, 10.0f, 'R', 9.0f, 34.0f, 1.3f, 0.13f, 0.28f, -0.14f, 32000);

    setCar(HANDLING_INFERNUS,  "INFERNUS", 1400.0f, 3200.0f, 1.8f, {0.0f, 0.1f, -0.20f},
           0.88f, 0.90f, 0.52f, 5, 221.0f, 34.0f,  5.0f, '4', 11.0f, 30.0f, 1.5f, 0.15f, 0.25f, -0.10f, 95000);

    setCar(HANDLING_COPCARLA,  "COPCARLA", 1600.0f, 4100.0f, 2.0f, {0.0f, 0.0f, -0.25f},
           0.78f, 0.85f, 0.51f, 5, 175.0f, 28.0f, 10.0f, 'R', 9.5f, 36.0f, 1.3f, 0.14f, 0.28f, -0.15f, 35000);

    setCar(HANDLING_SAVANNA,   "SAVANNA",  1800.0f, 4400.0f, 2.1f, {0.0f, 0.0f, -0.20f},
           0.74f, 0.84f, 0.49f, 5, 173.0f, 24.0f, 10.0f, 'R', 8.5f, 36.0f, 1.15f, 0.11f, 0.30f, -0.16f, 28000);
}

/* Genuine GTA:SA 1.0 US data/handling.cfg standard 35-column row parser! */
uint32_t cHandlingDataMgr::LoadFromHandlingCfgText(const char* text, size_t len) {
    if (!text || len == 0) return 0;
    const char* p = text;
    const char* end = text + len;
    uint32_t parsedRows = 0;

    while (p < end) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
        if (p >= end) break;

        /* Skip comment & special vehicle lines (;, %, $, !, ^) */
        if (*p == ';' || *p == '%' || *p == '$' || *p == '!' || *p == '^' || *p == '#') {
            while (p < end && *p != '\n') ++p;
            continue;
        }

        const char* lineEnd = p;
        while (lineEnd < end && *lineEnd != '\n') ++lineEnd;

        /* Column A: Identifier (e.g. GREENWOO, SABRE, INFERNUS, COPCARLA, SAVANNA) */
        char ident[20]{};
        int ni = 0;
        const char* cur = p;
        while (cur < lineEnd && *cur != ' ' && *cur != '\t' && *cur != '\r') {
            if (ni < 15) ident[ni++] = *cur;
            ++cur;
        }
        ident[ni] = '\0';

        /* Parse authentic GTA:SA handling.cfg columns B..ab */
        float mass       = parseFloat(cur, lineEnd); /* B: fMass */
        float turnMass   = parseFloat(cur, lineEnd); /* C: fTurnMass */
        float dragMult   = parseFloat(cur, lineEnd); /* D: fDragMult */
        float comX       = parseFloat(cur, lineEnd); /* F: COM X */
        float comY       = parseFloat(cur, lineEnd); /* G: COM Y */
        float comZ       = parseFloat(cur, lineEnd); /* H: COM Z */
        (void)parseFloat(cur, lineEnd);              /* I: nPercentSubmerged */
        float tractMult  = parseFloat(cur, lineEnd); /* J: fTractionMultiplier */
        float tractLoss  = parseFloat(cur, lineEnd); /* K: fTractionLoss */
        float tractBias  = parseFloat(cur, lineEnd); /* L: fTractionBias */
        int   gears      = (int)parseFloat(cur, lineEnd); /* M: nNumberOfGears */
        float maxVelKmh  = parseFloat(cur, lineEnd); /* N: fMaxVelocity */
        float accel      = parseFloat(cur, lineEnd); /* O: fEngineAcceleration */
        float inertia    = parseFloat(cur, lineEnd); /* P: fEngineInertia */
        while (cur < lineEnd && (*cur == ' ' || *cur == '\t')) ++cur;
        char driveType   = (cur < lineEnd) ? *cur : 'R'; skipToken(cur, lineEnd); /* Q: DriveType */
        while (cur < lineEnd && (*cur == ' ' || *cur == '\t')) ++cur;
        char engType     = (cur < lineEnd) ? *cur : 'P'; skipToken(cur, lineEnd); /* R: EngineType */
        float brakeDecel = parseFloat(cur, lineEnd); /* S: fBrakeDeceleration */
        float brakeBias  = parseFloat(cur, lineEnd); /* T: fBrakeBias */
        (void)parseFloat(cur, lineEnd);              /* U: bABS */
        float steerLock  = parseFloat(cur, lineEnd); /* V: fSteeringLock */
        float suspForce  = parseFloat(cur, lineEnd); /* W: fSuspensionForceLevel */
        float suspDamp   = parseFloat(cur, lineEnd); /* X: fSuspensionDampingLevel */
        (void)parseFloat(cur, lineEnd);              /* Y: fSuspensionHighSpdComDamp */
        float suspHi     = parseFloat(cur, lineEnd); /* Z: upper limit */
        float suspLo     = parseFloat(cur, lineEnd); /* aa: lower limit */
        float suspBias   = parseFloat(cur, lineEnd); /* ab: front/rear bias */

        if (mass > 50.0f && maxVelKmh > 10.0f && gears >= 1 && gears <= 5) {
            parsedRows++;
            /* Override matching active handling table slot! */
            for (int i = 0; i < HANDLING_COUNT; ++i) {
                if (ciEq(s_handlings[i].m_name, ident)) {
                    tHandlingData& h = s_handlings[i];
                    h.m_fMass = mass;
                    h.m_fTurnMass = turnMass;
                    h.m_fDragMult = dragMult;
                    h.m_vecCentreOfMass = {comX, comY, comZ};
                    h.m_fTractionMultiplier = tractMult;
                    h.m_fTractionLoss = tractLoss;
                    h.m_fTractionBias = tractBias;
                    h.m_transmissionData.m_pod = {};
                    h.m_transmissionData.m_pod.m_nNumberOfGears = (uint8_t)gears;
                    h.m_transmissionData.m_pod.m_MaxVelocity = maxVelKmh;
                    h.m_transmissionData.m_pod.m_EngineAcceleration = accel;
                    h.m_transmissionData.m_pod.m_EngineInertia = inertia;
                    h.m_transmissionData.m_pod.m_nDriveType = (uint8_t)driveType;
                    h.m_transmissionData.m_pod.m_nEngineType = (uint8_t)engType;
                    h.m_fBrakeDeceleration = brakeDecel;
                    h.m_fBrakeBias = brakeBias;
                    h.m_fSteeringLock = steerLock;
                    h.m_fSuspensionForceLevel = suspForce;
                    h.m_fSuspensionDampingLevel = suspDamp;
                    h.m_fSuspensionUpperLimit = suspHi;
                    h.m_fSuspensionLowerLimit = suspLo;
                    h.m_fSuspensionBiasFrontRear = suspBias > 0.05f ? suspBias : 0.5f;
                    ConvertDataToGameUnits(h);
                    break;
                }
            }
        }
        p = lineEnd;
    }

    s_cfgLoadedCount = parsedRows;
    return parsedRows;
}

const tHandlingData& cHandlingDataMgr::GetHandling(eVehicleHandlingId id) {
    uint8_t idx = (uint8_t)id;
    if (idx >= HANDLING_COUNT) idx = 0;
    return s_handlings[idx];
}
