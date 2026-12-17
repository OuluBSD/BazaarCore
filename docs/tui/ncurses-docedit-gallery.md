# DocEdit comparison gallery

This case compares `Upp::DocEdit` with a bounded ncurses text editor probe. The curses side draws and edits a fixed text buffer; it is a primitive-based reference, not a document editor widget with equivalent formatting or caret rules. The CtrlCore side calls `DocEdit::Key` through a local gallery key hook so the scripted terminal input reaches the editor deterministically. No CtrlCore source or theme was changed.

## Reproduce

From the BazaarCore root:

```sh
TUI_CONTROL_CASE=docedit patches/tui-comparison/run-control-gallery.sh task57-docedit-20261217
```

The harness builds the gallery and records two paired 80x25 replays. The inputs are Right six times, `!`, Down, PageDown twice, and `q`. It waits for the caret marker after each Right press, then captures five states with text, ANSI, normalized attribute cells and caret coordinates.

Artifacts are under [`tmp/tui-comparison/task57-docedit-20261217`](../../tmp/tui-comparison/task57-docedit-20261217/). The run used the recorded 16-color tmux palette, with default foreground `#E5E5E5` and background `#000000`.

## Measured states

Both sides started with the same 12-paragraph document. The second paragraph is longer than the 52-cell text width and wraps into two visual rows. Each state marker records `pos`, logical `column,line`, terminal `cell=x,y` and scroll offset in cell rows.

| State | Input completed | ncurses position / cell / scroll | CtrlCore position / cell / scroll |
|---|---|---|---|
| 0 | initial | `0`, `(0,0)`, `(3,2)`, `0` | `0`, `(0,0)`, `(3,2)`, `0` |
| 1 | Right ×6 | `6`, `(6,0)`, `(9,2)`, `0` | `6`, `(6,0)`, `(9,2)`, `0` |
| 2 | insert `!` | `7`, `(7,0)`, `(10,2)`, `0` | `7`, `(7,0)`, `(10,2)`, `0` |
| 3 | Down | `19`, `(7,1)`, `(10,3)`, `0` | `19`, `(7,1)`, `(10,3)`, `0` |
| 4 | PageDown ×2 | `195`, `(7,11)`, `(10,11)`, `3` | `200`, `(12,11)`, `(15,10)`, `3` |

The first four states match logical caret position and reported cell coordinates. In state 4, both report three scrolled cell rows, while CtrlCore's caret is five columns farther into the final paragraph and one row higher on screen. The exact markers and per-cell caret attributes are in each `stepN-attribute-report.txt`.

The CtrlCore text capture omits the first visible character of each paragraph (`alpha` appears as `lpha`, `gamma` as `amma`, `mu` as `u`, and similarly on later lines). The ncurses capture retains those characters. In state 2 both buffers contain `alpha !beta`, but the CtrlCore screen dump still shows `lpha !beta`. This is a captured rendering difference; the gallery does not correct it.

In states 0–3, the ncurses caret cell is reverse video (black on `#E5E5E5`); the corresponding CtrlCore cell uses white on black. The ncurses caret is rendered by reversing the cell under the insertion point. The CtrlCore caret position is reported from `DocEdit::GetCaret()` and the editor's terminal-cell origin; the cell dump does not render the caret shape the same way. State 4 records the ncurses blank caret cell as black on `#E5E5E5` and CtrlCore blank cell as `#E5E5E5` on black.

The comparison's active region is `(0,0,60,18)`. Text and attribute totals for states 0–3 are respectively 12/151 text matches/differences, 11/152 attribute matches/differences and 0 full-cell matches across 163 cells (state 2–3: 164 cells, 12/152 text and 11/153 attributes). State 4 has 18/104 text matches/differences, 21/101 attribute matches/differences and 0 full-cell matches across 122 cells. State marker chrome is reported separately.

The replay comparison records 46 files per replay and `BYTE_IDENTICAL: yes`. Both complete replay trees, including text, ANSI, attrs, inputs, palette and reports, are byte-identical.

## Source and artifacts

- [Gallery DocEdit probe](../../patches/tui-comparison/TuiControlGallery/main.cpp)
- [ncurses text-buffer probe](../../patches/tui-comparison/ncurses-docedit-case.c)
- [Paired replay harness](../../patches/tui-comparison/run-control-gallery.sh)
- [Coordinate and attribute comparator](../../patches/tui-comparison/compare-attrs.py)
- [DocEdit/TextCtrl declaration](../../staged/uppsrc/Ctrl/Lib/TextEdit.h)
- [DocEdit key handling and caret implementation](../../staged/uppsrc/Ctrl/Lib/DocEdit.cpp)
