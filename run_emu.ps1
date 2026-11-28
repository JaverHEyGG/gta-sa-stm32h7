param(
    [switch]$Lcd,
    [switch]$Fast,
    [switch]$Dashboard,
    [double]$Ms = 0,
    [string]$SdDir = "",
    [string]$Screenshot = "",
    [string]$UartIn = "",
    [string]$EmuExe = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Elf = Join-Path $Root "build\gta_sa_stm32h7.elf"

if (-not (Test-Path $Elf)) {
    Write-Host "[INFO] Firmware not built yet, running build.ps1..." -ForegroundColor Yellow
    & (Join-Path $Root "build.ps1")
}

if (-not $EmuExe) {
    # Locate sibling stm32h7-emulator (https://github.com/JaverHEyGG/stm32h7-emulator)
    $Parent = Split-Path -Parent $Root
    $Candidates = @(
        (Join-Path $Parent "стм32 емулятор\build\stm32h7_emu.exe"),
        (Join-Path $Parent "stm32h7-emulator\build\stm32h7_emu.exe")
    )
    foreach ($c in $Candidates) {
        if (Test-Path $c) { $EmuExe = $c; break }
    }
}

if (-not $EmuExe -or -not (Test-Path $EmuExe)) {
    throw "stm32h7_emu.exe not found! Clone and build https://github.com/JaverHEyGG/stm32h7-emulator"
}

$ArgsList = @($Elf)
if ($Lcd)        { $ArgsList += "--lcd" }
if ($Fast)       { $ArgsList += "--fast" }
if ($Dashboard)  { $ArgsList += "--dashboard" }
if ($Ms -gt 0)   { $ArgsList += @("--ms", "$Ms") }
if ($SdDir)      { $ArgsList += @("--sd-dir", $SdDir) }
if ($Screenshot) { $ArgsList += @("--screenshot", $Screenshot) }
if ($UartIn)     { $ArgsList += @("--uart-in", $UartIn) }

Write-Host "[RUN] $EmuExe $($ArgsList -join ' ')" -ForegroundColor Cyan
& $EmuExe @ArgsList
