# AGENTS - BazaarCore Guide

**Scope**: Applies to the root of `OuluBSD/BazaarCore` and all subpackages within.

## Architecture Tenets
1. **Pristine Upstream Untouched**: Upstream `ultimatepp/uppsrc` is strictly read-only.
2. **Single Subpackage Rule**: All extensions to `Core` belong in `uppsrc/Core/Ext` for single-pass BLITZ compilation. Do not create granular subpackages under `Core/`.
3. **Surgical Patches Only**: Upstream modifications live in `patches/` and must remain minimal hooks.
4. **Build Driver**: Always build using `uppbuilder` (`bin/uppbuilder`).

## Subpackage Map
- `uppsrc/Core/Ext`: The unified home for Core extras.
- `uppsrc/Terminal`, `PtyProcess`: Developer console infrastructure.
- `uppsrc/Docking`: Desktop docking layout.
- `uppsrc/DropGrid`: Popup Grid dropdown widget.
- `uppsrc/Manager`: Project tracking engine.
- `uppsrc/Skylark`, `AMP`, `Turtle`, `VirtualGui`: Headless services and virtual GUI.

## Staged Upstream Assemblies
- `patched-uppsrc/` / `applied-patches/`: Pristine upstream `uppsrc` with surgical hooks and restructured `Ctrl/Core` & `Ctrl/Lib`.
- `applied-reference/`: 200+ modernized reference packages (`reference/*`).
- `applied-tutorial/`: 55+ modernized tutorial packages (`tutorial/*`).
- `applied-examples/`: 40+ modernized demonstration applications (`examples/*`).
- `applied-upptst/`: 190+ modernized interactive/regression test suites (`upptst/*`).
- `applied-autotest/`: 200+ modernized automated unit test suites (`autotest/*`).
All assemblies can be materialized via `uppbuilder materialize all`. All `applied-*/` and `patched-*` are git-ignored.

## Keeping Patches Current With Upstream
`patches/*.patch` are diffs against one pinned upstream U++ revision. Re-check them whenever upstream `uppsrc` moves (periodically, and before any CtrlCore/CtrlLib/Core/Draw change):
- Record the upstream revision that the current patches were made from. Pick the pristine tree with `--upstream <dir>`; the default checkout at `~/upp/uppsrc` may be newer or older.
- `applied-patches/` is not refreshed when it already exists. Delete the affected `applied-*/` directory before `uppbuilder --upstream <dir> --apply-patches`, or stale hooks survive.
- Do not run `--make-patches` blindly. On a revision mismatch it rewrites unrelated patches (Core, CtrlCore, Draw) and creates new files for other packages. Hand-add or edit only the hunks you changed, and check them with `patch --dry-run`.
- Verify after an update: rebuild `tests/PageCtrlCheck` from a fresh applied tree and run the CI matrix.
