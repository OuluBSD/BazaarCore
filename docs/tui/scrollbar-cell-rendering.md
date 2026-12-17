# TUI ScrollBar cell rendering

Task63 compares the existing `ScrollBar` arithmetic with pinned upstream U++ revision `d9b637caac354abd19bdc089b5712fd70dc950f3`. The upstream control computes thumb bounds in pixels using `ffloor` and `fceil`; the TUI previously painted those fractional cell bounds as whole cells. The TUI scrollbar style also replaced the arrow image styles with ordinary button styles, so the registered arrow icons were not drawn.

The TUI path now computes thumb size and position in whole terminal cells from the page and total; mouse hit testing uses the same quantized rectangle and dragging maps the available cell travel back to the logical range. Vertical button cells draw `^` and `v`, and horizontal button cells draw `<` and `>`. The graphical backend retains its upstream calculations.

## Reproduction

Build `TuiScrollBarProbe` with the TUI configuration from `staged/upptst`, then run `patches/tui-comparison/run-scrollbar-probe.py`. It drives a private 80×25 tmux server, saves text and ANSI captures under `tmp/tui-comparison/task63/replays`, checks two replay trees byte for byte, and asserts glyphs, thumb cells and an SGR mouse drag. The probe source is `patches/tui-comparison/TuiScrollBarProbe`.

## Measured result

For a 12-cell vertical bar, arrows are at rows 3 and 14, with a 10-cell track. With page 4 / total 10, the top, middle and bottom thumb spans are rows 4–7, 7–10 and 10–13: always four cells. With page 100 / total 1000, the spans are rows 4, 9 and 13: always one cell. A scripted drag moves the first thumb to rows 10–13 and reports logical position 6. Horizontal bars also show one-cell arrow buttons and four-cell thumbs at left, middle and right. Both replay trees contain the same four text/ANSI files and compare byte-identically.

Patch verification passed against the pinned upstream tree. During patch preparation a temporary zero-context diff failed at the first insertion hunk when checked with default `git apply`; `git apply --unidiff-zero` accepted that diff. The final patch uses ordinary context and passes the project's pinned check. No upstream source or unrelated patch content was replaced.
