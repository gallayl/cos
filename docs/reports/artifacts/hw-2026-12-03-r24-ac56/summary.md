# HW validation — R24 AC56 (partial, blocking issues found)

- **Date:** 2026-12-03
- **Device:** ESP32 CYD, COM3, 115200
- **Firmware:** `cos` `329b440` (branch head `feat/r24-v1-docs-hardening-tests`), compile `Dec  3 2026 17:34:27`, ESP-IDF v6.1 (from boot log `01-boot-wifi.log`)
- **Network:** STA `mordor`, IP `192.168.0.187`, signal ~-70 dBm
- **Artifacts:** `docs/reports/artifacts/hw-2026-12-03-r24-ac56/`

## Results

| Check | Result | Evidence |
|---|---|---|
| Boot / firmware identity | **PASS** | `01-boot-wifi.log` shows app `329b440`, ESP-IDF v6.1 |
| Wi-Fi STA connected / IP discovered | **PASS** | `02-wifi-status.log`, `11-wifi-after-reboot.log` — `192.168.0.187` |
| Core HTTP alive before R24 | **PASS** | `curl http://192.168.0.187/api/heap` -> `401 Unauthorized` |
| `@cos/http` module import | **PASS** | `04-eval.log` — `berry eval "import http; print('HTTP_OK')"` -> `HTTP_OK` |
| R24 server create/route/listen on 8081 | **PASS (console)** | `06-r24-setup2.log` created/listened; `07-r24-setup3.log` dynamic route add on live server printed `P`,`E`; `12-r24-clean-start.log` clean reboot run printed `C`,`P`,`E`,`LISTEN` |
| Core port 80 collision detected | **PASS** | `07-r24-setup3.log` — `COLL` (listen on 80 threw; command tail truncated but collision branch executed) |
| LAN echo/ping to R24 port 8081 | **FAIL/BLOCKED** | Host `curl` to `:8081/ping` and `:8081/echo` returned HTTP 000 / no response while R24 was listening. Same time core `:80/api/heap` also returned HTTP 000. `12-r24-clean-start.log` shows heap collapsed after listen: `default_free 34484->2664`, `default_min_free 19228->996`, `default_largest_block 23552->2304`. |
| Core HTTP unaffected during R24 serving | **FAIL (memory pressure)** | Core `:80` became unreachable (HTTP 000) while R24 server was listening under critical heap; recovered to 401 after R24 close. |
| R24 close() / heap recovery | **PASS (partial recovery)** | `09-close-r24.log`, `13-close-after-fail.log` — `CLOSED`, heap recovered to `default_free 5528/6556`, `largest 1920/2432`, but `min_free` remained 356/864. |
| Dynamic register/unregister | **PARTIAL** | Dynamic registration on live server observed (`P`,`E` after listen in `07-r24-setup3.log`). Unregister/remove not explicitly exercised; no request-dispatch conflict test. |
| Single-request/busy/504 timeout behavior | **NOT RUN** | Blocked by heap/connectivity instability; H2 remains known blocker. |
| Cleanup on script/app stop / VM reset | **NOT RUN** | Not exercised in controlled R24 flow this session. |
| Prior low-memory/OOM observation | **REPRODUCED SIGNAL** | Critical heap after R24 listen reproduced in two runs (`08-post-curl-status.log`, `12-r24-clean-start.log`); no abort/reboot observed in this session, but HTTP service became unreachable. |

## Blocking findings

1. **R24 listen causes severe default-heap pressure on this build/config**, making LAN HTTP unusable (R24 and core port 80 both unresponsive) until R24 server is closed. This blocks AC56 end-to-end LAN validation and is a merge-confidence blocker.
2. **AC56 incomplete:** chat/echo over LAN, busy/timeout, dynamic unregister during/around dispatch, cleanup on stop/VM reset, and "core unaffected" are not fully validated.

## Recommendation

Treat as **hardware validation: FAIL/BLOCKED** for R24 AC56. Investigate memory footprint/allocation strategy of `@cos/http` (httpd config, stacks, buffers, per-server allocations) and re-run full AC56 on hardware after fix.

## Post-fix follow-up (2026-12-03, not HW-revalidated)

Applied in code on `feat/r24-v1-docs-hardening-tests` (PR #121): reduced R24 httpd task stack `6144->4096`, set `backlog_conn=2`, added listen heap preflight (`free_8bit>=40960`, `largest_8bit>=32768`) with clear error/no partial start, and added preflight/post-start heap logs. Local checks: `make format-check` PASS; `ctest --test-dir test/build --output-on-failure` PASS (34/34); `test_berry_http_logic.exe` PASS (14/14); `python -m unittest discover -s scripts -p "test_*.py"` PASS (3/3). **HW rerun still required** - this note does not change the FAIL/BLOCKED verdict.