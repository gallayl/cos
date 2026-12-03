# HW validation rerun — R24 AC56 after heap-preflight fix

- **Date:** 2026-12-03
- **Device:** ESP32 CYD, COM3, 115200
- **Firmware:** `cos` `6e48b18` (branch `feat/r24-v1-docs-hardening-tests`), compile `Dec  3 2026 20:56:41`, ESP-IDF v6.1 (`01-boot-identity.log`)
- **Network:** STA `mordor`, IP `192.168.0.187` (AP+STA)
- **Artifacts:** `docs/reports/artifacts/hw-2026-12-03-r24-ac56-fix-rerun/`

## Results

| Check | Result | Evidence |
|---|---|---|
| Boot / firmware identity | **PASS** | `01-boot-identity.log`: `6e48b18`, ESP-IDF v6.1 |
| Wi-Fi STA connected / IP | **PASS** | `01-boot-identity.log`, `07-clean-start.log`: `192.168.0.187` |
| `@cos/http` import | **PASS** | `02-listen-attempt.log`: `HTTP_OK` |
| Listen heap preflight guardrail (fix) | **PASS** | `03-preflight.log`: `insufficient heap to start server (free_8bit=13476 largest_8bit=7168, need free>=40960 largest>=32768)`, `ESP_FAIL`, no partial listener. `08-retry-listen.log`: same guardrail with `free_8bit=13828 largest_8bit=8192`. |
| No death-spiral on rejected listen | **PASS** | Preflight rejected cleanly; no httpd started. Contrast prior run where listen collapsed heap and made core/R24 HTTP unreachable. |
| R24 listen on 8081 (happy path) | **BLOCKED** | Heap under normal AP+STA boot too low for preflight (`free_8bit` ~13-16K, `largest_8bit` 8192; need 40K/32K). `06-r24-start.log`, `07-clean-start.log`, `08-retry-listen.log`. |
| LAN echo/ping to R24 | **NOT RUN** | Blocked: R24 could not listen. |
| Core HTTP unaffected during R24 serving | **NOT RUN** | Blocked: R24 could not listen. |
| Port collision (core 80) | **NOT RUN** | Not re-executed in this rerun; previously PASS on `329b440` (`07-r24-setup3.log` in prior artifact). |
| Dynamic register/unregister | **NOT RUN** | Blocked by listen. |
| Busy/504/H2 timeout | **NOT RUN** | Blocked by listen; H2 known blocker. |
| Cleanup on close/stop/VM reset | **NOT RUN** | Blocked by listen. Close-on-never-listened server attempted but console hung (`04-cleanup-heap.log`); anomaly. |

## Anomalies

1. **Console hang after preflight-rejected listen/close in low-heap states.** `04-cleanup-heap.log`: after `http.close(s)` (server never listened, preflight rejected earlier) no further console output; recovered by reset (`05-recovery.log`). `09-ap-stop-retry.log`: after listen preflight rejection, next command got no output; recovered by reset (`10-recovery2.log`). Not isolated; may be low-heap/console/berry-runtime interaction. Needs investigation.
2. **Heap very low during normal boot.** `06-r24-start.log` showed `free_8bit=1608 largest_8bit=576` before listen attempt and BT malloc failures; `mem` command itself failed with `ESP_ERR_NO_MEM`. Guardrail correctly rejected listen.

## Verdict

**FAIL/BLOCKED for AC56 happy-path**, **PASS for heap-preflight safety guardrail**. The fix prevents the prior death spiral (no partial listener, clear error). However, R24 cannot start under normal AP+STA+services heap conditions on this ESP32 CYD build/config with current thresholds; full AC56 LAN validation remains blocked until memory footprint/thresholds/config are reconciled and hardware rerun passes.