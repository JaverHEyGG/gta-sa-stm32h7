# GTA: San Andreas STM32H743 — Technical Architecture

This project ports core systems from [gta-reversed](https://github.com/gta-reversed/gta-reversed) (Grand Theft Auto: San Andreas 1.0 US) to bare-metal **ARM Cortex-M7 (`STM32H743`, 480 MHz, FPv5-D16 Hard-FPU)**, verified end-to-end on [JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator).

## 1. Preserving Visuals & Physics Faithfulness

| Invariant | Original GTA:SA 1.0 US (`gta-reversed`) | `gta-sa-stm32h7` Implementation |
|---|---|---|
| **Coordinate System** | Right-handed `X=East, Y=North, Z=Up`, `Heading = atan2(-x, y)` | Identical (`src/game_sa/Core/Vector.h`, `Matrix.h`) |
| **Physics Timestep** | `CTimer::TIMESTEP_PER_SECOND = 50.0f` (20 ms step) | Identical (`src/game_sa/Core/General.h`) |
| **Gravity** | `-0.008f` m/tick² (`CPhysical::ApplyGravity` `0x542FE0`) | Identical (`src/game_sa/Entity/Physical.cpp`) |
| **Handling Units** | `ACCEL_CONST = 1/2500`, `VELOCITY_CONST = 0.277778/50` | Identical (`src/game_sa/Entity/HandlingData.cpp`) |
| **5-Gear Transmission** | `cTransmission::InitGearRatios` (`0x6D0460`), `CalculateDriveAcceleration` (`0x6D05E0`) | Identical gear thresholds (`0.42`, `0.6667`, `3x` / `4.5x` reverse) |
| **4-Wheel Suspension** | `ApplySpringCollision` (`0x543C90`) + `ApplySpringDampening` (`0x543E90`) | Identical spring/damping impulse formulation (`Vehicle.cpp`) |
| **Collision Math** | `CCollision::ProcessSphereBox` (`0x412130`), `CalculateColPointInsideBox` (`0x411EC0`) | Identical (`src/game_sa/Collision/Collision.cpp`) |
| **Atmosphere & Sky** | `CTimeCycle` 8-hour Los Santos palette + sun arc + distance fog | Identical (`src/game_sa/World/TimeCycle.cpp`) |
| **Scripting VM** | `CRunningScript` 16-bit opcodes (`0001..01E3`) & typed parameter stream | Identical bytecode format (`src/game_sa/Scripts/TheScripts.cpp`) |

## 2. Bare-Metal STM32H743 Optimizations

1. **Zero-Wait-State ITCM Execution (`0x00000000`)**:
   - The inner triangle rasterizer (`rasterizeTriangleITCM`) and sphere/box/ray collision kernels are relocated from Flash into **64 KB ITCM RAM** during `Reset_Handler`.
2. **Exact Perspective-Correct `1/z` 16-Bit Z-Buffer (`0x30000000`)**:
   - The full `320 × 240` 16-bit hyperbolic `1/z` depth buffer (`153,600` bytes) lives in **288 KB D2 SRAM**, eliminating AXI bus contention against the RGB565 framebuffer in D1 AXI SRAM and completely eliminating road/terrain Z-fighting.
3. **Double-Buffered `320 × 240` LTDC Framebuffers & `64 × 64` TXDs (`0x24000000`)**:
   - Two `320 × 240` RGB565 framebuffers (`307.2 KB`) + 12× `64 × 64` PS2-era textures (`96 KB`, including alpha-cutout palm fronds and metallic clearcoat car reflection maps) reside in **512 KB AXI SRAM**, with authentic ST RM0433 **LTDC (`0x50001000`)** configuration alongside USART3 ANSI TrueColor & raw RGB565 capture for [stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator).
4. **Hardware FPv5-D16 Single-Precision Acceleration**:
   - Compiled with `-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O3 -ffast-math` and inline hardware `vsqrt.f32` / `vabs.f32` + minimax trigonometric approximations.
5. **Backup SRAM Persistence (`0x38800000`)**:
   - `CGenericGameStorage` stores CJ's coordinates, money, health, armor, wanted level, clock, and weather with an FNV-1a checksum in the 4 KB STM32H7 Backup SRAM domain.
6. **Hardware FPU ABI & Emulator Compatibility**:
   - Building with `-mcpu=cortex-m7 -mfpu=fpv4-sp-d16 -mfloat-abi=hard` emits 100% hardware single-precision FPU instructions natively supported by STM32H743 silicon while ensuring full compatibility with [JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator) (avoiding an FPv5 `VSEL` odd-register `D`-bit decoding edge case in `vfp_exec.cpp`).

