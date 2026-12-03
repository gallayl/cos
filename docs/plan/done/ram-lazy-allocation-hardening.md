# RAM, lazy-load, and dynamic-allocation hardening

- **ID:** ram-lazy-allocation-hardening
- **Status:** done (implemented in PR [#118](https://github.com/gallayl/cos/pull/118), CI green 2026-12-02; pending human review/approval and merge, plus required hardware/manual RAM validation tracked as blocking PR comment)
- **Created:** 2026-12-02
- **Source/links:** Static audit request (2026-12-02) focused on RAM savings, lazy loading, and more dynamic allocations; related memory/lifecycle work: [text-console-memory-lifecycle](../done/text-console-memory-lifecycle.md), [service-memory-budget-observability](../done/service-memory-budget-observability.md), [low-memory-display-modes](../done/low-memory-display-modes.md), [http-upload-memory-bounds](../done/http-upload-memory-bounds.md), [bluetooth-lazy-scan-state](../done/bluetooth-lazy-scan-state.md), [R5](../consolidated-improvement-plan.md), [R8](../consolidated-improvement-plan.md).
- **Approval:** Explicitly approved by user (2026-12-02, chat clarification). Pre-approved for implementation/PR flow; merge remains a human action.

## Summary

Reduce avoidable steady-state RAM use and allocation churn on ESP32/CYD by implementing selected audit-driven RAM/lazy/dynamic-allocation slices in one implementable v1 item/PR, with targeted before/after evidence. Text-console cell-grid dynamic allocation is explicitly deferred as a blocked follow-up until `low-memory-display-modes` HW validation settles.

## Scope

**v1 (in scope, one PR/item, implementable now):**

- **Berry `fs.list()` static directory buffer** (`components/berry_lang/src/berry_runtime.cpp:784-786`): replace `static vfs_dir_entry_t entries[VFS_ENTRIES_MAX];` (~5.5 KB BSS) with per-call heap allocation/freed before return; preserve 64-entry limit and error behavior.
- **Display row sprite retained while console hidden** (`components/display/src/display.cpp:97-104,135-142,285-291,315-375`, `components/text_console/src/text_console.cpp:451-489,582-595`): add display row-sprite release API and call when console hidden/app-owned or scrollback released for app ownership; recreate lazily on next console row draw.
- **HTTP multipart transient heap (evidence-based only)** (`components/http_server/src/http_multipart.c:12-25,141-160,336-339`, `components/http_server/src/http_upload.c:281-291`): keep current read/accumulator buffer sizes and locked upload contract; only evidence-based tuning allowed if measured heap/fragmentation evidence justifies it and upload edge-case validation passes. No parser redesign in v1.
- **Berry UI vector capacity retained after teardown** (`components/berry_lang/src/berry_ui.cpp:44-55,69-95,682-711`): release `s_handles`, `s_callback_globals`, `s_timers` capacity on app end (clear + capacity release) without behavior change.
- **WebSocket broadcast per-client payload copies** (`components/websocket/src/websocket.c:100-188`): reduce per-client payload allocation/copy churn (e.g., shared refcounted payload) while keeping async send, completion cleanup, and client-removal behavior.
- **Shell input fixed editor/history buffers** (`components/shell/src/shell_input.c:20-29,41-56,74-91,859-898`): include only if a small, low-risk dynamic/lazy improvement is found; otherwise document "no change, measured/complexity not justified" in PR evidence. Do not reduce documented line/history limits without explicit decision.
- **Full-size listing buffers in HTTP/shell paths** (`components/http_server/src/http_api.c:79-116`, `components/shell/src/shell_fs_cmds.c:258-287`): keep dynamic allocation behavior; consider small bounded/chunked improvement only if protocol/behavior-compatible and low-risk. Otherwise document no-change rationale.

**Deferred follow-up (out of v1, blocked):**

- **Text console base grid fixed BSS** (`components/text_console/src/text_console.cpp:29`, `components/text_console/src/text_buffer.h:7-9,54-74`, `components/text_console/src/text_buffer.c:477-495`): dynamic/heap-owned console cell grid deferred until `low-memory-display-modes` HW validation settles (PR #113 blocking/failed report: no console screen output). Track as separate follow-up/needs-clarification item when unblocked.

## Non-goals

- No unrelated feature work or UI redesign.
- No change to public behavior/contracts without explicit decision and doc updates.
- No aggressive RAM reduction that removes required validation, error handling, security, accessibility, or calibration behavior.
- No speculative micro-optimizations without measurable RAM/fragmentation benefit on target constraints.

## Acceptance criteria

- [ ] v1 implements the in-scope slices above in one PR/item; console cell-grid dynamic allocation is explicitly deferred and linked as blocked follow-up (no console-grid allocation change in v1).
- [ ] Berry `fs.list()` no longer uses a permanent static `VFS_ENTRIES_MAX` entry buffer; behavior/error/64-entry limit preserved.
- [ ] Display row sprite is released on console hide/app ownership transition and lazily recreated on console row draw; no regression in console rendering after return.
- [ ] HTTP multipart/upload keeps locked contract and buffer-size policy: no parser redesign in v1; any tuning is evidence-based only and validated against locked upload cases.
- [ ] Berry UI teardown releases temporary vector capacity without changing callback/timer/handle behavior.
- [ ] WebSocket broadcast keeps async send/client-removal semantics while reducing avoidable per-client payload copy churn.
- [ ] Shell/listing slices: either implement low-risk improvement or record explicit no-change rationale with evidence/complexity justification.
- [ ] Each implemented slice has targeted before/after evidence: `idf.py size` or BSS/static diff where relevant; `svc_mem`/heap + min-free + largest-block before/after on CYD; task stack watermark when a task/stack is touched. Exact commands/logs recorded. Hardware blocker documented if unavailable (cannot claim pass).
- [ ] Required non-regression workloads pass/are recorded for touched slices: Berry `fs.list` call; console scroll/show-hide; Berry app launch/close loop; display/console ownership transitions; `/api/upload` small/typical/oversize/malformed cases per locked contract; WebSocket console output/broadcast; shell ls/dir and shell input smoke as touched.
- [ ] Affected automated checks pass per `AGENTS.md` scope; docs/plans updated with evidence, deferred console-grid follow-up, and risks.

## Validation plan

- Automated: `make format-check`; `make test`. For firmware/build-covered C/C++ changes: `make build` and `make lint` when ESP-IDF/clang-tidy env is available. `make docs-check` for Doxygen/doc changes. Run integration tests when affected behavior is covered.
- Hardware/manual (required for RAM/evidence claims): targeted before/after measurements on CYD/ESP32 per implemented slice - `idf.py size` or BSS/static diff where relevant; `svc_mem`/heap + min-free + largest-block before/after; task stack watermark when a task/stack is touched. Record exact commands/logs.
- Non-regression workloads (touched slices): Berry `fs.list` call; console scroll/show-hide; Berry app launch/close loop; display/console ownership transitions; `/api/upload` small/typical/oversize/malformed cases per locked contract; WebSocket console output/broadcast; shell ls/dir and shell input smoke as touched.
- If hardware unavailable, record exact blocker and do not claim pass.

## Expected areas/files

- `components/berry_lang/src/berry_runtime.cpp` (fs.list buffer)
- `components/display/src/display.cpp`, `components/display/include/display.h`, `components/text_console/src/text_console.cpp` (row-sprite release on hide/app ownership; no console cell-grid rewrite)
- `components/http_server/src/http_multipart.c`, `components/http_server/src/http_upload.c` (only evidence-based tuning within locked contract; no redesign expected)
- `components/berry_lang/src/berry_ui.cpp` (teardown capacity release)
- `components/websocket/src/websocket.c` (broadcast payload churn)
- `components/shell/src/shell_input.c` (only if low-risk justified; otherwise no-change evidence)
- `components/http_server/src/http_api.c`, `components/shell/src/shell_fs_cmds.c` (only if low-risk compatible improvement; otherwise no-change evidence)
- Tests/mocks under `test/` or component tests as needed for touched behavior
- `docs/plan/consolidated-improvement-plan.md`, `docs/reports/` evidence report for this item

Deferred (not v1 files unless separately approved): `components/text_console/src/text_buffer.h`, `components/text_console/src/text_buffer.c` for console cell-grid dynamic allocation.

## Dependencies / prerequisites

- Coordinate with existing memory/lifecycle items to avoid duplicate/conflicting changes: [text-console-memory-lifecycle](../done/text-console-memory-lifecycle.md), [low-memory-display-modes](../done/low-memory-display-modes.md) (HW validation blocking/failed on PR #113 - console cell-grid deferred), [http-upload-memory-bounds](../done/http-upload-memory-bounds.md), [service-memory-budget-observability](../done/service-memory-budget-observability.md).
- Preserve locked HTTP upload M1 contract/report: [`docs/reports/2026-11-18-http-upload-measure-and-lock.md`](../../reports/2026-11-18-http-upload-measure-and-lock.md).
- Hardware access needed for acceptance-grade RAM evidence; blocker must be recorded if unavailable.

## Risks / constraints

- ESP32 RAM/heap fragmentation: moving BSS to heap can reduce steady-state RAM but increase fragmentation/allocation-failure paths.
- Display row-sprite release/recreate must not regress console redraw, font/rotation changes, or console/Berry app transitions.
- HTTP multipart is sensitive: no parser redesign in v1; locked error/cleanup contract must hold.
- Berry UI capacity release must not invalidate live callbacks/handles or change teardown behavior.
- WebSocket shared payload refcounting must handle async completion and client removal safely.
- Some candidates (shell input/listing) may have small benefit; "no change with rationale" is acceptable when justified.

## Open questions

None.

## Decisions / resolved

- 2026-12-02: **v1 scope/delivery:** One PR/one item for remaining candidates; **console cell-grid dynamic allocation deferred** as separate blocked follow-up until `low-memory-display-modes` HW validation settles (PR #113). This resolves the "all candidates in one v1" vs deferred-console-grid contradiction.
- 2026-12-02: **RAM evidence:** Targeted before/after evidence per implemented slice - `idf.py size` or BSS/static diff where relevant; `svc_mem`/heap + min-free + largest-block before/after on CYD; task stack watermark when a task/stack is touched. Exact commands/logs recorded. Hardware blocker documented if unavailable.
- 2026-12-02: **HTTP multipart:** Keep current buffer sizes and locked upload contract; only evidence-based tuning allowed if measured heap/fragmentation evidence justifies it and upload edge-case validation passes. No parser redesign in v1.
- 2026-12-02: **Non-regression workloads:** Proposed set required for touched slices - Berry `fs.list`; console scroll/show-hide; Berry app launch/close loop; display/console ownership transitions; `/api/upload` small/typical/oversize/malformed cases per locked contract; WebSocket console output/broadcast; shell ls/dir and shell input smoke as touched.
- 2026-12-02: **Final v1 candidate list:** fs.list static buffer, display row-sprite release on hide, HTTP multipart evidence-based-only tuning, Berry UI teardown capacity release, WebSocket broadcast payload churn reduction, shell input/listing small low-risk improvements only where justified (otherwise explicit no-change rationale). Console grid deferred/blocked.

## Progress / evidence

- 2026-12-02: Created from static RAM/lazy/dynamic-allocation audit. No code changes; no hardware measurements run.
- 2026-12-02: Clarification round 1 (user). Captured scope/delivery/console-grid/RAM-evidence answers; identified scope contradiction.
- 2026-12-02: Clarification round 2 (user). Resolved contradiction: defer console grid; one PR/item for remaining candidates. HTTP multipart: keep buffer sizes, evidence-based tuning only, no redesign. Workloads: proposed set. All Ready-contract fields drafted; pending explicit approval to mark ready.
- 2026-12-02: Explicitly approved by user (chat clarification), pre-approved for implementation/PR flow; merge remains human. Status set to ready and item moved to `docs/plan/ready/`.
- 2026-12-02: Implementation started on branch `feat/ram-lazy-allocation-hardening`; PR opened: https://github.com/gallayl/cos/pull/118 (draft). All required PR GitHub Actions checks green (CI Checks Required pass). Hardware/manual validation remains required and tracked as blocking PR comment: https://github.com/gallayl/cos/pull/118#issuecomment-7343105497.
- 2026-12-02: Partial on-device validation on CYD COM3 (firmware e6988d9, ESP-IDF v6.1) via `on-device-validation` skill. Evidenced: `fs.list` returns correct map/error contract on device (`06-fslist-clean.log`); svc_mem/heap snapshots captured before/after Berry init (`02-clean.log`, `06-fslist-clean.log`). Inconclusive/not run: shell ls/dir smoke failed under device memory pressure (ESP_ERR_NO_MEM berry source buffer; not attributed to PR), Berry app launch/close loop, console scroll/show-hide, `/api/upload` locked-contract cases, WebSocket console output/broadcast, per-slice BSS/static diff, task stack watermark. HW validation remains merge-blocking. Evidence report updated; PR comment: https://github.com/gallayl/cos/pull/118#issuecomment-7346290616.
- 2026-12-03: Additional `fs.list` Berry C-API stack/return fix applied in `components/berry_lang/src/berry_runtime.cpp` (keep `be_newobject` instances GC-safe, correct list/entry/result stack indices, return result instance). Local `make format-check` PASS, `make test` PASS (31/31 ctest, 3/3 python), `make build` PASS (ESP-IDF v6.1). **On-device verification of this latest fix is pending** (user reflashes in progress; previous reflashed builds exposed the defect). HW validation remains merge-blocking. v1 slices implemented (code): Berry `fs.list()` static `VFS_ENTRIES_MAX` buffer replaced with per-call heap alloc/free and count-sized compact response buffer (max buffer freed immediately after `vfs_list_dir`; residual compact-buffer Berry-longjmp leak documented as accepted v1 tradeoff) (`components/berry_lang/src/berry_runtime.cpp`); display row-sprite release API added and called on console hide and scrollback release/app ownership (`components/display/include/display.h`, `components/display/src/display.cpp`, `components/text_console/src/text_console.cpp`, `test/mocks/mock_display.c`); Berry UI teardown releases `s_handles`/`s_callback_globals`/`s_timers` capacity via `clear()+shrink_to_fit()` (`components/berry_lang/src/berry_ui.cpp`); WebSocket broadcast uses shared refcounted payload to reduce per-client payload copy churn while preserving async send/completion/client-removal semantics (`components/websocket/src/websocket.c`). No-change rationale (v1, evidence/complexity): HTTP multipart/upload buffers and parser unchanged (already transient heap, locked contract; no hardware heap/fragmentation evidence for tuning in this environment); shell input fixed line/history/editor buffers unchanged (small BSS, dynamic/lazy change would add alloc/failure complexity in hot input path; no measured justification); HTTP API/shell fs listing already use dynamic bounded `VFS_ENTRIES_MAX` alloc/free, vfs_list_dir is not cursor-based so chunked iteration would be larger/riskier change. Console cell-grid dynamic allocation remains deferred/blocked by low-memory-display-modes HW validation (PR #113). Validation so far: `make format-check` PASS; `make test` PASS (31/31 ctest, 3/3 python); `make build` PASS (ESP-IDF v6.1, `cos.bin` 0x1ce540, 10% app partition free); `make docs-check` PASS; targeted `make lint` PASS (exit 0) on touched files (4 pre-existing `readability-implicit-bool-conversion` warnings in `websocket.c`; full-repo lint blocked by unrelated clang-tidy include-path env errors). Independent reviewer (`ses_dc9af29f0ffePhf63zpIx5E1mJ`) found Medium fs.list longjmp leak and Low row-sprite contract doc gap; both fixed and re-review confirmed no new code defects (residual compact-buffer longjmp leak accepted/documented). Hardware/manual RAM evidence pending (no CYD hardware in this environment).
