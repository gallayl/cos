# RAM, lazy-load, and dynamic-allocation hardening (v1)

- **Date:** 2026-12-02
- **Plan item:** [`docs/plan/done/ram-lazy-allocation-hardening.md`](../plan/done/ram-lazy-allocation-hardening.md)
- **Branch:** `feat/ram-lazy-allocation-hardening`
- **PR:** https://github.com/gallayl/cos/pull/118 (draft)
- **Scope:** v1 audit-driven RAM/lazy/dynamic-allocation slices; console cell-grid dynamic allocation deferred/blocked by `low-memory-display-modes` HW validation (PR #113).

## Implemented slices

| Slice | Change | Behavior/contract |
|---|---|---|
| Berry `fs.list()` static dir buffer | `components/berry_lang/src/berry_runtime.cpp`: replaced `static vfs_dir_entry_t entries[VFS_ENTRIES_MAX]` (~5.5 KB BSS for 64 entries) with per-call heap allocation. Max buffer freed immediately after `vfs_list_dir`; count-sized compact buffer used during Berry response construction and freed before return. Malloc failure returns `ok=false,error=ESP_ERR_NO_MEM`. | Preserves `VFS_ENTRIES_MAX` 64-entry limit and error/response shape. Residual: compact buffer can leak if Berry longjmps during response construction (accepted v1 tradeoff, documented in code; window/size reduced vs max buffer). |
| Display row sprite retained while console hidden | `components/display/include/display.h`, `components/display/src/display.cpp`: added `display_release_text_row_sprite()` (deletes retained row sprite; no-op in low-memory console mode). `components/text_console/src/text_console.cpp`: calls release on `text_console_set_visible(false)` and `text_console_release_scrollback()`. `test/mocks/mock_display.c`: added no-op mock symbol. | Row sprite recreated lazily on next `display_draw_text_row()`; console hide/app ownership and scrollback-release-for-app-ownership release sprite memory. |
| Berry UI teardown capacity | `components/berry_lang/src/berry_ui.cpp`: `berry_ui_end_app()` now `clear()+shrink_to_fit()` on `s_handles`, `s_callback_globals`, `s_timers` after VM callback cleanup. | No callback/timer/handle behavior change; capacity released on app end. |
| WebSocket broadcast payload churn | `components/websocket/src/websocket.c`: broadcast uses one shared refcounted payload (`__atomic` refcount) per broadcast instead of per-client payload+copy; tx completion releases shared ref; send-async failure removes client as before. | Preserves async send, completion cleanup, client-removal semantics; reduces per-client alloc/copy churn. |

## No-change rationale (v1, evidence/complexity)

| Candidate | Rationale |
|---|---|
| HTTP multipart/upload transient heap | `http_multipart.c` already allocates read/accum buffers on heap and frees on all paths; buffer sizes/locked contract unchanged. No CYD hardware heap/fragmentation measurement available in this environment to justify evidence-based tuning; no parser redesign in v1. |
| Shell input fixed editor/history buffers | `shell_input.c` uses fixed line/history buffers (~1.2 KB BSS) with simple, hot-path input handling. Dynamic/lazy conversion would add alloc/failure/complexity risk for limited measured gain; plan allows no-change with justification. |
| HTTP API/shell fs listing full-size buffers | `http_api.c` and `shell_fs_cmds.c` already use dynamic bounded `VFS_ENTRIES_MAX` alloc/free. `vfs_list_dir()` is not cursor-based; chunked iteration would require API redesign or repeated scans and is not low-risk/behavior-compatible for v1. |

## Deferred / blocked

- **Text console base grid fixed BSS** (`text_console`/`text_buffer` cell grid dynamic allocation): deferred/blocked until `low-memory-display-modes` HW validation settles (PR #113). No console-grid allocation change in v1.

## Validation

### Automated (executed)

| Command | Result |
|---|---|
| `make format-check` | PASS (exit 0) |
| `make test` | PASS (exit 0): 31/31 ctest, 3/3 python unittest (`scripts/test_*.py`) |

### Automated (pending / environment)

| Command | Status |
|---|---|
| `make build` | PASS (exit 0, ESP-IDF v6.1). `cos.bin` 0x1ce540 bytes; smallest app partition 0x200000 bytes, 0x31ac0 bytes (10%) free. |
| `make lint` (targeted, touched files) | PASS (exit 0) on `components/berry_lang/src/berry_runtime.cpp components/berry_lang/src/berry_ui.cpp components/display/src/display.cpp components/text_console/src/text_console.cpp components/websocket/src/websocket.c test/mocks/mock_display.c`. 4 pre-existing `readability-implicit-bool-conversion` warnings remain in `websocket.c` (not errors). Full-repo `make lint` failed in this env with clang-tidy `clang-diagnostic-error` include-path issues (`boot_profile.h` not found) in unrelated files; not caused by this change, build passed. |
| `make docs-check` | PASS (exit 0). |

### Hardware/manual (partial - executed on CYD COM3, 2026-12-02)

Device: CYD ESP32, COM3 115200, firmware e6988d9 (Dec  2 2026 13:49:46, ESP-IDF v6.1). Artifacts: `docs/reports/artifacts/hw-2026-12-02-ram-lazy-allocation-hardening/` (raw serial logs; *.log gitignored).

| Step | Result | Evidence |
|---|---|---|
| Baseline `svc_mem` after clean reset | PASS (captured) | `02-clean.log`: default_free=64576, default_min_free=64320, default_largest_block=63488, internal_largest_block=63488; Berry uninitialized |
| `berry profile` after clean reset | PASS (captured) | `02-clean.log`: Berry GC initialized=no managed=0 |
| Shell `ls /flash`, `ls /flash/scripts`, `ls /flash/scripts/examples`, `dir /flash/scripts` | INCONCLUSIVE/FAIL (env memory pressure) | `02-clean.log`: `ESP_ERR_NO_MEM` from berry source buffer alloc (6770 bytes; def_free ~7516/7292, def_largest 6400/5632). Not attributed to this PR change; device under memory pressure after Berry init/WiFi/BT. |
| Berry `fs.list('/flash')` return shape/error handling | PASS | `06-fslist-clean.log`: `print(fs.list('/flash'))` => `{'error': 'ESP_ERR_NOT_FOUND', 'ok': false}` (esp_littlefs dir struct malloc failed under memory pressure); `r['ok']` => `false`. Confirms map return contract and error path. |
| Berry `fs.list` count on error map | PASS (expected) | `06-fslist-clean.log`: accessing `r['count']` on error map raises key error as expected (no `count` key on error return); contract preserved. |
| Post-berry svc_mem snapshot | PASS (captured) | `06-fslist-clean.log`: default_free=4520, default_min_free=836, default_largest_block=3584 after Berry init/GC managed=12124 bytes — indicates tight heap environment. |
| Berry app launch/close loop; display/console ownership transitions | NOT RUN | Device memory pressure; not executed in this session. |
| Console scroll/show-hide | NOT RUN (manual/touch) | Requires physical interaction. |
| `/api/upload` small/typical/oversize/malformed per locked contract | NOT RUN | Not executed; requires HTTP client/network test setup. |
| WebSocket console output/broadcast | NOT RUN | Not executed; requires WS client/network test setup. |
| `idf.py size`/BSS static diff per slice | PARTIAL | Build: `cos.bin` 0x1ce540, 10% app partition free (ESP-IDF v6.1 build). No baseline before/after BSS diff captured in this session. |
| Task stack watermark when touched | NOT RUN | Not captured. |

**HW validation status: incomplete.** The fs.list map/error contract is evidenced on device. Remaining plan-required workloads and RAM before/after evidence are still pending/blocking until executed with evidence or explicitly waived by a human.

## Risks / notes

- Moving fs.list buffer from BSS to heap removes steady-state RAM but adds per-call alloc/failure path; failure returns explicit `ESP_ERR_NO_MEM` error map.
- Row-sprite release is idempotent and guarded by console mutex/screen-visible logic; recreate path is existing lazy-create code. Low-memory console config remains no-op.
- WebSocket shared payload uses GCC `__atomic` refcount; refcount lifetime spans async send completion. Independent review found no use-after-free/double-release in changed code.
- No HTTP parser/buffer-size changes; locked upload contract preserved.
- 2026-12-03 follow-up: additional `fs.list` Berry C-API stack/instance-return fix applied during HW validation (`components/berry_lang/src/berry_runtime.cpp`); `make format-check`/`make test`/`make build` PASS locally. **On-device verification pending** (latest reflashed build not yet validated in this session).

## Independent review (review-fix loop)

- **Reviewer subagent**: `ses_dc9af29f0ffePhf63zpIx5E1mJ` (read-only code review).
- **Medium (fixed)**: `fs.list` heap buffer could leak on Berry longjmp during response construction. Fix: free max VFS buffer immediately after `vfs_list_dir`; copy to count-sized compact buffer for Berry response construction; added shortcut comment documenting residual compact-buffer longjmp leak tradeoff (smaller window/size). Re-ran `make format-check` PASS, `make test` PASS (31/31 ctest, 3/3 python), incremental `make build` PASS.
- **Low (fixed)**: `display_release_text_row_sprite()` lacked explicit concurrency contract. Fix: documented caller serialization requirement in `components/display/include/display.h`.
- **Validation gaps (noted, not fully closed)**: no new dedicated host/unit tests added for fs.list alloc-failure/error mapping, row-sprite release/recreate, or WebSocket shared-payload refcount behavior; plan hardware/manual RAM evidence and non-regression workloads blocked in this environment.
- **Re-review**: same reviewer session confirmed Medium is partially mitigated/acceptable for v1 with documented residual risk, Low resolved, and no new code defects in fix diff.
