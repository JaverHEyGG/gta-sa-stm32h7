/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Scripts/TheScripts.cpp & RunningScript.cpp
 * Real GTA:SA SCM Bytecode VM + Compiled Grove Street Main Script in D3 SRAM4
 * ============================================================================ */
#include "TheScripts.h"
#include "game_sa/Core/General.h"
#include "game_sa/World/World.h"
#include "game_sa/World/ModelInfo.h"
#include "game_sa/World/TimeCycle.h"
#include "game_sa/HUD/Hud.h"
#include "stm32h7_hal.h"
#include <string.h>

/* Place SCM ScriptSpace & threads in STM32H743 D3 SRAM4 (64 KB) */
GTA_RAM_D3 static int32_t        s_globalVars[CTheScripts::MAX_GLOBAL_VARS];
GTA_RAM_D3 static CRunningScript s_threads[CTheScripts::MAX_THREADS];
GTA_RAM_D3 static uint8_t        s_mainScmBytecode[512];
static uint32_t                  s_scmSize = 0;

/* Compact SCM bytecode assembler helper (emits authentic GTA:SA binary format!) */
struct ScmEmitter {
    uint8_t* buf;
    uint32_t pos = 0;

    void u8(uint8_t v)  { buf[pos++] = v; }
    void u16(uint16_t v){ buf[pos++] = (uint8_t)(v & 0xFFu); buf[pos++] = (uint8_t)(v >> 8); }
    void i32(int32_t v) { memcpy(buf + pos, &v, 4); pos += 4; }
    void f32(float v)   { memcpy(buf + pos, &v, 4); pos += 4; }

    void op(uint16_t opcode) { u16(opcode); }
    void pInt8(int8_t v)     { u8(SCRIPT_PARAM_INT8); u8((uint8_t)v); }
    void pInt16(int16_t v)   { u8(SCRIPT_PARAM_INT16); u16((uint16_t)v); }
    void pInt32(int32_t v)   { u8(SCRIPT_PARAM_INT32); i32(v); }
    void pFloat(float v)     { u8(SCRIPT_PARAM_FLOAT); f32(v); }
    void pStr(const char* s) {
        size_t len = strlen(s);
        if (len > 48) len = 48;
        u8(SCRIPT_PARAM_PASCAL_STRING);
        u8((uint8_t)len);
        memcpy(buf + pos, s, len);
        pos += (uint32_t)len;
    }
};

static void assembleGroveStreetScm() {
    ScmEmitter e{s_mainScmBytecode, 0};

    /* 00C0: SET_TIME_OF_DAY 17 15 (iconic golden Los Santos afternoon) */
    e.op(COMMAND_SET_TIME_OF_DAY); e.pInt8(17); e.pInt8(15);

    /* 01B6: FORCE_WEATHER_NOW 0 (EXTRASUNNY_LA) */
    e.op(COMMAND_FORCE_WEATHER_NOW); e.pInt8(WEATHER_EXTRASUNNY_LA);

    /* 00A5: CREATE_CAR GREENWOOD (492) parked on Grove Street cul-de-sac right ahead of CJ! */
    e.op(COMMAND_CREATE_CAR); e.pInt16(MODEL_CAR_SEDAN);
    e.pFloat(0.2f); e.pFloat(-4.8f); e.pFloat(0.65f); e.pFloat(1.35f);

    /* 00A5: CREATE_CAR SABRE (475) red muscle car on West side of ring */
    e.op(COMMAND_CREATE_CAR); e.pInt16(MODEL_CAR_SPORTS);
    e.pFloat(-11.2f); e.pFloat(6.0f); e.pFloat(0.65f); e.pFloat(-1.15f);

    /* 00A5: CREATE_CAR INFERNUS (411) gold supercar parked near Ryder's house */
    e.op(COMMAND_CREATE_CAR); e.pInt16(MODEL_CAR_INFERNUS);
    e.pFloat(10.8f); e.pFloat(7.5f); e.pFloat(0.65f); e.pFloat(2.40f);

    /* 00A5: CREATE_CAR COPCARLA (596) LAPD traffic cruiser on Ganton Ave */
    e.op(COMMAND_CREATE_CAR); e.pInt16(MODEL_CAR_COPCARLA);
    e.pFloat(-42.0f); e.pFloat(-18.0f); e.pFloat(0.65f); e.pFloat(0.0f);

    /* 009A: CREATE_CHAR FAM1 (105) Grove Street Families Homies */
    e.op(COMMAND_CREATE_CHAR); e.pInt16(MODEL_PED_FAM1);
    e.pFloat(6.5f); e.pFloat(1.5f); e.pFloat(1.05f);
    e.op(COMMAND_CREATE_CHAR); e.pInt16(MODEL_PED_FAM1);
    e.pFloat(-6.8f); e.pFloat(9.5f); e.pFloat(1.05f);

    /* 00BA: PRINT_BIG "GROVE STREET - HOME" 1800ms */
    e.op(COMMAND_PRINT_BIG); e.pStr("GROVE STREET - HOME"); e.pInt16(1800);

    /* 01E3: PRINT_HELP "WASD:MOVE F:CAR C:CAM T:TIME" */
    e.op(COMMAND_PRINT_HELP); e.pStr("WASD:MOVE F:CAR C:CAM");

    /* Mission loop: wait until player enters any vehicle -> reward +$250 respect! */
    uint32_t waitLoopAddr = e.pos;
    e.op(COMMAND_WAIT); e.pInt16(200);
    e.op(COMMAND_IS_PLAYER_IN_ANY_CAR);
    e.op(COMMAND_GOTO_IF_FALSE); e.pInt32((int32_t)waitLoopAddr);

    /* Player boarded a car -> mission objective passed! */
    e.op(COMMAND_ADD_SCORE); e.pInt16(250);
    e.op(COMMAND_PRINT_BIG); e.pStr("MISSION PASSED! +$250"); e.pInt16(3200);
    e.op(COMMAND_END_THREAD);

    s_scmSize = e.pos;
}

