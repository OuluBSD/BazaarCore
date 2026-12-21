# ai-upp provenance records

Ideas and code mined from OuluBSD/ai-upp. ai-upp is not a build dependency.
Each record names the source file, the exact commit, and the blob hash, so the
source can be re-read later. Records describe what was taken and where it lands.

## PR-0001: Core/Ext consolidation and thin Core.h hooks

- Source: ai/info/bazaarcore-and-patched-uppsrc-architecture.md (ai-upp)
- Source commit: 6803b80d47daaf8a066d394805a07405e02460ed (last commit touching the file)
- ai-upp HEAD when read: 2c6ff78ff7b464ca6ba64abecb08f0c30361b035
- Source blob sha256: 6d5296072c261c5bee6d793df30d3b2f3e3df705cae89f20973bd0531d92ac87
- Idea taken: keep upstream Core patches to one or two include hooks. Put the
  implementation in a single Core/Ext subpackage, and merge loose uppsrc/Core
  extras into it.
- Maps to: BazaarCore Task 29 (Core/Ext decoupling and patch minimization).
- Status: idea only. No code copied. Core.patch still has 21 hunks; the
  reduction is open work.
- Checked against this record: the spec's "1-2 line hook" rule does not yet
  hold for patches/Core.patch.

### PR-0001 comparison (checked against ai-upp patches/Core.patch)

- ai-upp patches/Core.patch (commit 85846c6a5a, 2026-11-01): 2 files, 2 hunks.
  Core.h adds the Core/Ext/Ext.h hook. Core.upp adds `uses Core/Ext;`.
- BazaarCore patches/Core.patch: 9 files, 21 hunks. The Core.h and Core.upp
  hunks match ai-upp's. The other 7 files (config.h, Heap.h, ValueUtil.h,
  String.h, Color.h, Color.cpp, Debug.cpp) are the Task 29 reduction targets:
  each needs to move into Core/Ext, or be dropped if unneeded.
- Not done: no code copied from ai-upp; no patch change made.

## PR-0002: Ctrl::Access(Visitor&), WhenAccess, ArrayCtrl::Access

- Source repo: ~/OuluBSD/ai-upp
- Source commit: 6803b80 (ai-upp HEAD when read: 2c6ff78ff7)
- Source files and lines at 6803b80:
  - uppsrc/CtrlCore/CtrlCore.h:1088 virtual bool Access(Visitor& v);
  - uppsrc/CtrlCore/CtrlCore.h:1189 Event<Visitor&> WhenAccess;
  - uppsrc/CtrlCore/Ctrl.cpp:60 bool Ctrl::Access(Visitor& v) body
  - uppsrc/CtrlLib/ArrayCtrl.cpp:3199 bool ArrayCtrl::Access(Visitor& v) body
- Idea and code taken: only the Access hunks. Imported as surgical patch hunks:
  - patches/CtrlCore.patch, commit aee2a5a (CtrlCore.h forward decl, Access, WhenAccess; Ctrl.cpp body)
  - patches/CtrlLib.patch, commit d1c416c (ArrayCtrl.h forward decl and Access; ArrayCtrl.cpp body)
- Not imported: unrelated ai-upp drift in the same files (VFS include, NOGTK alias, ArrayCtrl grid and sort, and other CtrlLib Access overrides).
- Maps to: BazaarCore task 12 (structural half, 12b, still to do). Task 064 (rendering-only) does not depend on it.
- Verification: CtrlCore patch dry-runs clean on pristine d9b637c. CtrlLib new sections apply clean; existing CtrlLibInit.cpp and CtrlLib.upp hunk failures are pre-existing. staged/ regenerated; ManagerApp-tui test run 4 passes; TuiSnapshotGate 21 passed, 3 failed (unchanged).
