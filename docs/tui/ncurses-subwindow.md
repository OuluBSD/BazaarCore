# Ncurses / CtrlCore subwindow visibility comparison

This opt-in case isolates the subwindow portion of ncurses 6.6 `src/test/testcurs.c`'s `inputTest()`: create a `subwin`, paint it over existing parent content, then delete it and repaint the parent. It omits the timed keyboard loop, echo/input, mouse handling, and unrelated tests.

## Reproduction

From the BazaarCore root:

```sh
TUI_TEST_CASE=subwindow patches/tui-comparison/run-smoke.sh <run-id>
```

The paired probes use an 80x25 tmux pane and the same `Space`, `Space`, `q` sequence. Captures are gated by explicit state markers and stable pane contents:

1. `step0`: parent-only view, including text behind the future child region.
2. `step1`: child `subwin`/CtrlCore child control visible over the parent. The child has a red background (ANSI palette slot 1, `#CD0000`), slot 7 text (`#E5E5E5`), and a bold border and label.
3. `step2`: child deleted/removed and parent fully redrawn, restoring the covered parent text.

Each step saves text and ANSI captures for both implementations, CtrlCore `.attrs`, a palette snapshot, and a coordinate-by-coordinate report. The report also checks state markers and representative backing-content and border cells: `(50,13)` and `(48,10)`.

## Results

Replays `task26-subwindow-a` and `task26-subwindow-b` produced byte-identical complete artifact trees (`diff -qr` had no output). Both TuiTest01 builds succeeded. Text, normalized attributes, and complete cells matched at every captured step:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | Parent only | 252 | 0 | 0 |
| 1 | Child present | 646 | 0 | 0 |
| 2 | Child removed | 254 | 0 | 0 |

Both state markers agreed at every step. At step 0, `(48,10)` and `(50,13)` contain the parent text. At step 1, `(48,10)` is a bold `┌` with `#E5E5E5` on `#CD0000`; `(50,13)` is a blank cell with the same red background, covering the parent text. At step 2, both parent strings are restored at those coordinates. No text or normalized attribute differences remain.

Artifacts and per-cell details are under `tmp/tui-comparison/task26-subwindow-a/` and `task26-subwindow-b/`, including `step0-attribute-report.txt` through `step2-attribute-report.txt`.

## Scope

The ncurses probe creates a real `subwin` sharing `stdscr` storage; the CtrlCore comparison uses a child `Ctrl` added and removed from the parent. Both are explicitly repainted at each state boundary. This covers visible overlay, backing content, and redraw after removal; it does not claim that the two libraries have identical internal storage or invalidation semantics. The broader Task 26 still has remaining feature cases.
