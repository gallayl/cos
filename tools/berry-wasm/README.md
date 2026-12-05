# Berry WASM Stage 0 spike (R19)

Reproducible Berry-to-WebAssembly build + Node smoke harness for the pinned Berry revision used by COS firmware.
This is a **toolchain/parity spike only**: no ESP32/FreeRTOS/peripheral emulation, no COS UI/platform parity, not hardware-validated.

## Pinned inputs

- Berry revision: `65fce31732a9bdb91cb42cfc86e2b40f16c57514` (same as `components/berry_lang/CMakeLists.txt`)
- Berry config parity input: `components/berry_lang/src/berry_conf.h` (firmware config; see report for deltas)
- Emscripten/emsdk: exact version pinned in `build.ps1` (`$EmsdkVersion` variable)

## Build

Prereqs: Python 3, emsdk/emscripten activated (`emcc` on PATH) at the pinned version.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/berry-wasm/build.ps1
```

(`pwsh` also works if installed. The Make target uses `powershell` on Windows.)

Outputs (gitignored): `build/berry-wasm/berry.js`, `build/berry-wasm/berry.wasm`.

## Smoke

```powershell
node tools/berry-wasm/smoke.mjs build/berry-wasm/berry.js
```

Expected: prints `SMOKE_RESULT=42` and `PASS: berry_eval returned 0`.
