#!/usr/bin/env pwsh
# R19 Stage 0: reproducible Berry WASM build spike (parity inputs pinned).
# Outputs: build/berry-wasm/berry.js + berry.wasm (gitignored).
# Requires: emsdk/emscripten activated (emcc in PATH) and Python 3.

$ErrorActionPreference = 'Stop'

$BerryRev = '65fce31732a9bdb91cb42cfc86e2b40f16c57514'
$EmsdkVersion = '3.1.74' # pinned exact version (chosen at implementation time; see report)
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$BuildDir = Join-Path $RepoRoot 'build\berry-wasm'
$BerrySrc = Join-Path $BuildDir 'berry-src'
$GenDir = Join-Path $BerrySrc 'generate'
$Conf = Join-Path $RepoRoot 'components\berry_lang\src\berry_conf.h'
$Shim = Join-Path $PSScriptRoot 'wasm_shim.c'

function Fail($msg) { [Console]::Error.WriteLine($msg); exit 1 }

# --- toolchain checks ---
$emcc = Get-Command emcc -ErrorAction SilentlyContinue
if (-not $emcc) {
  Fail @"
emcc not found. R19 Stage 0 requires Emscripten/emsdk $EmsdkVersion.
Install/activate emsdk $EmsdkVersion, then rerun:
  git clone https://github.com/emscripten-core/emsdk.git <emsdk-dir>
  cd <emsdk-dir>; ./emsdk install $EmsdkVersion; ./emsdk activate $EmsdkVersion
  # PowerShell: . ./emsdk_env.ps1
Then rerun: powershell -NoProfile -ExecutionPolicy Bypass -File tools/berry-wasm/build.ps1
"@
}

$emccVer = (& emcc --version | Select-Object -First 1)
if ($emccVer -notmatch "(?<!\d)$([regex]::Escape($EmsdkVersion))(?!\d)") {
  Fail "Emscripten version mismatch. Expected exact $EmsdkVersion, got: $emccVer`nActivate emsdk $EmsdkVersion and rerun."
}
Write-Host "Using $emccVer"

$python = Get-Command python -ErrorAction SilentlyContinue
if (-not $python) { $python = Get-Command python3 -ErrorAction SilentlyContinue }
if (-not $python) { Fail 'Python 3 not found (needed for Berry coc code generation).' }

# --- berry source (pinned) ---
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
if (-not (Test-Path (Join-Path $BerrySrc 'src\berry.h'))) {
  git clone https://github.com/berry-lang/berry.git $BerrySrc
  if ($LASTEXITCODE -ne 0) { Fail 'git clone berry failed' }
}
git -C $BerrySrc fetch --tags --quiet
if ($LASTEXITCODE -ne 0) { Fail 'git fetch berry failed' }
git -C $BerrySrc checkout --detach $BerryRev
if ($LASTEXITCODE -ne 0) { Fail "git checkout $BerryRev failed" }
git -C $BerrySrc reset --hard HEAD
if ($LASTEXITCODE -ne 0) { Fail 'git reset berry failed' }
git -C $BerrySrc clean -fd
if ($LASTEXITCODE -ne 0) { Fail 'git clean berry failed' }
git -C $BerrySrc checkout --detach $BerryRev
if ($LASTEXITCODE -ne 0) { Fail "git checkout $BerryRev failed" }
$head = (git -C $BerrySrc rev-parse HEAD).Trim()
if ($head -ne $BerryRev) { Fail "Berry revision mismatch: expected $BerryRev got $head" }

# COS patch: avoid strict-aliasing UB/error in pinned upstream be_byteslib.c (same as firmware CMake).
$byteslib = Join-Path $BerrySrc 'src\be_byteslib.c'
$bytes = Get-Content $byteslib -Raw
$patched = $bytes.Replace('            ret_f = *(float*) &ret_i;', "            union { uint32_t u; float f; } _cos_u; _cos_u.u = (uint32_t)ret_i; ret_f = _cos_u.f;")
if ($patched -ne $bytes) { Set-Content $byteslib $patched -NoNewline }

# --- code generation (same inputs as firmware: coc + berry_conf.h) ---
New-Item -ItemType Directory -Force -Path $GenDir | Out-Null
& $python.Source (Join-Path $BerrySrc 'tools/coc/coc') -o $GenDir (Join-Path $BerrySrc 'src') (Join-Path $BerrySrc 'default') -c $Conf
if ($LASTEXITCODE -ne 0) { Fail 'Berry coc generation failed' }

# --- compile ---
$src = @(Get-ChildItem (Join-Path $BerrySrc 'src\*.c') | ForEach-Object { $_.FullName })
$src += (Join-Path $BerrySrc 'default\be_modtab.c')
$src += (Join-Path $BerrySrc 'default\be_port.c')
$src += $Shim
$includes = @(
  ('-I' + (Join-Path $BerrySrc 'src')),
  ('-I' + (Join-Path $BerrySrc 'default')),
  ('-I' + $GenDir),
  ('-I' + (Join-Path $RepoRoot 'components\berry_lang\src'))
)

$outJs = Join-Path $BuildDir 'berry.js'
$args = @(
  '-O2',
  '-DBE_CONFIG_FILE="berry_conf.h"',
  '-include', $Conf
) + $includes + $src + @(
  '-sWASM=1',
  '-sMODULARIZE=1',
  '-sEXPORT_ES6=1',
  '-sENVIRONMENT=node',
  '-sEXPORTED_FUNCTIONS=_berry_eval,_malloc,_free',
  '-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,stringToUTF8,lengthBytesUTF8',
  '-sALLOW_MEMORY_GROWTH=1',
  '-sNO_EXIT_RUNTIME=1',
  '-o', $outJs
)
Write-Host "Compiling Berry WASM -> $outJs"
& emcc @args
if ($LASTEXITCODE -ne 0) { Fail 'emcc compilation failed' }

Write-Host "Built: $outJs"
Write-Host "Smoke: node tools/berry-wasm/smoke.mjs $outJs"
