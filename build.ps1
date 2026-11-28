param(
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $Root "build"

if ($Clean -and (Test-Path $BuildDir)) {
    Remove-Item -Recurse -Force $BuildDir
}
if (-not (Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}

# Locate arm-none-eabi-g++
$Gxx = Get-Command arm-none-eabi-g++ -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $Gxx) {
    $Gxx = Get-ChildItem "C:\Program Files (x86)\Arm*", "C:\Program Files\Arm*" -Recurse -Filter "arm-none-eabi-g++.exe" -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $Gxx) { throw "arm-none-eabi-g++ not found! Install Arm GNU Toolchain." }

$BinDir   = Split-Path -Parent $Gxx
$ObjCopy  = Join-Path $BinDir "arm-none-eabi-objcopy.exe"
$SizeTool = Join-Path $BinDir "arm-none-eabi-size.exe"

Write-Host "[ARM-GCC] $Gxx" -ForegroundColor Cyan

$CommonFlags = @(
    "-mcpu=cortex-m7",
    "-mthumb",
    "-mfpu=fpv5-d16",
    "-mfloat-abi=hard",
    "-std=c++23",
    "-O3",
    "-ffast-math",
    "-fno-exceptions",
    "-fno-rtti",
    "-fno-threadsafe-statics",
    "-ffreestanding",
    "-fno-builtin",
    "-ffunction-sections",
    "-fdata-sections",
    "-Wall",
    "-Wextra",
    "-Wno-unused-parameter",
    "-I$Root\platform",
    "-I$Root\src",
    "-I$Root\src\rw"
)

$Sources = @(
    "platform\startup_stm32h743.cpp",
    "platform\syscalls.cpp",
    "src\rw\rw_rasterizer.cpp",
    "src\rw\rw_stream.cpp",
    "src\upstream_compat\StaticRefStorage.cpp",
    "src\game_sa\FileMgr.cpp",
    "src\game_sa\Collision\Collision.cpp",
    "src\game_sa\Entity\Physical.cpp",
    "src\game_sa\Entity\HandlingData.cpp",
    "src\game_sa\Entity\Vehicle.cpp",
    "src\game_sa\Entity\Ped.cpp",
    "src\game_sa\World\TimeCycle.cpp",
    "src\game_sa\World\ModelInfo.cpp",
    "src\game_sa\World\Streaming.cpp",
    "src\game_sa\World\World.cpp",
    "src\game_sa\Camera\Camera.cpp",
    "src\game_sa\Scripts\TheScripts.cpp",
    "src\game_sa\HUD\Pad.cpp",
    "src\game_sa\HUD\Hud.cpp",
    "src\game_sa\Game.cpp",
    "src\main.cpp"
)

# Directly compiled UNMODIFIED upstream gta-reversed (GTA:SA 1.0 US) translation units (15 files!)
$UpstreamFlags = @(
    "-mcpu=cortex-m7",
    "-mthumb",
    "-mfpu=fpv5-d16",
    "-mfloat-abi=hard",
    "-std=c++23",
    "-O3",
    "-ffast-math",
    "-fno-exceptions",
    "-fno-rtti",
    "-fno-threadsafe-statics",
    "-ffreestanding",
    "-fno-builtin",
    "-ffunction-sections",
    "-fdata-sections",
    "-fpermissive",
    "-Wno-psabi",
    "-w",
    "-I$Root\platform",
    "-I$Root\src\upstream_compat",
    "-I$Root\src\rw",
    "-I$Root\upstream\gta-reversed\source",
    "-I$Root\upstream\gta-reversed\source\game_sa",
    "-I$Root\upstream\gta-reversed\source\game_sa\Core",
    "-I$Root\upstream\gta-reversed\source\game_sa\Collision"
)

$UpstreamSources = @(
    "upstream\gta-reversed\source\game_sa\Core\KeyGen.cpp",
    "upstream\gta-reversed\source\game_sa\Clock.cpp",
    "upstream\gta-reversed\source\game_sa\Curves.cpp",
    "upstream\gta-reversed\source\game_sa\cTransmission.cpp",
    "upstream\gta-reversed\source\game_sa\Core\Vector.cpp",
    "upstream\gta-reversed\source\game_sa\Core\Vector2D.cpp",
    "upstream\gta-reversed\source\game_sa\Core\Rect.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\Box.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\Sphere.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\BoundingBox.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColBox.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColSphere.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColLine.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColPoint.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColTriangle.cpp",
    "upstream\gta-reversed\source\game_sa\Collision\ColTrianglePlane.cpp",
    "src\upstream_compat\UpstreamBridge.cpp"
)

$Objs = @()
foreach ($src in $Sources) {
    $fullSrc = Join-Path $Root $src
    $objName = ($src -replace '[\\\/]', '_') + ".o"
    $objPath = Join-Path $BuildDir $objName
    Write-Host "  [CXX] $src" -ForegroundColor Yellow
    & $Gxx @CommonFlags -c $fullSrc -o $objPath
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed on $src" }
    $Objs += $objPath
}

foreach ($src in $UpstreamSources) {
    $fullSrc = Join-Path $Root $src
    $objName = "up_" + ($src -replace '[\\\/]', '_') + ".o"
    $objPath = Join-Path $BuildDir $objName
    Write-Host "  [GTA-REVERSED] $src" -ForegroundColor Magenta
    & $Gxx @UpstreamFlags -c $fullSrc -o $objPath
    if ($LASTEXITCODE -ne 0) { throw "Upstream compilation failed on $src" }
    $Objs += $objPath
}

$ElfPath = Join-Path $BuildDir "gta_sa_stm32h7.elf"
$HexPath = Join-Path $BuildDir "gta_sa_stm32h7.hex"
$BinPath = Join-Path $BuildDir "gta_sa_stm32h7.bin"
$MapPath = Join-Path $BuildDir "gta_sa_stm32h7.map"

Write-Host "[LINK] Linking gta_sa_stm32h7.elf (STM32H743 Multi-Domain Map)..." -ForegroundColor Cyan
$LinkArgs = @(
    "-mcpu=cortex-m7",
    "-mthumb",
    "-mfpu=fpv5-d16",
    "-mfloat-abi=hard",
    "-nostdlib",
    "-Wl,--gc-sections",
    "-Wl,-Map=$MapPath",
    "-T$Root\platform\stm32h743_gtasa.ld"
) + $Objs + @("-lgcc", "-o", $ElfPath)
& $Gxx @LinkArgs
if ($LASTEXITCODE -ne 0) { throw "Linking failed!" }

& $ObjCopy -O ihex $ElfPath $HexPath
& $ObjCopy -O binary $ElfPath $BinPath

Write-Host "`n[STM32H743 MEMORY USAGE]" -ForegroundColor Green
& $SizeTool -A $ElfPath
& $SizeTool $ElfPath
Write-Host "[DONE] Built: $ElfPath" -ForegroundColor Green
