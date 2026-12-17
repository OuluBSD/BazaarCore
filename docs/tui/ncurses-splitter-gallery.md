# Ncurses and CtrlCore Splitter gallery comparison

Task52's bounded Splitter case is complete. It uses the opt-in `TUI_CONTROL_CASE=splitter` in the `TuiControlGallery` package and a hand-drawn ncurses comparison probe. It covers a basic two-pane state, an advanced nested placeholder/widget state, a cell-centered drag, and an 80x25 to 100x30 resize.

## Run and repeat

With the task-owned Xvfb `:107` available:

```sh
TUI_CONTROL_CASE=splitter DISPLAY=:107 patches/tui-comparison/run-control-gallery.sh task52-splitter-verified-20261216
```

The harness builds both probes, starts a private tmux server, uses a fixed palette, records step0 through step3 text/ANSI/attrs and per-cell reports, then compares the two complete replay trees. It performs the same physical drag in each pane, followed by `tmux resize-window -x 100 -y 30`; it waits for both pane geometry and PTY `stty` to report 100x30 / 30 100 before step3 capture. The verified run completed two replay trees with 42 files each; an unfiltered recursive comparison reports `BYTE_IDENTICAL: yes`.

Raw pane-output traces (`*.pane-stream.raw`) are diagnostic-only: they are kept under `tmp/tui-comparison/task52-splitter-verified-20261216/mode-traces/`, outside both replay artifact trees, and are not part of the required deterministic replay outputs. The normalized mode list is `mouse-mode-trace-summary.txt`. Each replay tree contains exactly 42 files, contains no raw stream, and is byte-identical to the other (`replay-tree-comparison.txt`; also verified with `diff -qr` without exclusions).

`:107` was confirmed free before starting the task-owned Xvfb, and the task stopped only that Xvfb afterward. Displays `:91`, `:99`, `:0`, and `:10` were not touched.

## Mouse setup and probe-only divider width

The default CtrlCore `Splitter::StyleDefault().width` is 4 px. TUI mouse positions arrive at 8x16 px cell centers. At the initial split x=320 px, the default 4 px bar spans [318,322); adjacent cell centers x=316 and x=324 both miss it. The original delivery diagnostic confirmed xterm/tmux delivered the click to the right pane at x=324 rather than the Splitter.

The gallery instance therefore holds a persistent local `Splitter::Style` with a 16 px divider width (two TUI cells). This creates a cell-addressable hit target for this probe while preserving the default style colors. No CtrlCore or theme source changed. The width is deliberately local to this comparison and does not claim that the native 4 px hit target is reachable from cell-only mouse coordinates.

The ncurses `mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION)` output on this `xterm-256color` run enabled press reporting (`1006;1000`) but did not request button-drag tracking. The ncurses probe explicitly enables xterm mode `1002` for the duration of this drag. The captured tmux pane traces show this request in both replays; CtrlCore requests `1000`, `1002`, `1003`, and `1006`.

The xdotool drag is client pixels `(366,166)` to `(456,166)`, calibrated to pane cells `(40,10)` to `(50,10)`. Ncurses reports `BUTTON1_PRESSED`, `BUTTON1_MOVED`, and `BUTTON1_RELEASED`. CtrlCore reports `LeftDown` at `(40,10)`, `MOUSEMOVE` at `(50,10)` with `WhenAction split_cell=50`, and `LeftUp` at `(50,10)`.

## Replay verification

Both replay trees contain the same four expected side-specific state markers:

| State | Screen | Ncurses split | CtrlCore split | Resize verification |
|---|---:|---:|---:|---|
| step0 basic | 80x25 | 40 | 40 | — |
| step1 advanced | 80x25 | 40 | 40 | — |
| step2 drag finished | 80x25 | 50 | 50 | — |
| step3 resized | 100x30 | 63 | 63 | Both panes 100x30; both PTYs `30 100` |

