# Grand Theft Auto: San Andreas — STM32H743 (ARM Cortex-M7) Port

A bare-metal **ARM Cortex-M7 (`STM32H743`, 480 MHz, Hard-FPU)** port of **Grand Theft Auto: San Andreas (1.0 US)** built directly on top of the official **[gta-reversed](https://github.com/gta-reversed/gta-reversed)** C++ decompilation, compiled with `arm-none-eabi-g++` into authentic `.elf`/`.hex`/`.bin` firmware and verified end-to-end on **[JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator)**.

> **Companion Hardware Emulator**: All ARM Cortex-M7 machine code, physics, SCM scripts, and `320×240` 3D RenderWare frames below run directly on **[https://github.com/JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator)** (and on real STM32H743 silicon).

## Live `320×240` RGB565 Screenshots Captured Directly from the Emulated STM32H743 CPU

Every pixel below (`320×240` native RGB565, upscaled 2×) was rasterized in software by real ARMv7E-M Thumb-2 + Hardware FPU instructions inside [stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator):

| Grove Street Cul-de-Sac (On Foot, 17:15) | Driving Sweet's Greenwood (`072 KMH G3`) | Los Santos Dusk (`20:15`, Ganton Bridge) |
|---|---|---|
| ![Grove Street On Foot](screenshots/01_grove_street_onfoot.png) | ![Driving Greenwood](screenshots/02_driving_greenwood.png) | ![Dusk Ganton Bridge](screenshots/03_dusk_ganton_bridge.png) |

## Genuine Upstream `gta-reversed` Integration + Standalone Engine Completion

Upstream [gta-reversed](https://github.com/gta-reversed/gta-reversed) (`2,335` C++ files, `8,995` reversed hooks, `1,187` remaining x86 `gta_sa.exe` binary dependencies — see [docs/DECOMP_AUDIT.md](docs/DECOMP_AUDIT.md)) targets Windows x86 DLL injection into `gta_sa.exe` with closed-source RenderWare 3.6 + Direct3D 9.

This project bridges the decompilation to bare-metal **ARM Cortex-M7** without altering GTA:SA's physics or visual design:

1. **Direct Compilation of Unmodified Upstream `gta-reversed` Sources (`src/upstream_compat/`)**:
   - `src/upstream_compat/StdInc.h` + `StaticRefStorage.cpp` redirect GTA:SA's original x86 `StaticRef<T>(0xB7...)` globals into a persistent 8-byte-aligned STM32H743 SRAM translation arena.
   - `build.ps1` compiles **unmodified** upstream translation units directly from `upstream/gta-reversed/source/game_sa/` (`Core/KeyGen.cpp`, `Clock.cpp`, `Curves.cpp`) with `arm-none-eabi-g++` and executes them live on the Cortex-M7.
2. **Standalone RenderWare 3.6 Engine & Binary GTA:SA Asset Loaders (`src/rw/`)**:
   - **ITCM-resident `320×240` RGB565 Software 3D Rasterizer** with exact perspective-correct `1/z` 16-bit Z-buffer, near-plane Sutherland-Hodgman polygon clipping, 8-pixel perspective-correct UV spans, alpha color-key cutouts (`0xF81F`) for palm fronds, `64×64` PS2-era textures, TimeCycle directional wrap lighting, linear distance fog, fluffy Los Santos clouds, and Downtown Los Santos skyline (Maze Bank Tower + Vinewood Hills).
   - **Full Binary GTA:SA Asset Loaders (`rw_stream.cpp`)**: `gta3.img` `VER2` directory lookup (`FindInImgV2`), RenderWare 3.6 `.dff` geometry mesh loader (`LoadDffFirstGeometry`), `.txd` DXT1 (BC1) -> RGB565 decoder (`DecodeDxt1ToRGB565`), and `.col` (`COLL`/`COL2`/`COL3`) parser.
3. **Faithful GTA:SA 1.0 US Physics, Vehicles, Peds, Camera, SCM VM & HUD (`src/game_sa/`)**:
   - Exact `50 Hz` `CTimer`, `-0.008f` `CPhysical::ApplyGravity`, `ApplyCollision`, `ApplySpringCollision`/`ApplySpringDampening`, `CCollision::ProcessSphereBox` / `ProcessLineBox`.
   - Verbatim GTA:SA `handling.cfg` tables (`GREENWOO`, `SABRE`, `INFERNUS`, `COPCARLA`, `SAVANNA`) and exact 5-gear `cTransmission` shift curves (`0.42` / `0.6667` thresholds).
   - Multi-part PS2-era sloped vehicles (angled windshields, chrome bumpers, octagonal alloy wheels), sculpted CJ & Grove Street Families homies, CJ's 2-story Johnson House with porch pillars & roll-up garage door, Ganton Bridge overpass, and LAPD cruiser traffic.
   - Genuine 16-bit **SCM Bytecode VM** (`CTheScripts` / `CRunningScript` running compiled Grove Street mission opcodes `0001..01E3`).
   - Authentic PS2/PC HUD (`CHud`: 9mm Pistol weapon box + ammo, bold outlined clock, health & armor bars, `$00000350` cash, 5-pointed wanted stars, rotating circular radar with `N` badge, zone title, speedometer & gear) + **STM32H743 Backup SRAM (`0x38800000`)** persistent savegame.

## STM32H743 Multi-Domain Memory Usage (Verified `arm-none-eabi-size`)

| Domain | Base Address | Capacity | Used | Purpose |
|---|---:|---:|---:|---|
| **ITCM RAM** | `0x00000000` | 64 KB | **4.3 KB** | Zero-wait-state triangle rasterizer & collision hot loops |
| **AXI Flash** | `0x08000000` | 2,048 KB | **103.2 KB** | Cortex-M7 Thumb-2 firmware + compiled upstream `gta-reversed` |
| **DTCM RAM** | `0x20000000` | 128 KB | **99.6 KB** | Zero-wait-state vertex/normal buffers, `.data`/`.bss`, 16 KB stack |
| **AXI SRAM (D1)** | `0x24000000` | 512 KB | **434.0 KB** | Double `320×240` RGB565 LTDC framebuffers (300 KB), 12× `64×64` TXDs (96 KB), pools |
| **SRAM1/2/3 (D2)** | `0x30000000` | 288 KB | **231.6 KB** | Full `320×240` 16-bit `1/z` Z-buffer (150 KB), UVs, triangles, materials, collisions |
| **SRAM4 (D3)** | `0x38000000` | 64 KB | **8.3 KB** | `CTheScripts` SCM VM heap + `StaticRef<T>` x86->STM32 SRAM arena |
| **Backup SRAM** | `0x38800000` | 4 KB | **40 B** | Persistent `CGenericGameStorage` savegame slot |

## Quick Start (Build & Run on `stm32h7-emulator`)

### Prerequisites
1. **Arm GNU Toolchain** (`arm-none-eabi-g++` 14.x)
2. **[JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator)** built in a sibling folder (or pass `-EmuExe <path>`)
3. Submodule `upstream/gta-reversed`:
   ```powershell
   git clone --recurse-submodules https://github.com/JaverHEyGG/gta-sa-stm32h7.git
   ```

### Build & Run
```powershell
# 1. Compile bare-metal ARM Cortex-M7 C++20 firmware (.elf, .hex, .bin)
.\build.ps1

# 2. Boot GTA: San Andreas on the STM32H743 Emulator (480 MHz)
.\run_emu.ps1 -Fast

# 3. Run with the Nucleo-H743ZI Hardware Dashboard (LEDs, Clocks, Regs, FPU)
.\run_emu.ps1 -Dashboard

# 4. Capture real 320x240 RGB565 PNG screenshots straight from the emulated Cortex-M7
python .\tools\capture_frame.py
```

### Controls (USART3 Interactive Terminal & Nucleo GPIO)
| Key / Pin | Action |
|---|---|
| `W` / `A` / `S` / `D` | Move CJ / Drive & Steer Vehicle |
| `E` | Sprint |
| `Space` | Jump (on foot) / Handbrake Drift (in vehicle) |
| `F` or `PC13` Button | Enter / Exit nearest vehicle |
| `J` | Fire 9mm Pistol (raycast hit detection & wanted level) |
| `C` | Cycle Camera (`MODE_FOLLOWPED` / `MODE_CAM_ON_A_STRING` / `MODE_1STPERSON`) |
| `T` / `V` | Advance Time (+1 Hour) / Cycle Los Santos Weather |
| `P` | Save Game to STM32H7 Backup SRAM (`0x38800000`) |
| `G` | Toggle Live 24-Bit ANSI TrueColor 3D Display over USART3 |
| `M` | Dump Exact `320×240` RGB565 Framebuffer over USART3 |
| `Q` | Clean Shutdown |

## Related Projects & Documentation
- **STM32H743 Hardware Emulator**: [https://github.com/JaverHEyGG/stm32h7-emulator](https://github.com/JaverHEyGG/stm32h7-emulator)
- **GTA: San Andreas Decompilation**: [https://github.com/gta-reversed/gta-reversed](https://github.com/gta-reversed/gta-reversed)
- **Audit & Technical Architecture**: [docs/DECOMP_AUDIT.md](docs/DECOMP_AUDIT.md) · [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
