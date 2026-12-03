# Shell script module responsibility split

- **ID:** shell-script-responsibility-split
- **Status:** needs-clarification
- **Created:** 2026-12-03
- **Source/links:** Code audit (2026-12-03, ponytail-audit) finding on `components/shell/src/shell_script.c`; candidate R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: [R20 pipes/redirection work](../consolidated-improvement-plan.md), `components/shell/src/shell_script.c`, `shell_script.h`, `shell.c`, `shell_input.c`, `shell_redirection.c`.
- **Approval:** pending (specify and approve before implementation)

## Summary
`shell_script.c` currently mixes multiple jobs: `path` config load/save and `path` command, script token resolution and `which`, script dispatch, pipeline capture/execution, and expanded-line dispatch integration. The file grew during R20 work and is harder to change safely because unrelated shell behaviors share helpers and state.

## Scope
- Separate `shell_script.c` responsibilities into focused translation units/modules with clear ownership (candidate split: path config/command, script resolution/`which`, script/pipeline dispatch).
- Preserve existing shell behavior, command contracts, error messages/status mapping, and R20 redirection/pipes semantics unless an intentional change is explicitly approved.
- Keep public shell APIs stable where possible; limit changes to internal shell seams.

## Non-goals
- New shell language/features, new pipe/redirection semantics, or command behavior changes.
- Broad shell rewrite or unrelated command refactors.
- Changing user-visible script search order/contract unless explicitly specified and approved.

## Acceptance criteria
- [ ] `shell_script.c` responsibilities are split into focused units with documented ownership; no behavior regression in path/which/dispatch/pipes/redirection flows.
- [ ] Existing host tests for shell/script/redirection/pipes pass; new/updated host tests cover moved seams where needed.
- [ ] `make format-check` and `make test` pass; `make build`/`make lint` pass when ESP-IDF/clang-tidy env available (or blockers recorded per AGENTS).
- [ ] Docs/plans updated only if contracts/ownership docs need alignment.

## Validation plan
- Automated: `make format-check`, `make test`; run shell-focused host tests (`test_shell`, `test_shell_script`, `test_shell_berry` as applicable). Run `make build` and `make lint` in ESP-IDF v6.1 env for firmware-scope changes.
- Hardware/manual: not required unless behavior/edge cases cannot be covered by host tests; if done, capture CYD console transcript.

## Expected areas/files
- `components/shell/src/shell_script.c`, `components/shell/src/shell_script.h`, possible new `components/shell/src/shell_path*.c`, `shell_script_resolve*.c` or equivalent, `components/shell/CMakeLists.txt`, `test/test_shell_script.c`, related shell tests/docs.

## Dependencies / prerequisites
- **No hard external blocker.** Can be done as behavior-preserving refactor when scoped.
- Coordinate with in-flight shell/R20 work to avoid merge conflicts (especially pipes/redirection dispatch).
- Confirm preferred split boundaries and whether command output text/status is treated as stable contract.

## Risks / constraints
- Shell behavior is user-visible; small dispatch/status changes can break scripts/tests.
- ESP32 resource constraints mean no heavy abstraction; keep split simple.

## Open questions
- [ ] Is behavior-preserving refactor approved as a standalone work item, or should it be bundled with a shell feature/fix?
- [ ] Which boundaries are preferred for the split (path/resolve/dispatch/pipeline)?
- [ ] Are exact error/status strings considered stable contracts for this refactor?
- [ ] Confirm triage as R25 slice vs standalone shell-maintainability item (default: R25 slice).

## Progress / evidence
- 2026-12-03: Created from code audit finding; needs clarification/approval before implementation.
