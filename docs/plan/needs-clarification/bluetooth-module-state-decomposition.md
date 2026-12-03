# Bluetooth module state and responsibility decomposition

- **ID:** bluetooth-module-state-decomposition
- **Status:** needs-clarification
- **Created:** 2026-12-03
- **Source/links:** Code audit (2026-12-03, ponytail-audit) finding on `components/bluetooth/src/bluetooth.c`; candidate R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: `components/bluetooth/src/bluetooth.c`, `components/bluetooth/src/bluetooth_hid.c`, `components/bluetooth/include/bluetooth.h`.
- **Approval:** pending (specify and approve before implementation)

## Summary
`bluetooth.c` combines many responsibilities with file-static mutable state: runtime resource lifecycle, NVS auto-enable/device persistence, GAP scan/connect flow, HID callbacks, enable/disable sequencing, and status queries. The module works, but the concentrated state makes enable/disable/reconnect behavior hard to reason about and risky to change.

## Scope
- Reduce responsibility concentration in Bluetooth by grouping state and extracting focused internal units (candidate split: NVS persistence, scan/connect/GAP flow, HID/event handling, lifecycle/enable-disable).
- Preserve public `bluetooth.h` behavior and command-visible behavior unless explicitly approved.
- Keep changes behavior-preserving and suitable for constrained ESP32 firmware.

## Non-goals
- New Bluetooth features, pairing UX changes, or protocol support expansion.
- Broad Bluetooth stack redesign or migration away from current ESP-IDF/Bluedroid usage.
- Hardware behavior changes without explicit approval and validation plan.

## Acceptance criteria
- [ ] Bluetooth internal state/responsibilities are decomposed into clearer units with documented ownership; public API remains compatible unless explicitly approved.
- [ ] Existing automated checks pass for touched scope; add/update host tests where seams are feasible.
- [ ] `make format-check` and `make test` pass; `make build`/`make lint` pass in ESP-IDF v6.1 env when available.
- [ ] Any required hardware validation is documented; no hardware claim made without execution.

## Validation plan
- Automated: `make format-check`, `make test`; `make build` and `make lint` in ESP-IDF v6.1 env. Add host tests only where practical seams exist.
- Hardware/manual: required for behavior-affecting Bluetooth changes (enable/disable, scan/connect/reconnect, HID keyboard) on CYD/compatible hardware; capture logs/evidence.

## Expected areas/files
- `components/bluetooth/src/bluetooth.c`, `components/bluetooth/src/bluetooth_hid.c`, `components/bluetooth/include/bluetooth.h`, `components/bluetooth/CMakeLists.txt`, related tests/mocks if added.

## Dependencies / prerequisites
- **No hard external code blocker, but hardware validation is a practical blocker for merge confidence.** Behavior-preserving internal refactor can be scoped now; runtime behavior changes need CYD/BT hardware smoke.
- Coordinate with any in-flight Bluetooth work.
- Decide minimum acceptable validation: host checks only for pure extraction vs required on-device smoke.

## Risks / constraints
- Bluetooth is timing-sensitive and hardware-dependent; refactors can cause regressions not visible in host tests.
- ESP32 memory/static allocation constraints limit abstraction options.

## Open questions
- [ ] Confirm triage as R25 slice vs standalone Bluetooth-maintainability item (default: R25 slice).
- [ ] Is a behavior-preserving internal refactor wanted now, or only when touching Bluetooth for a feature/bug?
- [ ] What minimum hardware smoke is required before merge if code moves but behavior should be unchanged?
- [ ] Can we add lightweight host-test seams around NVS/state decisions without invasive runtime changes?

## Progress / evidence
- 2026-12-03: Created from code audit finding; needs clarification/approval before implementation.
