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

- Emscripten/emsdk 3.1.74 not installed in this environment: build+smoke not executed here. Install/activate emsdk 3.1.74 then run `make berry-wasm` and `make berry-wasm-smoke` (or the commands in README) to complete acceptance evidence.
- Smoke harness is a minimal Node/ESM loader for the Emscripten modularized output; it validates VM init + trivial Berry eval only (uses `ccall` for string marshalling).
- No COS module/platform parity, no browser Worker/UI integration, no hardware validation (by design for Stage 0).
- `test_berry_http_logic` intermittent Windows `0xc0000139` flake observed on full `make test`; direct exe and full ctest rerun passed.

## Review fixes

- Smoke harness: use `ccall('berry_eval','number',['string'],[code])` (string marshalling); `_berry_eval` direct call would not marshal JS strings.
- Build script: reset/clean existing berry checkout before checkout/patch/coc for reproducible reruns.
- Docs: corrected Berry rev reference (BERRY_REVISION in test/CMakeLists.txt), aligned R19 status wording, documented Windows `powershell` Make target.
