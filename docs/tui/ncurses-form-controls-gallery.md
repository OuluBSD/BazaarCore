# Ncurses forms and Upp::EditString / Upp::EditInt / Upp::Option comparison

Task55 compares two editable values and a binary Option in one isolated 80x25 gallery case. Ncurses forms handle the text and integer entries. Because ncurses has no standard checkbox control, the probe draws a textual `[ ]` / `[x]` toggle row as the closest primitive.

## Reproduce

From the BazaarCore root:

```sh
TUI_CONTROL_CASE=forms patches/tui-comparison/run-control-gallery.sh task55-forms-20261216
```

The paired harness builds the probes and runs two private tmux replays at 80x25. Both receive `Tab`, `Ada`, `Left`, `Tab`, `42`, `Tab`, `Space`, `Space`, `q`. Captures are taken after each meaningful state: anchor, Name focus, entered text, caret-left, Count focus, entered integer, Option focus, checked and unchecked. Text, ANSI, normalized RGB/attributes, caret coordinates, toggle coordinates and full replay trees are saved. CtrlCore dumps are copied only after two byte-identical snapshots contain the expected state marker. Cursor captures use pane cell coordinates; visibility blink is excluded.

For deterministic traversal, an app-local CtrlCore key hook maps the scripted Tabs to `SetFocus()` on Name, Count, and Option. The ncurses probe changes the current form field through the forms API. This verifies the scripted state sequence; the CtrlCore adapter does not claim default Tab traversal parity.

## Measured result

The build succeeded. Both replay trees contain 96 files and are byte-identical (`replay-tree-comparison.txt`: `BYTE_IDENTICAL: yes`; `diff -qr` reports no differences). All nine state markers are present on both sides. The compared control region is `(0,0)` through `(49,11)`, 600 cells. All 1,400 cells outside it match completely in every state.

| State group | Full-screen text | Attributes | Full cell tuples | Control-region text / attrs / tuples |
|---|---:|---:|---:|---:|
| Steps 0–5: anchor, text entry/caret movement, integer entry | 1,990 match / 10 differ | 1,954 / 46 | 1,951 / 49 | 590 / 10; 554 / 46; 551 / 49 |
| Steps 6–8: Option focus, on, off | 1,990 / 10 | 1,943 / 57 | 1,943 / 57 | 590 / 10; 543 / 57; 543 / 57 |

The 10 text differences in every state are all on the Option row at y=9. Ncurses uses the four-cell `[ ] ` / `[x] ` text indicator and places `Enable` at `(19,9)`. CtrlCore uses the single-cell `☐` / `☑` glyph at `(15,9)` and starts `Enable` at `(16,9)`. The toggle indicator coordinate itself is `(15,9)` on both sides. With Option focused, ncurses reverses the check text; CtrlCore underlines its label. The focus styling accounts for the increase from 46 to 57 differing attribute cells.

The text caret positions match in every editable-field state: Name starts at `(15,3)`, moves to `(18,3)` after typing `Ada`, then `(17,3)` after Left; Count starts at `(15,6)` and moves to `(17,6)` after typing `42`. Baseline anchor cursor coordinates are ncurses `(1,1)` and CtrlCore `(0,0)`. Option states have no applicable text caret.

Ncurses palette index 7 maps to `#E5E5E5`; CtrlCore text is `#FFFFFF`. The active form fields use ncurses `A_UNDERLINE` background styling. Across steps 0–5, 28 field cells differ by underline attribute (16 Name cells plus 12 Count cells); the two captions also differ in foreground on 11 cells. The remaining attribute differences are on the Option indicator/text cells. The normalized RGB tuples and every differing coordinate are in `step0-attribute-report.txt` through `step8-attribute-report.txt`.

## Limits

The ncurses form field contents visibly show `Ada` and `42`; the probe's status marker records the scripted values because ncurses `field_buffer()` did not expose the active field's edits before focus moved away. The visual field output, caret positions, and post-traversal capture are the paired evidence for those entries. This case does not test rejected input or validation; it enters the valid integer `42` into a `TYPE_INTEGER` field.

The `Option` comparison is intentionally primitive-level. Ncurses draws a text check mark and manually handles Space, while CtrlCore runs the real `Option` control and its image glyph. The test does not claim matching control metrics, colors, focus rendering, keyboard auto-repeat, or validation rules.

## References

- [ncurses `demo_forms.c`](../../tmp/ncurses-6.6-20261212/src/test/demo_forms.c)
- [ncurses `form_driver_w.c`](../../tmp/ncurses-6.6-20261212/src/test/form_driver_w.c)
- [`EditField` and `EditInt` declarations](../../staged/uppsrc/Ctrl/Lib/EditCtrl.h)
- [`Option` declaration](../../staged/uppsrc/Ctrl/Lib/PushCtrl.h)
- [`Option` key action and paint behavior](../../staged/uppsrc/Ctrl/Lib/Button.cpp)
- [ncurses forms / textual toggle probe](../../patches/tui-comparison/ncurses-form-controls-case.c)
- [CtrlCore gallery case](../../patches/tui-comparison/TuiControlGallery/main.cpp)
- [paired gallery harness and stable captures](../../patches/tui-comparison/run-control-gallery.sh)
- [cell/attribute/caret report](../../patches/tui-comparison/compare-attrs.py)
- [measured replay artifacts](../../tmp/tui-comparison/task55-forms-20261216/replay-1/attribute-summary.txt)
