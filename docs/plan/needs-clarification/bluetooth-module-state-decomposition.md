# Bluetooth module state and responsibility decomposition

- **ID:** bluetooth-module-state-decomposition
- **Status:** needs-clarification (blocked by prerequisite trigger; no unanswered user questions)
- **Created:** 2026-12-03
- **Updated:** 2026-12-04
- **Source/links:** Code audit (2026-12-03, ponytail-audit) finding on `components/bluetooth/src/bluetooth.c`; R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: `components/bluetooth/src/bluetooth.c`, `components/bluetooth/src/bluetooth_hid.c`, `components/bluetooth/include/bluetooth.h`.
- **Approval:** pending (explicit approval after full spec required before moving to ready/implementation)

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

## Decisions (recorded 2026-12-04, clarify-feature, user)
- **Triage:** **R25 slice** (Recommended). Track as a slice under R25 refactoring/testability idea/inventory; R25 itself is not a ready plan.
- **Timing:** **When touching Bluetooth for a feature/bug** (Recommended). Opportunistic, behavior-preserving refactor only when already modifying Bluetooth; not a standalone implement-now item.
- **Minimum HW smoke before merge (if code moves, behavior should be unchanged):** **Full BT smoke on CYD** (Recommended), merge-blocking. Enable/disable, scan/connect/reconnect, HID keyboard behavior on CYD/compatible hardware with logs/evidence.
- **Host test seams:** **Yes, where practical** (Recommended). Add small seams/fakes for NVS/state decisions only where low-risk; no invasive runtime redesign.

## Acceptance criteria
- [ ] Bluetooth internal state/responsibilities are decomposed into clearer units with documented ownership; public API remains compatible unless explicitly approved.
- [ ] Add/update lightweight host-test seams around NVS/state decisions where practical; existing automated checks pass for touched scope.
- [ ] `make format-check` and `make test` pass; `make build` and `make lint` pass in ESP-IDF v6.1 env when available (report exact outcomes/blockers per `AGENTS.md`).
- [ ] Full BT smoke on CYD/compatible hardware recorded before merge when code moved: enable/disable, scan/connect/reconnect, HID keyboard, with logs/evidence. No hardware claim made without execution.

## Validation plan
- Automated: `make format-check`, `make test`; `make build` and `make lint` in ESP-IDF v6.1 env. Add host tests only where practical seams exist.
- Hardware/manual (merge-blocking when triggered): full BT smoke on CYD/compatible hardware — enable/disable, scan/connect/reconnect, HID keyboard — with logs/evidence.

## Expected areas/files
- `components/bluetooth/src/bluetooth.c`, `components/bluetooth/src/bluetooth_hid.c`, `components/bluetooth/include/bluetooth.h`, `components/bluetooth/CMakeLists.txt`, related tests/mocks if added.

## Dependencies / prerequisites
- **Prerequisite trigger (blocker for "ready now"):** schedule/do this only when touching Bluetooth for a feature/bug, or split a dedicated approved ready slice at that time. R25 remains idea/inventory context, not a ready plan.
- Coordinate with any in-flight Bluetooth work.
- CYD/compatible Bluetooth hardware available for full smoke before merge.

## Risks / constraints
- Bluetooth is timing-sensitive and hardware-dependent; refactors can cause regressions not visible in host tests.
- ESP32 memory/static allocation constraints limit abstraction options.
- Opportunistic timing reduces isolated refactor risk but means this item is not standalone-ready until triggered.

## Open questions
- None (user decisions recorded 2026-12-04). **Not blocked by unanswered user questions.**

## Blockers / unblock conditions
- **Current blocker (prerequisite trigger):** not "ready to implement now" as a standalone item per user decision (do when touching Bluetooth for a feature/bug). Unblock by: (1) scoping this decomposition as part of an approved Bluetooth-touching change, or (2) creating a separately specified/approved ready slice when such work is scheduled, including exact scope/files and confirming full CYD BT smoke owner/session.

## Progress / evidence
- 2026-12-03: Created from code audit finding; needs clarification/approval before implementation.
- 2026-12-04 (clarify-feature, user): recorded decisions (R25 slice, opportunistic when touching BT, full CYD BT smoke merge-blocking, add host test seams where practical). Open questions cleared; item remains needs-clarification, **blocked by prerequisite trigger** (not ready-to-implement-now standalone).
