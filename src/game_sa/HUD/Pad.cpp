/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Pad.cpp (STM32H743 UART + GPIO)
 * ============================================================================ */
#include "Pad.h"
#include "stm32h7_hal.h"

static CPad s_pad0;

CPad& CPad::GetPad(int) { return s_pad0; }

void CPad::Clear() {
    *this = CPad{};
}

void CPad::InjectKey(char ch) {
    if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
    switch (ch) {
        case 'w': m_fwdHold   = 8; break;
        case 's': m_backHold  = 8; break;
        case 'a': m_leftHold  = 6; break;
        case 'd': m_rightHold = 6; break;
        case 'e': m_sprintHold= 12; m_fwdHold = 8; break;
        case ' ': m_jumpHold  = 6; m_justJump = true; break;
        case 'f': m_justEnterExit = true; break;
        case 'j': m_fireHold  = 4; break;
        case 'c': m_justCam   = true; break;
        case 't': m_justTime  = true; break;
        case 'v': m_justWeather = true; break;
        case 'p': m_justSave  = true; break;
        case 'm': m_justDump  = true; break;
        case 'g': m_justAnsi  = true; break;
        case 'q': m_justQuit  = true; break;
        default: break;
    }
}

void CPad::UpdateFromHardware() {
    m_justEnterExit = false;
    m_justJump      = false;
    m_justCam       = false;
    m_justTime      = false;
    m_justWeather   = false;
    m_justSave      = false;
    m_justDump      = false;
    m_justAnsi      = false;
    m_justQuit      = false;

    /* Decay key holds smoothly for responsive terminal/UART gameplay */
    if (m_fwdHold   > 0) m_fwdHold--;
    if (m_backHold  > 0) m_backHold--;
    if (m_leftHold  > 0) m_leftHold--;
    if (m_rightHold > 0) m_rightHold--;
    if (m_sprintHold> 0) m_sprintHold--;
    if (m_jumpHold  > 0) m_jumpHold--;
    if (m_fireHold  > 0) m_fireHold--;

    /* Read 1 key per 50Hz frame from STM32H7 USART3 RX FIFO (supports both live play & scripted replays) */
    int ch = uart_getc_nonblock();
    if (ch >= 0) {
        InjectKey((char)ch);
    }

    /* Hardware Nucleo-H743ZI USER Button (PC13): Enter/Exit vehicle on rising edge! */
    bool btn = ((GPIOC->IDR & (1UL << 13)) != 0);
    if (btn && !m_prevBtnPC13) {
        m_justEnterExit = true;
    }
    m_prevBtnPC13 = btn;

    /* Live simultaneous multi-key Win32 LCD Gamepad MMIO (SDMMC1 + 0x124) */
    uint32_t mask = stm32h7_gamepad_mask();
    uint32_t rising = mask & ~m_prevPadMask;
    m_prevPadMask = mask;

    m_liveSprint = ((mask & GAMEPAD_KEY_SHIFT) != 0);
    m_liveSpace  = ((mask & GAMEPAD_KEY_SPACE) != 0);
    m_liveFire   = ((mask & GAMEPAD_KEY_J)     != 0);
    if (rising & GAMEPAD_KEY_F)     m_justEnterExit = true;
    if (rising & GAMEPAD_KEY_SPACE) m_justJump      = true;
    if (rising & GAMEPAD_KEY_C)     m_justCam       = true;
    if (rising & GAMEPAD_KEY_T)     m_justTime      = true;
    if (rising & GAMEPAD_KEY_V)     m_justWeather   = true;
    if (rising & GAMEPAD_KEY_P)     m_justSave      = true;
    if (rising & GAMEPAD_KEY_Q)     m_justQuit      = true;

    float uartFwd = (m_fwdHold > 0 ? 1.0f : 0.0f) - (m_backHold > 0 ? 1.0f : 0.0f);
    float uartLR  = (m_rightHold > 0 ? 1.0f : 0.0f) - (m_leftHold > 0 ? 1.0f : 0.0f);
    float liveFwd = ((mask & GAMEPAD_KEY_W) ? 1.0f : 0.0f) - ((mask & GAMEPAD_KEY_S) ? 1.0f : 0.0f);
    float liveLR  = ((mask & GAMEPAD_KEY_D) ? 1.0f : 0.0f) - ((mask & GAMEPAD_KEY_A) ? 1.0f : 0.0f);

    m_fwdBack       = (liveFwd != 0.0f) ? liveFwd : uartFwd;
    m_leftRight     = (liveLR  != 0.0f) ? liveLR  : uartLR;
    m_camYawInput   = ((mask & GAMEPAD_KEY_RIGHT) ? 1.0f : 0.0f) - ((mask & GAMEPAD_KEY_LEFT) ? 1.0f : 0.0f);
    m_camPitchInput = ((mask & GAMEPAD_KEY_UP)    ? 1.0f : 0.0f) - ((mask & GAMEPAD_KEY_DOWN) ? 1.0f : 0.0f);
}
