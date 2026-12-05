# R15 Bytecode pipeline/loader — benchmark & validation guide (hardware required)

- Date: 2026-12-05
- Branch/PR: `feat/r15-bytecode-pipeline-loader` (local implementation; PR to be opened)
- Base: `origin/main` `833f2992583d5e9917ebc457c6ed6abca016c62e` (main CI in progress at check time; PR #127 checks were green before merge)
- Item: [`docs/plan/ready/r15-bytecode-pipeline-loader.md`](../plan/ready/r15-bytecode-pipeline-loader.md)

## Status

**Not executed on hardware (no CYD/serial attached in this agent session).** This document is the required benchmark/validation guide and evidence template. Hardware acceptance remains pending.

## What was implemented (code)

- Opt-in Kconfig: `CONFIG_COS_BERRY_BYTECODE_CACHE` (`components/berry_lang/Kconfig`, default `n`).
- When enabled, `berry_conf.h` enables `BE_USE_BYTECODE_SAVER`/`BE_USE_BYTECODE_LOADER` (default off when config unset).
- `components/berry_lang/src/berry_runtime.cpp`: for `berry_runtime_run_file()` (app/script load path), try a fresh sibling `.bec` when enabled; on load failure fall back to source compile. After successful source compile, best-effort save `.bec` next to source.
- Freshness/compatibility (v1 conservative): load `.bec` only when both source and `.bec` resolve and `.bec` mtime >= source mtime. Berry bytecode loader checks magic + bytecode version (pinned Berry rev `65fce31732a9bdb91cb42cfc86e2b40f16c57514`, bytecode v4) before execution; bad/incompatible/corrupt files fail load and fall back to source. No COS-specific salt in v1 (rationale: pinned Berry format version already gates incompatible artifacts; adding a wrapper would break Berry loader).
- Fallback is logged (`Bytecode load fallback...`, `Bytecode cache rejected, falling back to source...`).
- `native_cos_import()` decision: **deferred (explicit)** for R15 v1 to keep the change minimal/risk-bounded. Import path still compiles source (unchanged). Same helpers/format can be wired in a follow-up if benchmark shows value.

## Local automated evidence (run in worktree)

| Command | Result |
| --- | --- |
| `make format-check` | PASS |
| `make test` | PENDING at report creation (running in background) |

(Record final pass/fail in PR/docs before merge.)

## Hardware benchmark (required by AC) — exact procedure

### Environment record (fill in)

- Board: ESP32-2432S028R (CYD)
- ESP-IDF: v6.1 (`idf.py --version`)
- Commit: `<git sha>`
- Config: `CONFIG_COS_BERRY_BYTECODE_CACHE=y` for bytecode run; `n` for baseline
- Serial port: `<COMx>`
- Flash/storage state: note free space, existing `/flash` contents

### Build/flash

```powershell
# Baseline (feature off)
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults" build
idf.py -p <COMx> flash monitor

# Bytecode cache enabled (set via menuconfig or sdkconfig.defaults overlay)
idf.py menuconfig   # enable "COS Berry Bytecode Cache (R15 experimental)"
idf.py -p <COMx> build flash monitor
```

Or use `make build` / `make flash` / `make monitor` from an ESP-IDF v6.1 environment.

### Representative cases (minimum)

1. **autoexec boot script** (normal boot path).
2. **One command script** (e.g. `/flash/scripts/hello.be` or a small script invoked via shell).
3. **One UI app** where feasible (launch from shell/UI).

For each case, run twice: cold (no `.bec` present) and warm (`.bec` present and fresh).

### Metrics to capture (before/after table)

| Case | Mode | Load/start time (ms, method) | heap_free before | heap_free after | largest_block before/after | min watermark during load/run | flash used / `.bec` size | Notes |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |

Timing method: use log timestamps around `Loaded Berry file` / `Loaded bytecode cache` / `Berry script completed` (or add temporary GPIO/timer instrumentation if needed; record method).

Heap metrics: capture `heap_free`, `heap_largest`, `internal_largest`, `berry_gc` from R5 lifecycle logs (`[R5] ...`) and/or add a one-shot `system`/heap command before/after. Record min watermark if available.

Flash/storage: record source size and generated `.bec` size (`ls /flash/...`), and total flash image size from build output.

### Forced fallback cases (required)

Run with `CONFIG_COS_BERRY_BYTECODE_CACHE=y`:

1. **Missing `.bec`**: delete sibling `.bec`; run script; expect source compile path (`Loaded Berry file`) and regenerated `.bec`.
2. **Corrupt `.bec`**: truncate/overwrite `.bec` with garbage bytes; run script; expect `Bytecode load fallback...` / fallback to source, no crash/hang.
3. **Stale `.bec`**: update source so mtime becomes newer than `.bec`; expect source path used and `.bec` regenerated.
4. **Incompatible bytecode**: use a `.bec` from a different Berry version/format (or crafted bad header); expect loader rejection + source fallback, no execution of bad bytecode.

Capture serial log for each fallback case.

### Pass/fail criteria (from ready item)

- No correctness regression; no crash.
- Fallback verified for bad/missing/stale/incompatible `.bec`.
- Heap min watermark / largest-block regressions >10% or load-time regression >10% require explicit justification and acceptance before merge.
- Any flash/storage increase documented.
- If no meaningful win, close as "no-go" with evidence (no risky merge).

## Result template

| Metric | Baseline (source) | Bytecode cache (warm) | Delta | Pass/Fail |
| --- | ---: | ---: | ---: | --- |
| autoexec load time |  |  |  |  |
| command script load time |  |  |  |  |
| UI app load time |  |  |  |  |
| min heap watermark |  |  |  |  |
| largest block min |  |  |  |  |
| flash image / storage delta |  |  |  |  |

**Conclusion:** NOT RUN (hardware pending).

## Human actions remaining

- Run hardware benchmark on CYD and fill this report with raw numbers/logs.
- Review/approve PR; merge is human action.
- Decide go/no-go based on measured win vs complexity.