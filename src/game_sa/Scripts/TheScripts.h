#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Scripts/TheScripts.h & RunningScript.h
 * Genuine GTA:SA 16-bit SCM Opcode Bytecode VM running in STM32H7 D3 SRAM4!
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>

/* Authentic GTA:SA SCM Opcode Numbers (eScriptCommands.h) */
enum eScriptCommands : uint16_t {
    COMMAND_NOP                     = 0x0000,
    COMMAND_WAIT                    = 0x0001,
    COMMAND_GOTO                    = 0x0002,
    COMMAND_SET_VAR_INT             = 0x0004,
    COMMAND_ADD_VAL_TO_INT_VAR      = 0x0008,
    COMMAND_GOTO_IF_FALSE           = 0x004D,
    COMMAND_CREATE_CHAR             = 0x009A,
    COMMAND_CREATE_CAR              = 0x00A5,
    COMMAND_PRINT_BIG               = 0x00BA,
    COMMAND_SET_TIME_OF_DAY         = 0x00C0,
    COMMAND_IS_PLAYER_IN_ANY_CAR    = 0x00E0,
    COMMAND_ADD_SCORE               = 0x0109,
    COMMAND_ALTER_WANTED_LEVEL      = 0x010D,
    COMMAND_FORCE_WEATHER_NOW       = 0x01B6,
    COMMAND_PRINT_HELP              = 0x01E3,
    COMMAND_END_THREAD              = 0x004E,
};

/* Authentic GTA:SA eScriptParameterType encoding (RunningScript.h) */
enum eScriptParamType : uint8_t {
    SCRIPT_PARAM_END             = 0,
    SCRIPT_PARAM_INT32           = 1,
    SCRIPT_PARAM_GLOBAL_VAR      = 2,
    SCRIPT_PARAM_LOCAL_VAR       = 3,
    SCRIPT_PARAM_INT8            = 4,
    SCRIPT_PARAM_INT16           = 5,
    SCRIPT_PARAM_FLOAT           = 6,
    SCRIPT_PARAM_SHORT_STRING    = 9,
    SCRIPT_PARAM_PASCAL_STRING   = 14
};

struct CRunningScript {
    char           m_szName[8];
    const uint8_t* m_pBaseIP;
    uint32_t       m_nIP;
    uint32_t       m_nWakeTime;
    int32_t        m_aLVars[32];
    bool           m_bCondResult;
    bool           m_bIsActive;
    uint32_t       m_nOpcodesExecuted;

    void Init(const char* name, const uint8_t* bytecode);
    void Process();

private:
    uint16_t ReadU16();
    int32_t  CollectIntParam();
    float    CollectFloatParam();
    void     CollectStringParam(char* out, size_t maxLen);
    bool     ProcessOneCommand();
};

class CTheScripts {
public:
    static constexpr size_t MAX_GLOBAL_VARS = 256;
    static constexpr size_t MAX_THREADS     = 4;

    static void Initialise();
    static void Process();
    static uint32_t GetTotalOpcodesExecuted();
    static int32_t* GetGlobalVar(uint16_t byteOffset);
};