void CRunningScript::Init(const char* name, const uint8_t* bytecode) {
    strncpy(m_szName, name, 7);
    m_szName[7] = '\0';
    m_pBaseIP = bytecode;
    m_nIP = 0;
    m_nWakeTime = 0;
    memset(m_aLVars, 0, sizeof(m_aLVars));
    m_bCondResult = false;
    m_bIsActive = (bytecode != nullptr);
    m_nOpcodesExecuted = 0;
}

uint16_t CRunningScript::ReadU16() {
    uint16_t v = (uint16_t)m_pBaseIP[m_nIP] | ((uint16_t)m_pBaseIP[m_nIP + 1] << 8);
    m_nIP += 2;
    return v;
}

int32_t CRunningScript::CollectIntParam() {
    uint8_t type = m_pBaseIP[m_nIP++];
    switch (type) {
        case SCRIPT_PARAM_INT8: {
            int8_t v = (int8_t)m_pBaseIP[m_nIP++];
            return (int32_t)v;
        }
        case SCRIPT_PARAM_INT16: {
            int16_t v = (int16_t)ReadU16();
            return (int32_t)v;
        }
        case SCRIPT_PARAM_INT32: {
            int32_t v = 0;
            memcpy(&v, m_pBaseIP + m_nIP, 4);
            m_nIP += 4;
            return v;
        }
        case SCRIPT_PARAM_GLOBAL_VAR: {
            uint16_t off = ReadU16();
            int32_t* p = CTheScripts::GetGlobalVar(off);
            return p ? *p : 0;
        }
        case SCRIPT_PARAM_LOCAL_VAR: {
            uint16_t idx = ReadU16();
            return (idx < 32) ? m_aLVars[idx] : 0;
        }
        default:
            return 0;
    }
}

float CRunningScript::CollectFloatParam() {
    uint8_t type = m_pBaseIP[m_nIP++];
    if (type == SCRIPT_PARAM_FLOAT) {
        float v = 0.0f;
        memcpy(&v, m_pBaseIP + m_nIP, 4);
        m_nIP += 4;
        return v;
    }
    return 0.0f;
}

void CRunningScript::CollectStringParam(char* out, size_t maxLen) {
    uint8_t type = m_pBaseIP[m_nIP++];
    if (type == SCRIPT_PARAM_PASCAL_STRING) {
        uint8_t len = m_pBaseIP[m_nIP++];
        size_t copy = (len < maxLen - 1) ? len : (maxLen - 1);
        memcpy(out, m_pBaseIP + m_nIP, copy);
        out[copy] = '\0';
        m_nIP += len;
    } else {
        out[0] = '\0';
    }
}

