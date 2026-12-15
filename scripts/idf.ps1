# Runs idf.py inside firmware/ after loading the ESP-IDF environment.
# Reads IDF_PATH and IDF_PORT (e.g. COM5) from the root .env (or the process environment).
# Usage: pwsh scripts/idf.ps1 <idf.py args...>
$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")

# Git Bash / MSYS exports MSYSTEM; ESP-IDF rejects that environment. Clear it so
# the same wrapper works from PowerShell, cmd, and Git Bash.
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
Remove-Item Env:MSYS -ErrorAction SilentlyContinue

# Minimal .env loader (KEY=VALUE, '#' comments, optional quotes); real env vars win.
$envFile = Join-Path $root ".env"
if (Test-Path $envFile) {
    foreach ($line in Get-Content $envFile) {
        if ($line -match '^\s*(IDF_PATH|IDF_PORT)\s*=\s*(.*?)\s*$') {
            $name = $Matches[1]; $val = $Matches[2].Trim('"', "'")
            if ($val -and -not [Environment]::GetEnvironmentVariable($name)) {
                [Environment]::SetEnvironmentVariable($name, $val, "Process")
            }
        }
    }
}

$pythonExe = "python"
if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    if (-not $env:IDF_PATH -or -not (Test-Path "$env:IDF_PATH\export.ps1")) {
        Write-Error "ESP-IDF not found. Set IDF_PATH in .env (e.g. IDF_PATH=C:\Espressif\frameworks\esp-idf-v5.4)."
        exit 1
    }
    # ESP-IDF Manager (EIM) layout: <base>\python\python.exe, <base>\tools\{python_env,tools}, <base>\<ver>\esp-idf.
    # EIM may install only the toolchain for the chosen target (esp32p4 = RISC-V), which makes the stock
    # export.ps1 fail on missing xtensa/openocd tools, so build the environment manually in that case.
    $base = $null
    $dir = Get-Item $env:IDF_PATH
    while ($dir) {
        if (Test-Path (Join-Path $dir.FullName "tools\python_env")) { $base = $dir.FullName; break }
        $dir = $dir.Parent
    }
    if ($base) {
        $tools = Join-Path $base "tools"
        $venv = Get-ChildItem (Join-Path $tools "python_env") -Directory | Sort-Object Name -Descending | Select-Object -First 1
        $pythonExe = Join-Path $venv.FullName "Scripts\python.exe"
        $extra = @(Join-Path $venv.FullName "Scripts")
        foreach ($glob in "riscv32-esp-elf\*\riscv32-esp-elf\bin", "cmake\*\bin", "ninja\*", "idf-exe\*", "ccache\*\*", "esp-clang\*\esp-clang\bin") {
            $extra += Get-ChildItem (Join-Path $tools "tools\$glob") -Directory -ErrorAction SilentlyContinue | ForEach-Object FullName
            if (Test-Path (Join-Path $tools "tools\$glob")) { $extra += (Resolve-Path (Join-Path $tools "tools\$glob")).Path }
        }
        $env:IDF_TOOLS_PATH = $tools
        $env:IDF_PYTHON_ENV_PATH = $venv.FullName
        $rom = Get-ChildItem (Join-Path $tools "tools\esp-rom-elfs") -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($rom) { $env:ESP_ROM_ELF_DIR = $rom.FullName }
        $env:PATH = (($extra | Select-Object -Unique) -join ";") + ";" + (Join-Path $env:IDF_PATH "tools") + ";" + $env:PATH
        $env:ESP_IDF_VERSION = (Split-Path (Split-Path $env:IDF_PATH) -Leaf) -replace '^v',''
    } else {
        . "$env:IDF_PATH\export.ps1" | Out-Null
    }
}

$idfArgs = @()
if ($env:IDF_PORT -and ($args -contains "flash" -or $args -contains "monitor")) { $idfArgs += @("-p", $env:IDF_PORT) }
$idfArgs += $args

Push-Location (Join-Path $root "firmware")
try { & $pythonExe (Join-Path $env:IDF_PATH "tools\idf.py") @idfArgs; exit $LASTEXITCODE } finally { Pop-Location }
