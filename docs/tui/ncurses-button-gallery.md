# Ncurses action-row and Upp::Button comparison

Task53 compares an actual `Upp::Button` with the closest ncurses primitive: a labeled selectable action row. The ncurses side draws the row and its inverse selection itself; ncurses has no standard push-button widget in the base library.

## Reproduction

From the BazaarCore root:

```sh
TUI_CONTROL_CASE=button patches/tui-comparison/run-control-gallery.sh task53-button-20261216
```

The harness builds the gallery and ncurses probe, uses paired private tmux sessions at 80x25, and sends the same `Tab`, `Enter`, `d`, `q` sequence to each. It captures four states after the first three keys. Each replay stores text and ANSI captures, CtrlCore attributes, normalized ncurses attributes, palette and case metadata, per-cell reports and a coordinate summary. Diagnostic raw streams are not required for this keyboard-only case.

The target `Action` button is normal in step0 while the `Other` anchor has focus. Tab focuses `Action`; Enter activates it and sets a persistent `run=1` marker; `d` disables it and returns focus to `Other`. The ncurses probe applies the equivalent selection, activation marker and disabled-row state. In the CtrlCore comparison probe, an app-local key hook maps this scripted Tab to `action.SetFocus()` so that both sides reach the requested target-focus state. This is a probe adapter; it does not claim default CtrlCore Tab traversal parity.

## Measured result

Build succeeded. Both replay trees contain 38 files and are byte-identical; `replay-tree-comparison.txt` says `BYTE_IDENTICAL: yes`, and `diff -qr` reports no differences. Every expected state marker was present on both sides.

All 2,000 screen cells per step match in text. The 220-cell control region `(0,0)` through `(19,10)` has 220 text matches and 172 attribute matches / 48 differences in each state. The remaining 1,780 cells have matching text and attributes in steps 0–2 and step 3. The 48 attribute differences are exactly the two button surfaces: 12 columns by 2 rows for `Other` and 12 by 2 for `Action`. No status/help chrome attributes differ.

The label coordinates match in all states: `Other` begins at `(5,4)` and `Action` at `(5,7)`. The visible text and the persistent state marker match at every capture. The measured target label attributes are:

| State | Ncurses `Action` | CtrlCore `Action` |
|---|---|---|
| Normal | `#E5E5E5` on `#000000`, regular | `#FFFFFF` on `#343434`, regular |
| Focused | `#000000` on `#E5E5E5`, bold | `#FFFFFF` on `#005AB4`, underline |
| Activated after Enter | `#000000` on `#E5E5E5`, bold | `#FFFFFF` on `#005AB4`, underline |
| Disabled, focus returned to `Other` | `#7F7F7F` on `#000000`, regular | `#808080` on `#202020`, regular |

In step0 and step3, the `Other` anchor is focused. Ncurses uses black on `#E5E5E5` with bold; CtrlCore uses white on `#005AB4` with underline. The exact cell tuples for both buttons and every screen coordinate are in `step0-attribute-report.txt` through `step3-attribute-report.txt`; marker and sample-cell checks are in `gallery-coordinate-report.txt`.

## Press state and scope

The capture after Enter is an **activated** state: it records the persistent action callback marker after the key event completes. It does not claim a visual pressed-state match. The TUI key dispatch synthesizes key-up as part of the same dispatch, so this paired keyboard sequence has no stable interval in which the transient pressed paint can be captured. No mouse press-hold case was added.

This compares a small action-row interaction only. It does not compare mouse activation, repeat, double-click, access keys, default/cancel buttons, alternate Button styles, or application-specific validation. There were no CtrlCore/core/theme or Xform3D source edits, and no commit or push.

## References

- [`Button` and `Pusher` declarations](../../staged/uppsrc/Ctrl/Lib/PushCtrl.h)
- [`Pusher` key-down/key-up and `Button::Key` behavior](../../staged/uppsrc/Ctrl/Lib/Button.cpp)
- [TUI key dispatch and synthesized key-up](../../staged/uppsrc/Ctrl/Core/TuiCtrl.cpp)
- [ncurses Button comparison probe](../../patches/tui-comparison/ncurses-button-case.c)
- [paired gallery harness](../../patches/tui-comparison/run-control-gallery.sh)

## Shared focus underline removal (Task60)

The TUI `TuiDrawFocus` overlay no longer adds underline attributes to its rectangle; independently drawn underlines remain. This affects every caller of the shared focus drawing function, so controls that relied solely on that overlay can lose their visible focus indicator. Theme colors are unchanged.

The 80×25 Button replay `task60-no-focus-underline` built successfully and its two 38-file replay trees were byte-identical. All 2,000 text cells matched at each step; each step had 1,952 attribute matches and 48 differences. In step1 and step2, focused `Action` at (5,7) was white on `#005AB4`, regular and not underlined; in step3 focused `Other` at (5,4) had the same attributes. The ncurses focused text was black on `#E5E5E5`, bold and not underlined. Step0 CtrlCore `Other` at (5,4) was white on `#343434`, regular and not underlined. Existing color and bold differences remain.

## TUI Dark highlight color (Task61)

TUI Dark now supplies `#D3D7CF` as its shared highlight background and black as highlight text. In the 80×25 `task61-button` replay, focused Action at (5,7) in steps 1 and 2, and focused Other at (5,4) in step 3, have black text on `#D3D7CF`, regular and without underline. Ncurses uses black on `#E5E5E5`, bold. All four steps have 2,000 matching text cells and 1,952 matching attribute cells; the two 38-file replay trees are byte-identical. The MenuBar replay also shows black text on `#D3D7CF` for highlighted File at (1,0); its two 46-file trees are byte-identical.

## Stray terminal cursor (Task62)

The TUI backend now checks whether the focused control supplies a non-null caret before showing the terminal cursor. Buttons and other controls without a caret no longer cause a blinking cursor at an unrelated position. Text fields retain their editing caret, and terminal cursor visibility is restored on exit.

The `task62-button` 80×25 paired run built successfully and both 38-file replay trees were byte-identical. Private tmux cursor samples stayed hidden through Button focus, activation and disable states. In the `task62-forms` run, both 96-file trees were byte-identical; direct sampling found the anchor cursor hidden and the editing caret blinking at (15,3). Cursor visibility returned after exit. All patches applied to the pinned upstream revision.