The resize split is 63 because the divider was dragged to the center of cell 50 in an 80-column screen, then the same ratio was reflowed at 100 columns. The captured step3 markers, root geometry, mouse reports, resize reports, ANSI, text, attrs, and per-cell reports are identical between replay-1 and replay-2.

## Measured text and attribute differences

The comparison reports all cells in the direct control region and separately totals the harness/status cells outside it. Counts below are matches/differences, not a parity target.

| State | Direct region cells | Direct text | Direct attrs | Direct full cells | Outside text | Outside attrs |
|---|---:|---:|---:|---:|---:|---:|
| step0 | 1680 | 1297 / 383 | 0 / 1680 | 0 / 1680 | 140 / 180 | 140 / 180 |
| step1 | 1680 | 947 / 733 | 26 / 1654 | 3 / 1677 | 180 / 140 | 204 / 116 |
| step2 | 1680 | 1067 / 613 | 26 / 1654 | 3 / 1677 | 166 / 154 | 208 / 112 |
| step3 | 2600 | 1762 / 838 | 26 / 2574 | 3 / 2597 | 182 / 218 | 210 / 190 |

Full-screen totals, including the direct region and outside cells, are in each replay's `attribute-summary.txt`. Every coordinate and parsed ncurses/CtrlCore cell tuple is in `stepN-attribute-report.txt`; marker, sample, geometry, mouse, and resize summaries are in `gallery-coordinate-report.txt`.

Representative sample positions and RGB attributes:

- Basic `L-PLACEHOLDER`: ncurses `(3,2)`, `#E5E5E5` on black; CtrlCore `(1,1)`, `#E5E5E5` on `#181818`.
- Basic `R-PLACEHOLDER`: ncurses `(43,2)`, `#E5E5E5` on black; CtrlCore `(42,1)`, `#E5E5E5` on `#202020`.
- Advanced `NEST-TOP`: ncurses `(44,2)`, `#E5E5E5` on black; CtrlCore `(42,1)`, `#E5E5E5` on `#303030`.
- Advanced `WIDGET: EditString`: ncurses `(43,12)`, `#E5E5E5` on black; CtrlCore `(42,11)`, white on `#202020`.
- Advanced `Button`: ncurses `(43,14)`, `#E5E5E5` on black; CtrlCore `(72,19)`, white on `#343434`.

The sampled cells have no bold or underline. The ncurses probe uses a uniform white-on-black pair, while the actual CtrlCore controls retain their distinct backgrounds and Button/Label colors; this is a measured probe/layout difference, not a general skin adjustment.

## Geometry and equivalence limits

The root pane cell geometry agrees at the initial split and after resize. During the 80-column drag, ncurses reports integer boundaries `L=0..49`, `R=51..80`; CtrlCore retains the pixel-derived fractional positions `L width=49.37`, `R x=51.37 width=28.62`, although both visible split markers are cell 50. At 100 columns both root panes project to the same cell bounds: left width 62, right x=64 and width 36.

The nested ncurses renderer uses integer rows. At 80x25 it reports upper/lower child rows `0..10` and `11..21`; CtrlCore's pixel layout divides them at y=10.75, so its children are 10.25 cells high. At 100x30 ncurses reports top height 13 and lower y=14/height 12; CtrlCore reports top height 12.75 and lower y=13.25/height 12.75. `NEST_TOP_VIEW` is a local CtrlCore view rectangle after the frame; the ncurses report is a manually calculated screen-space inner rectangle, so those values have different origins by design.

Sample label coordinates also differ: placeholder text is generally 1–2 columns and one row earlier in CtrlCore; the Button is placed at the lower right by the U++ `RightPos`/`BottomPos` layout, while the ncurses probe places its label near the nested pane's left edge. The state/input/resize behavior is paired, but the manually drawn ncurses child layout is only the nearest primitive comparison, not a pixel-for-pixel implementation of U++ frames and controls.

Task52 does not change general CtrlCore rendering, the shared skin, or Xform3D. No commit or push was made.
