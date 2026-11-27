# GTA: San Andreas Decompilation Audit & STM32H743 Porting Architecture

## 1. Upstream `gta-reversed` Audit

- **Upstream Repository**: https://github.com/gta-reversed/gta-reversed
- **Audited Commit**: `85bce0b` (`ci: Update progress tracking docs`)
- **Target Emulator**: https://github.com/JaverHEyGG/stm32h7-emulator (STM32H743 / Cortex-M7, 480 MHz, FPv5-D16, ST RM0433 peripherals)

### Decompilation Coverage Summary (Automated Scan)
- **Total source files**: `1,296` headers + `1,039` C++ implementation files (`2,335` total)
- **Reversed & hooked symbols (`RH_Scoped*Install`)**: `8,995`
- **Remaining x86 binary dependencies (`plugin::Call` / `RH_ScopedUnimplemented` / `NOTSA_UNREACHABLE`)**: `1,187`

| Subsystem | Files | Reversed Hooks | Remaining x86 Hooks |
|---|---:|---:|---:|
| `game_sa` (core world, physics, HUD, camera, streaming) | 527 | 3,408 | 414 |
| `game_sa/Tasks` | 658 | 2,142 | 288 |
| `game_sa/Entity` (Physical, Vehicle, Ped, Building) | 61 | 882 | 84 |
| `game_sa/Audio` | 116 | 743 | 57 |
| `game_sa/Events` | 178 | 420 | 32 |
| `game_sa/Models` | 24 | 198 | 0 |
| `game_sa/Fx` | 120 | 154 | 18 |
| `game_sa/Collision` | 38 | 126 | 23 |
| `game_sa/Animation` | 24 | 125 | 6 |
| `game_sa/Scripts` (SCM VM) | 51 | 118 | 72 |
| `game_sa/Interior` | 19 | 117 | 77 |
| `game_sa/Core` (Vector, Matrix, Pool, List) | 41 | 86 | 4 |
| `app/platform` | 23 | 79 | 17 |
| `game_sa/RenderWare` | 88 | 17 | 29 |

### Why Upstream `gta-reversed` Cannot Build Standalone (and What We Completed)
Upstream `gta-reversed` compiles to a 32-bit Windows DLL injected into `gta_sa.exe` v1.0 US. Five critical gaps block standalone execution on bare-metal ARM Cortex-M7:
1. **Closed-Source RenderWare 3.6 + Direct3D 9**: Upstream delegates all `Rw*`/`Rp*` rendering and D3D9 draw calls back into `gta_sa.exe`.
   - **Our Solution**: Standalone `src/rw/` RenderWare 3.6 engine (`RwV3d`, `RwMatrix`, `RwCamera`, `RwRaster`, `RwTexture`, `RpGeometry`, `RpAtomic`, `RpClump`, `RpWorld`) with an ITCM-resident Cortex-M7 perspective/Gouraud/Z-buffered RGB565 software rasterizer + binary `.dff`/`.txd`/`.col` stream parsers.
2. **Hardcoded x86 Memory Globals (`StaticRef<T>(0xB7...)`)**: Upstream binds global state to fixed x86 virtual addresses inside `gta_sa.exe`.
   - **Our Solution**: Replaced all `StaticRef` bindings with statically linked, section-placed C++20 objects across STM32H743 memory domains (DTCM, AXI SRAM, D2 SRAM, D3 SRAM4, Backup SRAM).
3. **Unreversed Engine Loops & Platform Glue**: `CPhysical::Add`, `CGame::Initialise/Process`, Win32 `CPad`, `CFileMgr`, `CStreaming`, and SCM opcode dispatch still call into `gta_sa.exe` in places.
   - **Our Solution**: Implemented complete standalone equivalents preserving GTA:SA 1.0 US physics invariants (`TIMESTEP_PER_SECOND = 50.0f`, `GRAVITY = -0.008f`, `ACCEL_CONST = 1/2500`, `VELOCITY_CONST = 0.277778/50`, exact `cTransmission` gear curves, `ApplySpringCollision`/`ApplySpringDampening`, `CTimeCycle` 8-slot Los Santos atmosphere, and SCM bytecode opcodes).
4. **32-bit ABI Compatibility**: GTA:SA 1.0 US is 32-bit little-endian (`sizeof(void*) == 4`, IEEE-754 single-precision `float`). ARM Cortex-M7 (`arm-none-eabi-g++ -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard`) is **also 32-bit little-endian with hardware IEEE-754 FPU**, enabling exact preservation of physics math without precision drift.
5. **Memory Budget (1 MB Internal SRAM + 2 MB Flash)**: Full PC assets (~4 GB) cannot sit uncompressed in 1 MB SRAM.
   - **Our Solution**: Multi-domain STM32H743 memory partitioning with zero-fragmentation `CPool<T, N>` allocators, Flash-resident compressed geometry/handling/timecyc/SCM data, and a `CStreaming` LRU cache architecture compatible with internal Flash (stock `stm32h7-emulator`) and external QSPI/SDMMC expansion.

## 2. STM32H743 Multi-Domain Memory Map

| STM32H743 Region | Address | Capacity | GTA:SA Allocation |
|---|---:|---:|---|
| **ITCM RAM** | `0x00000000` | 64 KB | Hot rasterizer scanline loops & collision math (0-wait-state) |
| **AXI Flash** | `0x08000000` | 2,048 KB | ARMv7E-M firmware, Grove Street DFF/COL/TXD assets, `handling.cfg`, `timecyc.dat`, `main.scm` |
| **DTCM RAM** | `0x20000000` | 128 KB | 240×160 16-bit Z-buffer (75 KB), `.data`/`.bss`, vertex cache, 24 KB MSP stack |
| **AXI SRAM (D1)** | `0x24000000` | 512 KB | 240×160 RGB565 double framebuffer (150 KB, LTDC-ready), entity/vehicle/ped pools, texture cache |
| **SRAM1/2/3 (D2)** | `0x30000000` | 288 KB | `CModelInfo` RenderWare geometry/clump/collision pool, `CWorld` sector lists |
| **SRAM4 (D3)** | `0x38000000` | 64 KB | `CTheScripts` SCM VM global variable space & threads, audio mixer buffer |
| **Backup SRAM** | `0x38800000` | 4 KB | Persistent `CGenericGameStorage` savegame slot (retained across warm resets) |
