# HW validation — R24 AC56 preflight Kconfig slice (PR #123)

- **Date:** 2026-12-04
- **Port/baud:** COM3 / 115200
- **Firmware:** `cos` `734f334` (`feat/r24-ac56-preflight-kconfig`), compile `Dec  4 2026 09:56:40`, ESP-IDF v6.1 (evidenced in `serial-session.log`, `serial-session4-recovery.log`)
- **Reset:** performed by scripted session (`--reset`) at start; recovery resets performed after console hangs.
- **Artifacts:** `docs/reports/artifacts/hw-2026-12-04-r24-ac56-kconfig/` (`serial-session.log`..`serial-session8-recovery.log`, `commands*.txt`, this summary)

## Automated checks (serial console + host curl, evidenced)

| Check | Result | Evidence |
|---|---|---|
| Boot / firmware identity | **PASS** | `serial-session.log`, `serial-session4-recovery.log`: app version `734f334`, ESP-IDF v6.1. |
| Baseline heap at boot | **PASS** | `serial-session.log`: Free 44056, Min 36408, Max alloc 34816. |
| Core services running | **PASS** | `serial-session.log`: http_server/websocket/wifi/bluetooth/time_sync running; network idle. |
| Wi-Fi STA connected / IP | **PASS** | `serial-session5-wifi.log`: STA `mordor`, STA IP `192.168.0.187`, signal -71 dBm. |
| Core HTTP reachable from host LAN | **PASS** | Host `curl.exe -s -o NUL -w "HTTP_CODE:%{http_code}" --max-time 8 http://192.168.0.187/api/heap` => `HTTP_CODE:401` (expected auth challenge). |
| `@cos/http` import | **PASS** | `serial-session.log`, `serial-session7-sta.log`: `HTTP_OK`. |
| Port 80 core conflict check | **INCONCLUSIVE** | `serial-session2.log` / `serial-session7-sta.log`: long berry eval command mangled in serial TX (`print('CO`/`pr i` truncated), causing syntax error; no clean evidence. |
| R24 server create + route register | **PASS** | `serial-session.log`: `S_CREATED`, `ROUTE_OK`; `serial-session7-sta.log`: `READY`. |
| R24 listen on 8081 (default preflight, STA connected) | **FAIL/BLOCKED (rejected, runtime_error)** | `serial-session2.log`: `LISTEN_ERR:runtime_error` (heap default_free 7088 / default_largest_block 5888). `serial-session7-sta.log`: `LISTEN_ERR:runtime_error` (heap default_free 13064 / default_largest_block 12288). Default preflight thresholds 40960/32768 not met; explicit `insufficient heap...` ESP_LOGI line not captured in transcript. |
| R24 close after rejected listen / cleanup | **INCONCLUSIVE (console hang)** | `serial-session2.log`: `CLOSED_S` for prior never-listened server; later close after rejected listen led to no console output. `serial-session7-sta.log`: close command sent, no response before timeout. |
| Console recovery after hang | **PASS** | `serial-session4-recovery.log`, `serial-session8-recovery.log`: reset recovered device, booted `734f334`. |

## Anomalies

1. **Console hang after low-heap/rejected-listen/close sequence** (reproduced): `serial-session2.log`, `serial-session3.log`, `serial-session7-sta.log` -> no output after close/svc_mem; recovered by reset.
2. **`mem` command returned `mem: ESP_ERR_NOT_FOUND`** in `serial-session.log` after boot interleaving (later worked).
3. **Serial TX mangling/truncation** for long berry eval lines (`serial-session2.log`, `serial-session7-sta.log`).

## Not validated (manual / environment / blocked)

- **R24 happy-path listen/serve on 8081:** blocked by low heap + default preflight rejection (even with STA connected). Tuning requires non-default `CONFIG_COS_R24_LISTEN_MIN_FREE_8BIT/LARGEST_8BIT` build and rerun.
- **AC56 remaining:** port 80 conflict (inconclusive due serial mangling), in-use non-core port collision, dynamic register/unregister after listen, LAN echo/chat end-to-end, busy/504/H2, cleanup on stop/VM reset, core HTTP unaffected during active R24 serving.
- **Visual/physical checks:** none performed.

## Verdict

**AC56 on-device rerun (default thresholds, 734f334): STA connected + core HTTP reachable (401). R24 listen still rejected (runtime_error) under low heap; no crash observed; console hang reproduced after close/rejected-listen sequence; device recovered by reset.** Happy-path AC56 remains BLOCKED pending tuned-threshold build + rerun and console-hang investigation.