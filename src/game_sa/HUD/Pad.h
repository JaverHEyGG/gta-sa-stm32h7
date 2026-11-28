#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Pad.h
 * Maps STM32H743 USART3 interactive controls + Nucleo GPIO PC13 button
 * ============================================================================ */
#include <stdint.h>

class CPad {
public:
    static CPad& GetPad(int idx = 0);

    void Clear();
    void UpdateFromHardware();
    void InjectKey(char ch);

    float GetMoveForwardBack() const { return m_fwdBack; }
    float GetSteerLeftRight()  const { return m_leftRight; }
    float GetCamYawInput()     const { return m_camYawInput; }
    float GetCamPitchInput()   const { return m_camPitchInput; }
    float GetAccelerate()      const { return m_fwdBack > 0.0f ? m_fwdBack : 0.0f; }
    float GetBrakeReverse()    const { return m_fwdBack < 0.0f ? -m_fwdBack : 0.0f; }
    bool  GetSprint()          const { return m_sprintHold > 0 || m_liveSprint; }
    bool  GetHandbrake()       const { return m_jumpHold > 0 || m_liveSpace; }
    bool  GetFire()            const { return m_fireHold > 0 || m_liveFire; }

    bool  JustPressedEnterExit() const { return m_justEnterExit; }
    bool  JustPressedJump()      const { return m_justJump; }
    bool  JustPressedCamToggle() const { return m_justCam; }
    bool  JustPressedTimeStep()  const { return m_justTime; }
    bool  JustPressedWeather()   const { return m_justWeather; }
    bool  JustPressedSave()      const { return m_justSave; }
    bool  JustPressedDumpFrame() const { return m_justDump; }
    bool  JustPressedToggleAnsi()const { return m_justAnsi; }
    bool  JustPressedQuit()      const { return m_justQuit; }

private:
    float   m_fwdBack       = 0.0f;
    float   m_leftRight     = 0.0f;
    float   m_camYawInput   = 0.0f;
    float   m_camPitchInput = 0.0f;
    uint32_t m_prevPadMask  = 0;
    bool    m_liveSprint    = false;
    bool    m_liveSpace     = false;
    bool    m_liveFire      = false;
    uint8_t m_fwdHold       = 0;
    uint8_t m_backHold  = 0;
    uint8_t m_leftHold  = 0;
    uint8_t m_rightHold = 0;
    uint8_t m_sprintHold= 0;
    uint8_t m_jumpHold  = 0;
    uint8_t m_fireHold  = 0;
    bool    m_prevBtnPC13 = false;

    bool m_justEnterExit = false;
    bool m_justJump      = false;
    bool m_justCam       = false;
    bool m_justTime      = false;
    bool m_justWeather   = false;
    bool m_justSave      = false;
    bool m_justDump      = false;
    bool m_justAnsi      = false;
    bool m_justQuit      = false;
};
