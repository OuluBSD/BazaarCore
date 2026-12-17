# Ncurses / CtrlCore popup visibility and dismissal

This opt-in case follows the help path in ncurses 6.6 `src/test/demo_forms.c`: F1 calls `help_edit_field()`, which opens `popup_msg2()`. The popup implementation in `src/test/popup_msg.c` saves `curscr` with `dupwin`, draws a centered framed window with a pad for the message, waits on the pad, then restores the saved screen with `touchwin`/`wnoutrefresh`/`doupdate`. The comparison probe uses the same fixed-window geometry and restore sequence. CtrlCore uses a focusable child control over the parent and removes it on Escape.

## Reproduction

From the BazaarCore root:

```sh
TUI_TEST_CASE=popup patches/tui-comparison/run-smoke.sh <run-id>
```

Both probes run in 80x25 tmux panes with the same input: `F1`, `Escape`, `q`. Captures are state-gated:

1. `step0`: parent form-like content and parent focus.
2. `step1`: popup visible and popup input focus.
3. `step2`: popup dismissed, parent content restored and focus returned to parent; q is sent after the capture to exit.

The ncurses popup follows `popup_msg.c` geometry at this size: origin `(4,2)`, 70x19. The coordinate report checks the parent content at `(20,9)`, popup text at `(12,9)`, and top-left border at `(4,2)`. Every step saves text, ANSI and CtrlCore attribute captures plus a per-coordinate report and state/focus markers.

The popup restore makes ncurses emit ordinary blank cells across much of the screen, while the CtrlCore periodic text dump omits trailing blank cells. For this popup case only, the comparator excludes cells that are plain default-colored spaces on both sides of the comparison contract; it still compares all visible text, non-default attributes, the popup frame, the three sample coordinates, and the focus/state markers. This avoids counting capture-format padding as screen-content differences.

## Results

Replays `task39-popup-a` and `task39-popup-b` produced byte-identical complete artifact trees (`diff -qr` had no output). Both staged TuiTest01 builds succeeded. Text, normalized attributes, and complete cells match at all captures:

| Step | State / focus | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | Parent / parent | 111 | 0 | 0 |
| 1 | Popup open / popup | 408 | 0 | 0 |
| 2 | Restored parent / parent | 113 | 0 | 0 |

All state and focus markers agree. At step 0, `(20,9)` is the parent `P`; at step 1 it is covered by the popup and blank, `(12,9)` contains the expected popup `e`, and `(4,2)` is the `┌` border. At step 2 the parent `P` and underlying parent view are restored, the popup sample returns to blank, and `(4,2)` returns to the parent's blank cell. No compared text or normalized attribute differences remain.

Artifacts are under `tmp/tui-comparison/task39-popup-a/` and `task39-popup-b/`, including `step0-attribute-report.txt` through `step2-attribute-report.txt`, the popup geometry/input metadata, and palette snapshot.

## Scope

This checks one F1 help popup, Escape dismissal, and parent restoration at 80x25. It does not test popup scrolling, resize behavior, alternate dismissal keys, or other window stacking modes. No CtrlCore core/UI source or Xform3D changes were made.
