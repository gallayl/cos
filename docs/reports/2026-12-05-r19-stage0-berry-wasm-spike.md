# R19 Stage 0 — Berry WASM toolchain/parity spike

- Date: 2026-12-05
- Branch: `feat/r19-berry-wasm-stage0`
- Base: `origin/main` @ `ff01376c980f132d4beac7f05905d5c96ed2a35c` (CI run 47507409831 completed green on rerun; initial shell_fs failure was a flake, rerun passed)
- Scope: **Stage 0 only** (toolchain/parity spike). Not a simulator product.

## Label / limits (explicit)

- Not hardware-validated.
- No ESP32/FreeRTOS/peripheral emulation.
- No COS UI/platform capability parity claimed.
- No committed WASM binaries.

## Pinned / parity inputs

- Berry revision (pinned): `65fce31732a9bdb91cb42cfc86e2b40f16c57514` (matches `components/berry_lang/CMakeLists.txt` and `test/CMakeLists.txt` `BERRY_REVISION`).
- Firmware Berry config parity input: `components/berry_lang/src/berry_conf.h` (used as `-include` / coc config input by the build script).
- Berry source layout/patch parity: build script applies the same `be_byteslib.c` strict-aliasing patch as `components/berry_lang/CMakeLists.txt`; runs `tools/coc/coc` generation with `src`, `default`, and the firmware conf (same inputs as firmware CMake).
- Intentional deltas (Stage 0): compiles Berry core + `default/be_modtab.c` + `default/be_port.c` + a minimal `tools/berry-wasm/wasm_shim.c` eval entrypoint. Does **not** compile COS ESP32/native modules (`berry_ui.cpp`, `berry_fs.cpp`, `berry_network.cpp`, etc.) or ESP-IDF port code; those require the later platform-abstraction stage.

## Toolchain / environment

- OS: Windows 11 (win32)
- Node: `v24.10.0` (smoke harness runtime)
- Python: `Python 3.14.7` (Berry coc codegen)
- Emscripten/emsdk: **not installed** in this environment (`emcc`/`emsdk` not found). Build script pins exact version `3.1.74` (`EmsdkVersion` in `tools/berry-wasm/build.ps1`) and fails with a clear mismatch/missing message.

## Commands run (exact) and outcomes

| Command | Outcome |
|---|---|
| `make format-check` | PASS (exit 0) |
| `make test` | FAIL on 1st run (exit 8): `test_berry_http_logic` exited `0xc0000139` after ~179s (known intermittent Windows flake; see R24 progress notes). Direct rerun of that test passed (18/18). Full `ctest --test-dir test/build --output-on-failure` rerun PASS (34/34). |
| `.\test\build\test_berry_http_logic.exe` | PASS (18/18, 0 failures) |
| `ctest --test-dir test/build --output-on-failure` | PASS (34/34) |
| `powershell -NoProfile -ExecutionPolicy Bypass -File tools/berry-wasm/build.ps1` | FAIL (expected in this env): clear missing-toolchain message; requires emsdk `3.1.74` (`emcc` not found). Exit 1. |
| `node tools/berry-wasm/smoke.mjs build/berry-wasm/berry.js` | NOT RUN (build artifact not produced; emsdk missing) |

## Evidence update (2026-12-07, this workspace)

- Branch: `docs/r19-stage0-emsdk-evidence` (from `origin/main@568292e`)
- Emsdk location: `E:\dev\emsdk` (installed; `3.1.74` present). Activated with `emsdk activate 3.1.74` + `emsdk_env.bat`.
- emcc: `emcc (Emscripten gcc/clang-like replacement + linker emulating GNU ld) 3.1.74 (1092ec30a3fb1d46b1782ff1b4db5094d3d06ae5)`
- Node: `v24.10.0`

| Command (run in emsdk 3.1.74 activated shell) | Outcome |
|---|---|
| `powershell -NoProfile -ExecutionPolicy Bypass -File tools/berry-wasm/build.ps1` | PASS (after fixes below). Built `build/berry-wasm/berry.js` + `build/berry-wasm/berry.wasm` (gitignored). |
| `node tools/berry-wasm/smoke.mjs build/berry-wasm/berry.js` | PASS. Output: `SMOKE_RESULT=42` / `PASS: berry_eval returned 0` (exit 0). |
| `make format-check` | PASS (exit 0). |

Fixes required to complete evidence (scoped to Stage 0 spike):
- `tools/berry-wasm/build.ps1`: wrapped `-I...` include args in explicit parens so PowerShell 5.1 preserves them as separate array elements (PS5.1 collapsed the original form into one string, breaking clang include resolution).
- `tools/berry-wasm/wasm_shim.c`: added `#include <string.h>`; removed undeclared `be_dumpstack` error-path call (not declared in pinned Berry; error path not exercised by smoke).
- `tools/berry-wasm/smoke.mjs`: replaced `if x != 42 raise("assert", "bad result") end` (Berry statement-form parsing caused exception) with `assert(x == 42, "bad result")` to keep the same check in valid Berry syntax.

## Build script missing-toolchain message (evidence)

```
emcc not found. R19 Stage 0 requires Emscripten/emsdk 3.1.74.
Install/activate emsdk 3.1.74, then rerun:
  git clone https://github.com/emscripten-core/emsdk.git <emsdk-dir>
  cd <emsdk-dir>; ./emsdk install 3.1.74; ./emsdk activate 3.1.74
  # PowerShell: . ./emsdk_env.ps1
Then rerun: powershell -NoProfile -ExecutionPolicy Bypass -File tools/berry-wasm/build.ps1
```

## Artifacts / paths

- Build script: `tools/berry-wasm/build.ps1`
- Smoke harness: `tools/berry-wasm/smoke.mjs`
- Minimal shim: `tools/berry-wasm/wasm_shim.c`
- Usage: `tools/berry-wasm/README.md`
- Make targets: `make berry-wasm`, `make berry-wasm-smoke`
- Intended output (gitignored): `build/berry-wasm/berry.js`, `build/berry-wasm/berry.wasm`

## Known limitations / blockers

- Resolved (2026-12-07): build+smoke executed on this machine with emsdk 3.1.74 activated (see evidence update). Three small Stage 0 scaffold fixes were required (build.ps1 PS5.1 arg array, shim include/undeclared symbol, smoke Berry syntax); recorded above.
- Smoke harness is a minimal Node/ESM loader for the Emscripten modularized output; it validates VM init + trivial Berry eval only (uses `ccall` for string marshalling).
- No COS module/platform parity, no browser Worker/UI integration, no hardware validation (by design for Stage 0).
- `test_berry_http_logic` intermittent Windows `0xc0000139` flake observed on full `make test`; direct exe and full ctest rerun passed.

## Review fixes

- Smoke harness: use `ccall('berry_eval','number',['string'],[code])` (string marshalling); `_berry_eval` direct call would not marshal JS strings.
- Build script: reset/clean existing berry checkout before checkout/patch/coc for reproducible reruns.
- Docs: corrected Berry rev reference (BERRY_REVISION in test/CMakeLists.txt), aligned R19 status wording, documented Windows `powershell` Make target.
