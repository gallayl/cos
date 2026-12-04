# Frontend editor and file-tree decomposition

- **ID:** frontend-editor-file-tree-decomposition
- **Status:** needs-clarification
- **Created:** 2026-12-03
- **Source/links:** Code audit (2026-12-03, ponytail-audit) findings on `frontend/src/editor/editor-app.tsx` and `frontend/src/editor/file-tree-view.tsx`; candidate R25 slice (R25 is an idea/inventory, not a ready plan): [R25 refactoring and testability](../../ideas/2026-11-10-refactoring-and-testability.md). Related: `frontend/src/editor/editor-app.tsx`, `frontend/src/editor/file-tree-view.tsx`, `frontend/src/editor/file-cache.ts`, `frontend/src/editor/file-tree.ts`.
- **Approval:** pending (specify and approve before implementation)

## Summary
The web IDE editor shell contains large UI components with multiple responsibilities. `EditorApp` mixes document lifecycle, device file open/save, compile/diagnostics, import/type registration, notifications, and layout. `FileTreeView` mixes remote tree loading, DnD, context menu/actions, file CRUD, workspace TS registration, and UI state. This makes behavior changes risky and hard to test.

## Scope
- Decompose `EditorApp` and `FileTreeView` into smaller focused modules/components/hooks/services with clear boundaries.
- Preserve existing user-visible IDE behavior (open/edit/save/compile/preview, file tree operations, diagnostics, notifications) unless explicitly approved.
- Improve testability by moving pure/async logic out of large render closures where practical.

## Non-goals
- New IDE features, visual redesign, or editor workflow changes.
- Large state-management framework introduction.
- Backend/firmware API changes unless a separately approved bug requires them.

## Acceptance criteria
- [ ] `EditorApp` and `FileTreeView` responsibilities are split into focused units; UI behavior remains equivalent for covered flows.
- [ ] Existing frontend tests pass; add/update tests for extracted logic or critical UI flows affected by the split.
- [ ] Frontend checks pass: `yarn format:check`, `yarn lint`, `yarn test`, `yarn build` in `frontend/`.
- [ ] Any intentional behavior changes are explicitly documented and approved.

## Validation plan
- Automated: from `frontend/`, run `yarn format:check`, `yarn lint`, `yarn test`, `yarn build` per AGENTS.
- Hardware/manual: optional manual smoke in browser against a device for file open/save/tree operations if behavior is touched; not required for pure refactor if covered by automated tests.

## Expected areas/files
- `frontend/src/editor/editor-app.tsx`, `frontend/src/editor/file-tree-view.tsx`, `frontend/src/editor/file-tree.ts`, `frontend/src/editor/file-cache.ts`, `frontend/src/editor/*`, related tests under `frontend/src/editor/` or `frontend/src/ide/`.

## Dependencies / prerequisites
- **No hard external blocker.** Can be done as behavior-preserving frontend refactor when scoped.
- Coordinate with active frontend/editor work to avoid merge conflicts.
- Decide first safe slice (extract pure logic/services first recommended).

## Risks / constraints
- UI regressions in file operations or compile/save flows can be subtle.
- Over-abstraction would violate project simplicity; keep extracted units small and concrete.

## Open questions
- [ ] Confirm triage as R25 slice vs standalone frontend-maintainability item (default: R25 slice).
- [ ] What is the first safe slice: extract pure logic/services only, or split both components in one PR?
- [ ] Which user-visible flows are mandatory smoke checks (open/save, rename/move/delete, compile/preview, diagnostics)?
- [ ] Is there appetite for adding/expanding frontend tests before refactor, or as part of the same item?

## Progress / evidence
- 2026-12-03: Created from code audit findings; needs clarification/approval before implementation.
