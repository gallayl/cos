# R24 — `@cos/http` user HTTP server (v1) usage, limits, and validation notes

- **Date:** 2026-12-03
- **Status:** Informational / continuation evidence (R24 not spec-complete)
- **Related:** [`docs/plan/ready/r24-berry-script-http-server-api.md`](../plan/ready/r24-berry-script-http-server-api.md)

## Overview

R24 provides a script-facing user HTTP server module (`@cos/http`) for Berry/TypeScript. It creates a **separate** `esp_httpd` instance on a user-defined non-core port. It is **not** the core device HTTP/WS service and is not coupled to core `server`/`ws` lifecycle controls except normal port/conflict rules.

## API summary (v1)

- `http.create_server()` → server handle
- `http.listen(server, port, host?)` → `true` on success; raises on invalid/conflicting port or listen failure (no partial start). Default host `0.0.0.0`.
- `http.close(server)` → idempotent stop/cleanup; raises if called during request dispatch.
- Route registration: `get/post/put/delete/del/patch/head/options/all/any/use(server, path, handler)` → route id. `remove(server, route_id)` unregisters.
- Handler signature: `(req, res, next?) => void`. `next()` continues middleware chain.
- Request fields: `method`, `url`, `path`, `params`, `query`, `headers`, `body`, `text`, `json` (best-effort parse).
- Response helpers: `res_status`, `res_set`/`res_header`, `res_send`, `res_json`, `res_end`.

## Examples

- Echo JSON (UI app, keeps server alive): `storage/ts/apps/http_echo.ts` / compiled `storage/flash_data/apps/http_echo.be`
- Simple chat (UI app, bounded in-memory): `storage/ts/apps/http_chat.ts` / compiled `storage/flash_data/apps/http_chat.be`

## Limits (v1, enforced in `berry_http.cpp`)

| Limit | Value | Behavior |
|---|---:|---|
| In-flight requests | 1 per server | Extra requests get `503 {"error":"Busy"}` |
| URL length | 512 B | `414 URI too long` |
| Header count | 16 | `431 Request Header Fields Too Large` |
| Total header bytes | 4096 B | `431 Request Header Fields Too Large` |
| Body size | 4096 B | `413 Payload Too Large`; oversized body drained best-effort |
| Routes + middleware | 16 total | registration raises `route limit exceeded` |
| Handler timeout | 5000 ms default | client gets `504 Gateway Timeout`; late completion ignored by epoch |
| httpd task stack | 4096 B | `esp_httpd` task stack; handlers run on dispatch task, so httpd task is I/O-only |
| Dispatch task stack | 6144 B | `xTaskCreate` failure returns `503 Service Unavailable` (no inline no-timeout fallback) |
| Listen heap preflight | default free_8bit>=40960, largest_8bit>=32768 (Kconfig: `CONFIG_COS_R24_LISTEN_MIN_FREE_8BIT`, `CONFIG_COS_R24_LISTEN_MIN_LARGEST_8BIT`) | `listen` raises clear `runtime_error` with actual/required values; no partial start/listener; tune for HW validation (AC56) |
| Core port conflict | port 80 rejected | `listen` raises `port conflicts with core server` |

Supported body handling: text/raw and best-effort JSON parse for `req.json`. Body-bearing methods read/limit bodies; other methods with `content_len > 0` are also size-checked/drained on overflow.

## Security / LAN warnings

- **No built-in auth.** Apps are responsible for authentication/authorization and input validation.
- **No TLS/HTTPS in v1.** Default bind is `0.0.0.0` (LAN-reachable). Do not expose sensitive functionality without protection.
- **Separate from core server.** User server runs on a non-core port and does not modify core routes/auth/static/WS handlers.
- **Resource constrained.** Keep handlers short, avoid long/blocking operations (`net.fetch`, long sleeps, heavy FS) in handlers.

## Known limitations / blockers

- **H2 (known blocker):** handler timeout is client-visible (`504`), but a non-cooperative Berry handler can still hold the VM lock and leave the server busy/uncloseable until VM/app reset. Spec-complete "server remains healthy after timeout" recovery is not fully met.
- **Heap pressure / AC56 (mitigated, HW revalidation pending):** on-device AC56 (2026-12-03, `329b440`) showed default heap collapse after R24 `listen(8081)` made R24 and core `:80` HTTP unreachable until `close()`. Follow-up fix reduces httpd task stack (`6144->4096`), sets `backlog_conn=2`, and adds a listen heap preflight (defaults `free_8bit>=40960`, `largest_8bit>=32768`, Kconfig-tunable via `CONFIG_COS_R24_LISTEN_MIN_FREE_8BIT` / `CONFIG_COS_R24_LISTEN_MIN_LARGEST_8BIT`) that fails cleanly with no partial listener. **Not yet hardware-revalidated**; AC56 remains FAIL/BLOCKED until on-device rerun confirms stable serving.
- **Teardown shortcut:** if dispatch is in-flight/running during close/teardown, cleanup may be deferred/leaked-until-reset to avoid UAF.
- **R24-specific integration test (AC55):** no dedicated QEMU/integration echo-JSON harness exists for `@cos/http`. Feasibility is limited in current `integration_test/` environment because tests run in QEMU and a LAN/client-to-device HTTP flow against a user `esp_httpd` instance requires network setup not covered by existing integration harnesses. **Rationale/compensation:** host unit tests cover extracted pure routing/parsing helpers (`test/test_berry_http_logic.cpp`); examples provide manual/on-device echo/chat scenarios; required hardware/manual validation remains blocking for full AC evidence.
- **Hardware validation pending:** on-device LAN client validation (chat/echo, port collision, single-request/timeout behavior, dynamic route changes, cleanup on close/stop/VM reset, core server unaffected) has partial evidence recorded in the ready item but is not complete and remains a human/merge-blocking gate where required.