bool CRunningScript::ProcessOneCommand() {
    if (m_nIP + 2 > s_scmSize) {
        m_bIsActive = false;
        return true;
    }
    uint16_t rawOp = ReadU16();
    bool invertCond = (rawOp & 0x8000u) != 0;
    uint16_t op = rawOp & 0x7FFFu;
    m_nOpcodesExecuted++;

    switch (op) {
        case COMMAND_NOP:
            return false;

        case COMMAND_WAIT: {
            int32_t ms = CollectIntParam();
            m_nWakeTime = CTimer::GetTimeInMS() + (uint32_t)(ms > 0 ? ms : 0);
            return true; /* Yield thread until wake time */
        }

        case COMMAND_GOTO: {
            int32_t target = CollectIntParam();
            m_nIP = (uint32_t)target;
            return false;
        }

        case COMMAND_GOTO_IF_FALSE: {
            int32_t target = CollectIntParam();
            if (!m_bCondResult) {
                m_nIP = (uint32_t)target;
            }
            return false;
        }

        case COMMAND_SET_TIME_OF_DAY: {
            int32_t h = CollectIntParam();
            int32_t m = CollectIntParam();
            CGameClock::SetGameClock((uint8_t)h, (uint8_t)m);
            CTimeCycle::Update();
            return false;
        }

        case COMMAND_FORCE_WEATHER_NOW: {
            int32_t w = CollectIntParam();
            CWeather::ForceWeatherNow((eWeatherType)(w % WEATHER_COUNT));
            CTimeCycle::Update();
            return false;
        }

        case COMMAND_CREATE_CAR: {
            int32_t modelId = CollectIntParam();
            float x = CollectFloatParam();
            float y = CollectFloatParam();
            float z = CollectFloatParam();
            float hdg = CollectFloatParam();

            eVehicleHandlingId hid = HANDLING_GREENWOOD;
            RwRGBA col{54, 128, 66, 255}; /* Sweet's Grove Street Green */
            bool aiTraffic = false;
            if (modelId == MODEL_CAR_SPORTS)   { hid = HANDLING_SABRE;    col = {196, 44, 42, 255}; }
            if (modelId == MODEL_CAR_INFERNUS) { hid = HANDLING_INFERNUS; col = {232, 184, 38, 255}; }
            if (modelId == MODEL_CAR_COPCARLA) { hid = HANDLING_COPCARLA; col = {38, 42, 48, 255}; aiTraffic = true; }
            CVehicle* v = CWorld::AddVehicle(hid, (uint16_t)modelId, {x, y, z}, hdg, col);
            if (v && aiTraffic) v->m_bTrafficAI = true;
            return false;
        }

        case COMMAND_CREATE_CHAR: {
            int32_t modelId = CollectIntParam();
            float x = CollectFloatParam();
            float y = CollectFloatParam();
            float z = CollectFloatParam();
            CWorld::AddPed(false, (uint16_t)modelId, {x, y, z}, 0.5f, {42, 142, 62, 255});
            return false;
        }

        case COMMAND_PRINT_BIG: {
            char msg[48];
            CollectStringParam(msg, sizeof(msg));
            int32_t dur = CollectIntParam();
            CHud::SetBigMessage(msg, (uint32_t)dur);
            return false;
        }

        case COMMAND_PRINT_HELP: {
            char msg[56];
            CollectStringParam(msg, sizeof(msg));
            CHud::SetHelpMessage(msg, 6000);
            return false;
        }

        case COMMAND_IS_PLAYER_IN_ANY_CAR: {
            CPed* cj = CWorld::FindPlayerPed();
            bool res = (cj && cj->m_bInVehicle);
            m_bCondResult = invertCond ? !res : res;
            return false;
        }

        case COMMAND_ADD_SCORE: {
            int32_t amt = CollectIntParam();
            CPed* cj = CWorld::FindPlayerPed();
            if (cj) cj->m_nMoney += amt;
            return false;
        }

        case COMMAND_ALTER_WANTED_LEVEL: {
            int32_t lvl = CollectIntParam();
            CPed* cj = CWorld::FindPlayerPed();
            if (cj) cj->m_wanted.SetWantedLevel((uint8_t)lvl);
            return false;
        }

        case COMMAND_END_THREAD:
        default:
            m_bIsActive = false;
            return true;
    }
}

void CRunningScript::Process() {
    if (!m_bIsActive) return;
    if (CTimer::GetTimeInMS() < m_nWakeTime) return;
    for (int step = 0; step < 32 && m_bIsActive; ++step) {
        if (ProcessOneCommand()) break;
    }
}

void CTheScripts::Initialise() {
    memset(s_globalVars, 0, sizeof(s_globalVars));
    memset(s_threads, 0, sizeof(s_threads));
    assembleGroveStreetScm();
    s_threads[0].Init("MAIN", s_mainScmBytecode);
}

void CTheScripts::Process() {
    for (size_t i = 0; i < MAX_THREADS; ++i) {
        if (s_threads[i].m_bIsActive) {
            s_threads[i].Process();
        }
    }
}

uint32_t CTheScripts::GetTotalOpcodesExecuted() {
    uint32_t total = 0;
    for (size_t i = 0; i < MAX_THREADS; ++i) total += s_threads[i].m_nOpcodesExecuted;
    return total;
}

int32_t* CTheScripts::GetGlobalVar(uint16_t byteOffset) {
    uint32_t idx = byteOffset >> 2;
    return (idx < MAX_GLOBAL_VARS) ? &s_globalVars[idx] : nullptr;
}
