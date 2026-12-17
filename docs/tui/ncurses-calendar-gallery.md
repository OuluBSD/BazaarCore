# Calendar comparison gallery

This case compares `Upp::Calendar` with a small ncurses calendar drawn as a seven-column curses grid. The ncurses side is a drawing primitive, not a calendar widget. The CtrlCore side uses the public `Calendar` control. This comparison therefore measures displayed states and selected dates; it does not claim matching control semantics.

## Reproduce

From the BazaarCore root, run:

```sh
TUI_CONTROL_CASE=calendar patches/tui-comparison/run-control-gallery.sh task56-calendar-20261216
```

The harness builds the staged `TuiControlGallery`, uses two private 80x25 tmux replay servers and sends `PageDown`, `Right`, then `q` to both sides. Each state stores text, ANSI output, normalized attribute cells and date-cell coordinates. The two complete replay trees are compared byte for byte.

Replay output is under [`tmp/tui-comparison/task56-calendar-20261216`](../../tmp/tui-comparison/task56-calendar-20261216/). The recorded palette is in each replay's `palette.json`; default text is palette slot 7 (`#E5E5E5`) on slot 0 (`#000000`).

## Scripted states and measurements

The date is initialized to 2026-06-15. Both sides report all three expected state markers:

| State | Input | Date | Ncurses selected glyphs | CtrlCore selected glyphs |
|---|---|---|---|---|
| 0 | initial | 2026-06-15 | `(10,6)`–`(11,6)` | `(6,6)`–`(7,6)` |
| 1 | PageDown | 2026-07-15 | `(20,6)`–`(21,6)` | `(11,6)`–`(12,6)` |
| 2 | Right | 2026-07-18 | `(35,6)`–`(36,6)` | `(19,6)`–`(20,6)` |

Coordinates are zero-based terminal cells. The table comes from the `CALENDAR_STATE` lines in each `stepN-attribute-report.txt`; each selected date glyph occupies two cells in these captures. At the selected cells, ncurses resolves reverse video to black on `#E5E5E5` with no bold. CtrlCore records white (`#FFFFFF`) on black with bold. The selected style is therefore visibly different as well as located at a different x-coordinate.

The ncurses grid is centered with a `June 2026`/`July 2026` heading, Monday-first weekday headings, and five-cell column spacing. CtrlCore's calendar includes a week-number column and compact day cells; it does not render the same month heading in the captured control. At the fixed control region `(0,0,54,18)`, the three states report:

- State 0: 233 active cells; 60 text matches, 173 text differences; 55 attribute matches, 178 attribute differences; 0 full-cell matches.
- State 1: 234 active cells; 59 text matches, 175 text differences; 56 attribute matches, 178 attribute differences; 0 full-cell matches.
- State 2: 234 active cells; 59 text matches, 175 text differences; 55 attribute matches, 179 attribute differences; 0 full-cell matches.

The matching status marker is outside the calendar region: 45 cells match in each state. It is counted separately from the calendar layout. The selected date values and state markers match in all three states; the cell layouts, weekday/week-number presentation and selected styling do not.

`replay-tree-comparison.txt` records 30 files per replay and `BYTE_IDENTICAL: yes`. Thus both complete paired runs reproduced the saved states and reports byte for byte. The CtrlCore calendar also displays the machine's current date (`Today: 12/16/2026` during these captures), so that incidental label can change on a later calendar-day run even though the scripted selected date is fixed.

## Interaction boundary

The ncurses case handles `KEY_NPAGE` and `KEY_RIGHT` to advance the month and selected day. `Calendar` does not provide equivalent keyboard navigation in its native key handler. To keep the scripted states aligned, the comparison probe installs a local key hook that calls the public `Calendar::SetDate` API for those two inputs. This is a harness adapter, not native keyboard parity. The probe does not alter CtrlCore sources or theme behavior.

## Source and artifacts

- [Gallery Calendar probe](../../patches/tui-comparison/TuiControlGallery/main.cpp)
- [ncurses drawn-grid probe](../../patches/tui-comparison/ncurses-calendar-case.c)
- [Paired replay harness](../../patches/tui-comparison/run-control-gallery.sh)
- [Coordinate and attribute comparator](../../patches/tui-comparison/compare-attrs.py)
- [Calendar public declaration](../../staged/uppsrc/Ctrl/Lib/DateTimeCtrl.h)
- [Calendar implementation](../../staged/uppsrc/Ctrl/Lib/DateTimeCtrl.cpp)
