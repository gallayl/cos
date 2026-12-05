# Frontend editor and file-tree decomposition

- **ID:** frontend-editor-file-tree-decomposition
- **Status:** done (PR #126 merged)
- **Created:** 2026-12-03
- **Updated:** 2026-12-04
- **Source/links:** Code audit (2026-12-03, ponytail-audit) findings on `frontend/src/editor/editor-app.tsx` and `frontend/src/editor/file-tree-view.tsx`; R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: `frontend/src/editor/editor-app.tsx`, `frontend/src/editor/file-tree-view.tsx`, `frontend/src/editor/file-cache.ts`, `frontend/src/editor/file-tree.ts`.
- **Approval:** approved by user (2026-12-04, clarify-feature session) after specification; pre-approved for implementation/PR flow (merge remains human).

## Summary
The web IDE editor shell contains large UI components with multiple responsibilities. `EditorApp` mixes document lifecycle, device file open/save, compile/diagnostics, import/type registration, notifications, and layout. `FileTreeView` mixes remote tree loading, DnD, context menu/actions, file CRUD, workspace TS registration, and UI state. This makes behavior changes risky and hard to test.

## Decisions (recorded 2026-12-04, clarify-feature, user)
- **Triage:** **R25 slice** (Recommended). Track as R25 refactoring/testability idea/inventory slice; R25 itself not a ready plan.
- **First safe slice:** **Extract pure logic/services first** (Recommended). Move pure/async logic out of large render closures/components before any larger UI split; do not split both components in one PR as the first slice.
- **Mandatory smoke checks (all required for this slice):** Open/save, Rename/move/delete, Compile/preview, Diagnostics/notifications.
- **Tests timing:** **As part of the same item** (Recommended). Add/update tests alongside extraction/split.

## Scope
- First slice only: extract pure logic/services/helpers from `frontend/src/editor/editor-app.tsx` and/or `frontend/src/editor/file-tree-view.tsx` into focused modules with clear boundaries, keeping UI behavior equivalent.
- Preserve existing user-visible IDE behavior for open/edit/save, file tree CRUD/move, compile/preview, and diagnostics/notifications unless explicitly approved.
- Add/update tests in the same item for extracted logic and critical affected flows.

## Non-goals
- New IDE features, visual redesign, or editor workflow changes.
- Large state-management framework introduction.
- Backend/firmware API changes unless a separately approved bug requires them.
- Splitting both components fully in one PR as the initial slice; further splits can be follow-up items.

## Acceptance criteria
- [ ] Pure/async logic/services are extracted from `EditorApp` and/or `FileTreeView` into focused units; render components become thinner without behavior change.
- [ ] Existing frontend tests pass; tests added/updated in same item for extracted logic/critical affected flows.
- [ ] Mandatory smoke flows pass (automated where covered; manual browser smoke only if needed): open/save, rename/move/delete, compile/preview, diagnostics/notifications.
- [ ] Frontend checks pass in `frontend/`: `yarn format:check`, `yarn lint`, `yarn test`, `yarn build`.
- [ ] Any intentional behavior change is explicitly documented and approved (none expected).

## Validation plan
- Automated (required): from `frontend/`, run `yarn format:check`, `yarn lint`, `yarn test`, `yarn build` (per `AGENTS.md`; report exact outcomes).
- Manual (optional, only if automated coverage is insufficient for touched flow): browser smoke against a device for open/save, rename/move/delete, compile/preview, diagnostics/notifications; record evidence or state not run.

## Expected areas/files
- `frontend/src/editor/editor-app.tsx`
- `frontend/src/editor/file-tree-view.tsx`
- `frontend/src/editor/file-tree.ts`, `frontend/src/editor/file-cache.ts` (as needed by extraction)
- New/updated focused modules under `frontend/src/editor/` (only as needed; keep small/concrete)
- Related tests under `frontend/src/editor/` and/or `frontend/src/ide/`

## Dependencies / prerequisites
- No hard external blocker. Behavior-preserving frontend refactor.
- Coordinate with active frontend/editor work to avoid merge conflicts.
- Node 24.x + Yarn available for frontend checks (`yarn install --frozen-lockfile` if deps stale).

## Risks / constraints
- UI regressions in file operations or compile/save flows can be subtle; mandatory smoke flows mitigate.
- Over-abstraction would violate project simplicity; keep extracted units small and concrete.
- Large component edits can conflict with parallel frontend work.

## Open questions
- None (user decisions recorded 2026-12-04).

## Progress / evidence
- 2026-12-03: Created from code audit findings; needs clarification/approval before implementation.
- 2026-12-04 (clarify-feature, user): recorded decisions (R25 slice, extract pure logic/services first, all four smoke flows mandatory, tests in same item). Spec drafted with Ready-contract fields.
- 2026-12-04 (clarify-feature, user): explicit approval recorded; moved to `docs/plan/ready/frontend-editor-file-tree-decomposition.md` (pre-approved for implementation/PR flow; merge remains human).

- 2026-12-04 (implementation, branch `feat/frontend-editor-file-tree-decomposition`, base `origin/main@a141c2e`): extracted Berry dependency-scan/compile-write workflow from `frontend/src/editor/editor-app.tsx` into `frontend/src/editor/berry-compile-workflow.ts` (pure/async helpers with injected deps). `EditorApp` now wires device/cache/auth deps; behavior unchanged. Added unit tests `frontend/src/editor/berry-compile-workflow.test.ts` (outdated dep detection/recursive scan/skip unreadable dep, compile-write success/failure/non-TS path).
  - Validation (exact): `cd frontend && yarn format:check` PASS; `yarn lint` PASS; `yarn test` PASS (20 files, 153 tests); `yarn build` PASS (tsc+vite).
  - Mandatory smoke flows (open/save, rename/move/delete, compile/preview, diagnostics/notifications): not manually browser-smoked in this run (no device/browser session attached); covered indirectly by existing automated tests + unchanged UI wiring/build. Manual browser smoke remains recommended on hardware/device before merge confidence.
  - Independent review (`reviewer` subagent, session `ses_dbede3c4effe4BYZneP11lHXhP`): 2 actionable test-coverage findings (missing-`.be` case; read/write error parity branches) fixed; re-review found no remaining actionable findings. No production code changes after review.
  - PR: https://github.com/gallayl/cos/pull/126 (ready for review). CI run 47339989198: all required checks green (frontend lint/format/test/build passed; unrelated path-filtered jobs skipped by workflow as expected).
  - Manual browser smoke (open/save, rename/move/delete, compile/preview, diagnostics/notifications): not run (no device/browser session attached). PR comment posted requesting validation or explicit waiver: https://github.com/gallayl/cos/pull/126#issuecomment-7412336953.
  - Remaining human actions: review/approval, manual browser smoke validation/waiver, and merge (human).

- 2026-12-05 (doc hygiene): PR #126 merged (main 06d4d64). Removed stale duplicate from ready queue.
