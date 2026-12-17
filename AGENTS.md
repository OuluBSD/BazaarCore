# AGENTS - BazaarCore Guide

> **Start here:** the map of all public OuluBSD and OuluLinux repositories and the shared agent rules are in [OuluBSD/Map](https://github.com/OuluBSD/Map). Read its [AGENTS.md](https://github.com/OuluBSD/Map/blob/main/AGENTS.md) first; this file adds the rules for this repository.

**Scope**: Applies to the root of `OuluBSD/BazaarCore` and all subpackages within.

## Architecture Tenets
1. **Pristine Upstream Untouched**: Upstream `ultimatepp/uppsrc` is strictly read-only.
2. **Single Subpackage Rule**: All extensions to `Core` belong in `uppsrc/Core/Ext` for single-pass BLITZ compilation. Do not create granular subpackages under `Core/`.
3. **Surgical Patches Only**: Upstream modifications live in `patches/` and must remain minimal hooks.
4. **Build Driver**: Always build using `uppbuilder` (`bin/uppbuilder`).
5. **3D Lives in UppGeometry**: 3D code (3D vectors and matrices, cuboid/volume types such as `Point3`, `Size3`, `Vol_`, `Cub_`, 3D GUI and 3D draw backends) belongs in [OuluBSD/UppGeometry](https://github.com/OuluBSD/UppGeometry), not here. UppGeometry is an optional layer beside BazaarCore: builds add it only when 3D is used (`uppbuilder --uppgeometry <dir>` or `-a <dir>/uppsrc`). No BazaarCore package may `uses` or `#include` an UppGeometry package. Generic 2D and colour code stays in BazaarCore. Existing 3D code in BazaarCore (`Core/Ext/CuboidGeom.h`, `Core/Cuboid`, `Ctrl/Xform3D`) is being moved out; do not add to it.
6. **Optional SDL2GUI3D Ownership**: The `SDL2GUI3D` package and compile-check are maintained in OuluBSD/UppGeometry. BazaarCore retains only the flag-gated integration hook in `patches/CtrlCore.patch`; no package here may `uses` the UppGeometry-owned backend.

## Subpackage Map
- `uppsrc/Core/Ext`: The unified home for Core extras.
- `uppsrc/Terminal`, `PtyProcess`: Developer console infrastructure.
- `uppsrc/Docking`: Desktop docking layout.
- `uppsrc/DropGrid`: Popup Grid dropdown widget.
- `uppsrc/Manager`: Project tracking engine.
- `uppsrc/Skylark`, `AMP`, `Turtle`, `VirtualGui`: Headless services and virtual GUI.

## Staged Upstream Assemblies
- `staged/uppsrc/`: Pristine upstream `uppsrc` with surgical hooks and restructured `Ctrl/Core` & `Ctrl/Lib`.
- `staged/reference/`: 200+ modernized reference packages (`reference/*`).
- `staged/tutorial/`: 55+ modernized tutorial packages (`tutorial/*`).
- `staged/examples/`: 40+ modernized demonstration applications (`examples/*`).
- `staged/upptst/`: 190+ modernized interactive/regression test suites (`upptst/*`).
- `staged/autotest/`: 200+ modernized automated unit test suites (`autotest/*`).
All assemblies can be materialized via `uppbuilder materialize all`. `staged/` is git-ignored; `patches/` is the tracked source.

## Keeping Patches Current With Upstream
`patches/*.patch` are diffs against one pinned upstream U++ revision. Re-check them whenever upstream `uppsrc` moves (periodically, and before any CtrlCore/CtrlLib/Core/Draw change):
- `upstream.lock` records the last upstream revision the patches were verified against. Check it with `tools/check-upstream.sh --pinned`; check latest upstream master with `tools/check-upstream.sh`. Run `--update` only after all patches apply and the CI matrix passes, then commit the lock.
- The weekly `upstream-check.yml` workflow runs both checks. A failure on master means patches need re-anchoring; the pinned check must always pass.
- `tools/check-upstream.sh` works from a cached blob-less clone under `~/.cache/bazaarcore/upstream-check`, so it never touches the user's upstream checkout.
- Record the upstream revision that the current patches were made from. Pick the pristine tree with `--upstream <dir>`; the default checkout at `~/upp/uppsrc` may be newer or older.
- `staged/uppsrc/` is not refreshed when it already exists. Delete the affected `staged/<name>` directory before `uppbuilder --upstream <dir> --apply-patches`, or stale hooks survive.
- Do not run `--make-patches` blindly. On a revision mismatch it rewrites unrelated patches (Core, CtrlCore, Draw) and creates new files for other packages. Hand-add or edit only the hunks you changed, and check them with `patch --dry-run`.
- Verify after an update: rebuild `tests/PageCtrlCheck` from a fresh applied tree and run the CI matrix.

## TUI comparison smoke tests
- Use `patches/tui-comparison/README.md` for paired ncurses/CtrlCore smoke runs and `docs/tui/ncurses-mouse-comparison.md` for the Xvfb/xterm/tmux mouse path.
- The mouse harness expects an existing Xvfb display `:91`; do not start, stop, or reconfigure that display from the harness.
- Keep comparison-only probes under `patches/tui-comparison/` while developing and `staged/upptst/TuiTest01/` and `staged/upptst/TuiTest02/` for the staged U++ packages. Do not edit CtrlCore core/UI sources for these comparisons.
- For the paired palette/default/bold comparison, use `patches/tui-comparison/run-colors.sh` and see `docs/tui/ncurses-color-attributes.md`; it records the active palette and per-cell normalized attributes.

## Task priority (Manager)
- `list open` orders open tasks across projects by score = urgency + strategy (lower first).
- Set `urgency` on tasks (1-5) and `strategy` on projects (1-5); 1 is most important, unset counts as 5.
- The full scales and tie rules are in Manager memory `Task priority` (`mgr memory get OuluBSD/BazaarCore 'Task priority'`).
- A task with an open predecessor (`link-next-task`) is not next, whatever its score.

## Human participation (Manager)
- Tasks persist exactly one participation value: `agent-doable`, `human-operator-required`, or `human-only`.
- Legacy task JSON without the field defaults to `agent-doable` for compatibility; this is not an inferred classification. New task planning should set the value intentionally when known.
- The field is validated by Manager commands and is editable/displayed in ManagerREPL and ManagerApp (GUI and GUI TUI).
