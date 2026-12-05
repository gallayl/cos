# Shell script module responsibility split

- **ID:** shell-script-responsibility-split
- **Status:** done (PR #125 merged)
- **Created:** 2026-12-03
- **Source/links:** Code audit (2026-12-03, ponytail-audit) finding on `components/shell/src/shell_script.c`; candidate R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: [R20 pipes/redirection work](../consolidated-improvement-plan.md), `components/shell/src/shell_script.c`, `shell_script.h`, `shell.c`, `shell_input.c`, `shell_redirection.c`.
- **Approval:** User (2026-12-04, clarify-feature conversation): explicitly approved as ready after specification; pre-approved for implementation/PR flow per global gates (merge remains human).

## Summary

`shell_script.c` (~988 lines) currently mixes multiple jobs: `path` config load/save and `path` command, script token resolution and `which`, script dispatch, pipeline capture/execution, and expanded-line dispatch integration. The file grew during R20 work and is harder to change safely because unrelated shell behaviors share helpers and state.

## Scope

- Standalone, behavior-preserving internal refactor (R25 maintainability slice). No feature/behavior changes.
- Split `components/shell/src/shell_script.c` into **3 focused internal C units in one PR** (exact filenames may vary, but responsibilities must be separated):
  1. **Path/config + `path` command** (load/save/normalize/path list/add/remove/clear/list/default, `cmd_path`, registration helpers as needed).
  2. **Script resolution + `which`** (explicit/non-explicit token handling, candidate resolution/search locations, `cmd_which`).
  3. **Dispatch/pipeline/expanded-line** (try-exec/handled contract, expanded-line dispatch, pipeline capture/execution/test hook seam, init wiring that composes the units).
- Keep the public API in `components/shell/src/shell_script.h` stable (`shell_script_init`, `shell_script_try_exec`, `shell_dispatch_expanded_line`, test hook typedef/function) unless a separately approved follow-up requires change.
- Preserve existing shell behavior, command contracts, exit/status mapping, and R20 redirection/pipes semantics.
- Keep shared helpers minimal/private; no new abstraction framework, no new dependencies.

## Non-goals

- New shell language/features, new pipe/redirection semantics, or command behavior changes.
- Broad shell rewrite or unrelated command refactors.
- Changing user-visible script search order/contract unless explicitly specified and approved.
- Bundling with unrelated shell feature/fix work.
- Changing exact user-visible error/status strings/format except where required to preserve existing test-backed behavior (no intentional wording churn).

## Acceptance criteria

- [ ] `shell_script.c` responsibilities are split into 3 focused internal units with clear ownership (path/config+`path` command; resolve/`which`; dispatch/pipeline/expanded-line). Public `shell_script.h` API remains compatible.
- [ ] No behavior regression in path/which/dispatch/pipes/redirection flows: command behavior, exit/status mapping, and existing user-visible error/status strings remain stable where covered by existing tests/docs.
- [ ] Existing host tests for shell/script/redirection/pipes pass; update/add focused host tests only where needed for moved seams/registration (no test churn for wording/behavior that did not change).
- [ ] `make format-check` and `make test` pass. `make build` and `make lint` pass in ESP-IDF v6.1 environment (or exact blocker/remediation recorded per AGENTS if environment unavailable).
- [ ] Docs/plans updated only if ownership/contract docs need alignment (none expected for behavior-preserving split); this item/links/status updated per workflow.

## Validation plan

- Automated (required): `make format-check`; `make test` (includes host tests such as `test_shell`, `test_shell_script`, `test_shell_berry` as built by test target).
- Automated when ESP-IDF v6.1 env available (firmware-scope change): `make build`; `make lint`.
- Hardware/manual: not required (behavior-preserving refactor covered by host tests; no hardware-facing behavior change). If an unexpected runtime issue is found, record blocker and request/perform CYD console smoke as follow-up evidence.
- Evidence to record: exact commands run and pass/fail outcomes; any environment blocker with remediation.

## Expected areas/files

- `components/shell/src/shell_script.c` (reduced to one focused unit, likely dispatch/pipeline/expanded-line or equivalent)
- `components/shell/src/shell_script.h` (API stable; internal declarations only if strictly needed)
- New focused internal files under `components/shell/src/` (candidate names: `shell_script_path.c`, `shell_script_resolve.c`, or equivalent)
- `components/shell/CMakeLists.txt` (add new source files)
- `components/shell/src/shell.c` / `shell_cmds.h` only if registration wiring needs minimal adjustment (prefer no change)
- Host tests as needed: `test/test_shell_script.c`, `test/test_shell.c`, `test/test_shell_berry.c` and related shell test fixtures/mocks

## Dependencies / prerequisites

- No hard external blocker.
- Coordinate with in-flight shell/R20 work to avoid merge conflicts (especially pipes/redirection/dispatch areas).
- ESP-IDF v6.1 toolchain required to claim `make build`/`make lint` pass (per AGENTS, record blocker if unavailable).

## Risks / constraints

- Shell behavior is user-visible; small dispatch/status changes can break scripts/tests. Mitigation: keep API/behavior stable, rely on existing host tests, avoid string churn.
- R20 pipeline/redirection code paths are easy to regress during moves. Mitigation: keep dispatch/pipeline logic together in one unit and run shell-focused tests.
- ESP32 resource constraints mean no heavy abstraction; keep split simple (few files, private helpers).
- CMake/source list drift can break build. Mitigation: update `components/shell/CMakeLists.txt` and run build/lint when env available.

## Decisions / resolved questions

- 2026-12-04 (clarify-feature, user): **Selected for clarification** over frontend/bluetooth decomposition; deferred/hardware-blocked needs-clarification items were not picked because they have no open spec questions and are blocked by external evidence.
- 2026-12-04 (clarify-feature, user): **Standalone behavior-preserving refactor** approved as the intended scope (not bundled with an unrelated shell feature/fix).
- 2026-12-04 (clarify-feature, user): **One PR, 3 internal units** required (path/config+`path` command; resolve/`which`; dispatch/pipeline/expanded-line). Public `shell_script.h` API stays stable; no staged-first-slice split.
- 2026-12-04 (clarify-feature, user): **Stable behavior + status/strings test-backed; triage as R25 slice.** Command behavior, exit/status mapping, and existing user-visible error/status strings are stable where covered by tests/docs.

## Open questions

- None.

## Progress / evidence

- 2026-12-03: Created from code audit finding; needed clarification/approval before implementation.
- 2026-12-04 (clarify-feature): Reviewed item + `docs/README.md` + Ready contract + consolidated plan context + `components/shell/src/shell_script.c` structure (`~988` lines; path/config, resolve/which, try-exec/dispatch/pipeline/expanded-line sections) and shell src layout. Recorded user decisions (standalone refactor, 3-unit one-PR split, stable contracts/R25-slice triage). Spec fields completed; explicit user approval recorded.
- 2026-12-04 (clarify-feature, user approval): Marked ready and moved to `docs/plan/ready/shell-script-responsibility-split.md`.
- 2026-12-04 (implementation, branch `feat/shell-script-responsibility-split`): split `components/shell/src/shell_script.c` into `shell_script_path.c` (path/config+`path`), `shell_script_resolve.c` (resolve/`which`), and `shell_script.c` (dispatch/pipeline/expanded-line + init wiring); added `components/shell/src/shell_script_internal.h`; updated component/test CMake. Public `shell_script.h` unchanged. Independent `reviewer` subagent (`ses_dbef4ea88ffeRn7YmIftfW0QRO`, code-review) found no actionable findings. Local checks: `make format` pass; `make format-check` pass; `make test` failed 1/34 on unrelated env flake (`test_berry_http_logic` exit `0xc0000139`) while same test passed alone (`ctest --test-dir test/build -R test_berry_http_logic --output-on-failure`, 1/1) and shell tests passed (`ctest --test-dir test/build -R "test_shell" --output-on-failure`, 5/5); `make build` pass (exit 0); `make lint` pass (exit 0). PR: https://github.com/gallayl/cos/pull/125 (draft).
- 2026-12-04 (babysit): all PR checks green except `lint / ESP-IDF Build & Lint` (and required/aggregate). Failure is pre-existing latent baseline lint debt exposed because this PR triggers C-path lint: clang-tidy warnings in `components/berry_lang/src/berry_http.cpp` and `-Wunused-function` in `components/shell/src/shell_fs_cmds.c` (not touched by this PR). Recent main runs were green because lint was path-skipped on docs-only commits. Posted blocking PR comment. Needs separate baseline-fix PR / human decision on lint debt; not merge-ready.
