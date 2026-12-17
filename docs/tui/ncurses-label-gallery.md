# Ncurses labels and Upp::Label / Upp::LabelBox comparison

Task54 compares `Label` alignment, an explicit `&Name` access key with its associated `EditString`, and a `LabelBox` with interior text. The ncurses probe uses ordinary screen drawing and an ACS window because ncurses does not provide these CtrlCore static controls.

## Reproduce

From the BazaarCore root:

```sh
TUI_CONTROL_CASE=label patches/tui-comparison/run-control-gallery.sh task54-label-20261216
```

The harness builds both sides, opens paired private tmux sessions at 80x25, and captures baseline then `M-n` (Alt+N), followed by `q`. It saves text, ANSI, CtrlCore attribute, normalized ncurses attribute, cursor, palette, and per-cell coordinate artifacts. The CtrlCore text/attribute dump is required to remain stable before capture; the focus state also waits for the terminal cursor to report the Name edit caret at `(18,3)`. Raw terminal streams remain outside the replay trees.

The palette mapping is recorded in each replay's `palette.json`: ncurses palette index 7 is `#E5E5E5`, index 0 is `#000000`; CtrlCore uses `#FFFFFF` text and its focused EditString uses `#005AB4` selection background.

## Measured result

The build succeeded. Both replay trees contain 26 files and are byte-identical (`replay-tree-comparison.txt`: `BYTE_IDENTICAL: yes`; `diff -qr` reports no differences). Both sides show both expected state markers. Across the 2,000 screen cells, all cells outside the direct control region `(0,0)` through `(53,15)` match in text and normalized attributes in both states.

| State | Full-screen text | Full-screen attributes | Full cell tuples | Direct 864-cell region text / attrs / tuples |
|---|---:|---:|---:|---:|
| Baseline, focus anchor | 1,928 match / 72 differ | 1,927 / 73 | 1,906 / 94 | 792 / 72; 791 / 73; 770 / 94 |
| Alt+N, focus Name | 1,928 / 72 | 1,922 / 78 | 1,901 / 99 | 792 / 72; 786 / 78; 765 / 99 |

The remaining 1,136 cells outside the control region match completely. Every text difference is on the LabelBox boundary at x=20..49, y=7..14. Ncurses draws 72 ACS frame cells. CtrlCore's TUI dump has blank boundary cells with `#606060` background and no literal frame glyphs. The interior word `inside` starts at `(23,11)` on both sides. The title starts at `(22,7)` in ncurses and `(21,7)` in CtrlCore; the CtrlCore title cells are underlined in the captured attributes.

The other text coordinates match: right-aligned `Name:` starts at `(9,3)`, `Ada` at `(15,3)`, and centered `Centered` at `(38,3)`. The visible access-key underline is on the `N` at `(9,3)` after Alt+N in both outputs. The normalized foreground is `#E5E5E5` in ncurses and `#FFFFFF` in CtrlCore for these labels and the `inside` text.

| State | ncurses pane cursor | CtrlCore pane cursor |
|---|---|---|
| Baseline | `(29,11)`, hidden | `(0,0)`, hidden |
| Alt+N | `(29,11)`, hidden | `(18,3)`, visible |

The CtrlCore caret coordinate is at the end of `Ada`. The ncurses probe paints `Ada` with ordinary window output and hides the terminal cursor; it simulates Alt+N focus in the state marker and does not implement a native editable field or caret. This distinction is kept in the report rather than presented as ncurses form behavior.

## Interpretation and limits

CtrlCore `Label::HotKey` forwards an access key to the next focusable control; the paired case verifies `&Name` moves focus to the following `EditString` and makes the access key visible. The test only covers this explicit mnemonic and this target. It does not test automatic access-key assignment, repeated mnemonics, other focus traversal, input editing, or a full ncurses form. The ncurses side is a drawing and input simulation using `getch`, not an equivalent control implementation.

The `LabelBox` result is a native rendering difference: CtrlCore draws a shaded edge and title through `LabelBox::Paint`, while the ncurses reference draws a character-cell box. The run records that difference; it does not adjust a general theme or CtrlCore renderer.

## References

- [`Label`, `LabelBox`, and alignment declarations](../../staged/uppsrc/Ctrl/Lib/StaticCtrl.h)
- [`Label::SetLabel`, access-key focus, and `LabelBox::Paint`](../../staged/uppsrc/Ctrl/Lib/Static.cpp)
- [TUI keyboard dispatch](../../staged/uppsrc/Ctrl/Core/TuiKbd.cpp)
- [ncurses Label/LabelBox probe](../../patches/tui-comparison/ncurses-label-case.c)
- [CtrlCore gallery case](../../patches/tui-comparison/TuiControlGallery/main.cpp)
- [paired gallery harness and stable capture](../../patches/tui-comparison/run-control-gallery.sh)
- [cell/attribute comparison report](../../patches/tui-comparison/compare-attrs.py)
- [measured replay artifacts](../../tmp/tui-comparison/task54-label-20261216/replay-1/attribute-summary.txt)
