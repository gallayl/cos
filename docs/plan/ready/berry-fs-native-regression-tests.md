# Add automated regression tests for Berry fs native bindings

- **ID:** berry-fs-native-regression-tests
- **Status:** ready
- **Created:** 2026-12-03
- **Source/links:** PR #118 / `docs/plan/done/ram-lazy-allocation-hardening.md`; on-device debugging of `fs.list` Berry C-API stack bugs (2026-12-02/03) required multiple reflashes because no automated test caught the regression. Existing L2 pattern: `integration_test/test_shell_fs` runs Berry scripts on QEMU (`berry_api.be` logs `FS_LIST_OK` but does not assert return shape). Consolidated plan: `docs/plan/consolidated-improvement-plan.md`.
- **Approval:** approved by user (chat, 2026-12-03) after feature specification; pre-approved for implementation/PR flow. Merge remains a human action.

## Summary
Add automated L1 host regression coverage using a real Berry VM for Berry native filesystem bindings, so stack/return-shape bugs are caught by `make test`/CI instead of on-device reflashes.

## Scope
- Add a **reusable-core L1 host test harness** under `test/` that builds/links the **real Berry VM** and supports script eval + native module registration + minimal host VFS/fake hooks needed by fs tests.
- **v1 boundary:** harness core is reusable for future native-module tests, but this item implements/registers only `fs` bindings and fs regression cases (no other native modules).
- Add regression tests for:
  - `fs.list` success: returns map `{ok:true, entries:[...], count:N}` with expected entry fields (`name`, `size`, `is_dir` at minimum as applicable).
  - `fs.list` error: returns map `{ok:false, error:"..."}` (e.g. not found/invalid path).
  - `fs.write_text`: success/error public contract (ok/error map/behavior as exposed by binding).
  - `fs.read_text`: returns text on success or error contract as exposed by binding.
  - `fs.exists`, `fs.is_file`, `fs.is_dir`: boolean/expected public behavior for existing/missing/file/dir cases.
  - `fs.mkdir`, `fs.remove`: success/error public contract.
- Assert **public Berry-visible contract only** (return shape/values), not C-API internal stack layout.
- Wire into existing **`make test`** flow; no new CI workflow and no new required Makefile target name.

## Non-goals
- Full coverage of every Berry native binding.
- Implementing/registering non-fs native modules in this item (harness may be reusable, but only fs covered now).
- Replacing required hardware validation for acceptance criteria that genuinely need real hardware.
- Changing fs API shapes beyond what is needed for regression coverage.
- L2 QEMU/integration coverage in this item.
- New CI workflow/job.

## Acceptance criteria
- [ ] L1 host test harness builds/links real Berry VM and runs under existing `make test`.
- [ ] Harness core is reusable for future native-module tests, while v1 registers/tests only fs bindings/cases.
- [ ] `fs.list` success and error public contracts are asserted by automated tests.
- [ ] `fs.read_text`, `fs.write_text`, `fs.exists`, `fs.is_file`, `fs.is_dir`, `fs.mkdir`, `fs.remove` public contracts are asserted by automated tests (minimal cases as listed in Scope).
- [ ] Tests pass on fixed code; PR/docs record the regression being guarded (no fault-injection required).
- [ ] No new CI workflow; validation documented with existing commands.

## Validation plan
- Automated: `make format-check`; `make test` (includes new L1 fs/Berry regression coverage via existing host test flow). Run any existing target required by touched scope per `AGENTS.md`.
- Hardware/manual: none.

## Expected areas/files
- `test/` (new L1 Berry VM host harness and fs regression cases; `test/CMakeLists.txt` updates)
- `components/berry_lang/` (Berry VM/native binding build wiring for host test, if needed)
- `components/filesystem/` or test-local VFS/fake support for host harness
- `Makefile` (only if existing `make test` wiring needs adjustment; no new workflow)
- `docs/plan/...` tracking updates

## Dependencies / prerequisites
- PR #118 `fs.list` fix state as baseline/reference.
- Ability to build/link real Berry VM for host L1 tests in this repo (new harness plumbing expected).

## Risks / constraints
- **Harness complexity:** first real-Berry-VM L1 harness in `test/`; may need careful CMake/build and host VFS/fake boundaries.
- "Broader/reusable core" can creep; constrained by v1 boundary (fs only implemented now).
- Berry VM/C-API semantics must be exercised by real VM, not mocks.
- Public contract assertions should be stable/minimal and avoid coupling to C-API internals.

## Open questions
- none

## Progress / evidence
- 2026-12-03: created from PR #118 / RAM hardening fs.list debugging session.
- 2026-12-03: clarification round 1 (user). Decisions: **L1 host + real Berry VM** (over recommended L2 QEMU integration); **scope = fs.list + related fs bindings**; **assert public contract only**; **fit existing targets / no new CI workflow**.
- 2026-12-03: clarification round 2 (user). Decisions: **binding set = fs.list, fs.read_text, fs.write_text, fs.exists, fs.is_file, fs.is_dir, fs.mkdir, fs.remove**; **harness = broader Berry host harness** (higher scope/risk accepted); **regression evidence = tests pass on fixed code** (no fault-injection required).
- 2026-12-03: clarification round 3 (user). Decisions: **harness boundary = reusable core, fs tests only now**; **binding set/contracts accepted as specified** (minimal public-contract cases; exact edge cases finalized during implementation); **wiring = existing `make test` only, no new CI workflow/target name**.
- 2026-12-03: user approved after specification; moved to `docs/plan/ready/` as pre-approved for implementation/PR flow (merge remains human).