## Validation evidence (this continuation slice)

- `make format-check` — **PASS** (exit 0).
- `make test` (full target) — **FAIL on first attempt** due to known intermittent Windows/env flake: `test_berry_http_logic` exited `0xc0000139` after 6434s while 33/34 other CTest tests passed. Direct `.\test\build\test_berry_http_logic.exe` — **PASS** (14 tests, 0 failures). `ctest --test-dir test/build --output-on-failure` rerun — **PASS** (34/34). `python -m unittest discover -s scripts -p "test_*.py"` — **PASS** (3 tests, OK, exit 0).
- Not run: `make build` / `make lint` (ESP-IDF v6.1 / clang-tidy env not verified in this shell; CI covers build/lint). No frontend/storage TS/SDK binding changes in this slice; frontend checks not run. Integration/QEMU echo-JSON not added (infeasible in current harness; see above). On-device hardware validation not run (human/merge-blocking where required).

## Follow-up: heap preflight/footprint mitigation (2026-12-03)

- Code: `components/berry_lang/src/berry_http.cpp` — httpd stack `6144->4096`, `backlog_conn=2`, listen preflight (`free_8bit>=40960`, `largest_8bit>=32768`) with clear error/no partial start, preflight/post-start heap logs.
- `make format-check` — **PASS** (exit 0).
- `ctest --test-dir test/build --output-on-failure` — **PASS** (34/34).
- `.\test\build\test_berry_http_logic.exe` — **PASS** (14/14); full `make test` had known intermittent Windows `0xc0000139` flake for `test_berry_http_logic`, direct exe + ctest rerun passed.
- `python -m unittest discover -s scripts -p "test_*.py"` — **PASS** (3/3, OK).
- Not run: `make build` / `make lint` (no ESP-IDF/clang-tidy env in shell; CI covers), integration/QEMU, **on-device AC56 rerun required**.

## Follow-up: Kconfig-tunable listen preflight (2026-12-04)

- Code: `components/berry_lang/Kconfig` adds `CONFIG_COS_R24_LISTEN_MIN_FREE_8BIT` (default 40960) and `CONFIG_COS_R24_LISTEN_MIN_LARGEST_8BIT` (default 32768). `components/berry_lang/src/berry_http_logic.h` extends `is_listen_heap_insufficient` with optional threshold params (defaults preserved). `components/berry_lang/src/berry_http.cpp` uses Kconfig/runtime thresholds in preflight log/check/error.
- Tests: `test/test_berry_http_logic.cpp` adds custom-threshold assertions (18/18 PASS direct exe).
- `make format-check` — **PASS** (exit 0).
- `make build` — **PASS** (exit 0, ESP-IDF v6.1, `cos.bin` built; pre-existing ESP_ROM_ELF_DIR gdbinit warning and `shell_fs_cmds.c:resolve_arg` warning only).
- `make lint` — **FAIL** (exit 1, pre-existing clang-tidy noise across repo; no "treated as error"/new errors attributable to this slice observed in quick scan).
- `python -m unittest discover -s scripts -p "test_*.py"` — **PASS** (3/3, OK).
- Initial `make test` — **FAIL** (exit 1) due known intermittent Windows flake: `test_berry_http_logic` exit `0xc0000139` after 6472s (33/34 other CTest passed). Direct `.\test\build\test_berry_http_logic.exe` — **PASS** (18/18, 0 failures). `ctest --test-dir test/build --output-on-failure` rerun — **PASS** (34/34).
- Not run: frontend checks (no frontend/storage TS/SDK change), `make docs-check` (no Doxygen/public header changes), integration/QEMU, **on-device AC56 rerun required** (thresholds now tunable for hardware validation).

## Follow-up: AC56 on-device rerun (default thresholds, 2026-12-04)

- Firmware: `cos` `734f334` (PR #123), ESP-IDF v6.1, COM3, STA `mordor` `192.168.0.187`.
- PASS: boot/identity, core services running, STA connected, core HTTP reachable from host (`curl.exe http://192.168.0.187/api/heap` -> `HTTP_CODE:401`), `@cos/http` import/create/route.
- FAIL/BLOCKED: `http.listen(s,8081)` returned `LISTEN_ERR:runtime_error` under low heap (svc_mem default_free 7088-13064 / default_largest_block 5888-12288; below default 40960/32768 preflight). Explicit preflight ESP_LOGI line not captured in transcript.
- INCONCLUSIVE: port-80 conflict (serial TX mangling), close after rejected listen (console hang/no output reproduced; recovered by reset).
- Not run/blocked: happy-path LAN R24 serve/chat/echo, dynamic unregister/dispatch-conflict, busy/504/H2, cleanup-on-stop/VM-reset, core unaffected during active R24 serving.
- Evidence: [`docs/reports/artifacts/hw-2026-12-04-r24-ac56-kconfig/summary.md`](artifacts/hw-2026-12-04-r24-ac56-kconfig/summary.md).
