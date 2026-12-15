# Ncurses / CtrlCore drawing and boundary comparisons

The existing paired smoke probes support an opt-in corner-cell case. Run it from the BazaarCore checkout with:

```sh
TUI_TEST_CASE=corners patches/tui-comparison/run-smoke.sh <run-id>
```

Without `TUI_TEST_CASE=corners`, `run-smoke.sh` continues to run the original dots smoke. The corner case uses the same ncurses probe, staged `TuiTest01`, 80x25 tmux dimensions, palette setup, scripted `Space`, then `q`, and screen/attribute capture as that smoke.

It draws four distinct markers at the outermost cells:

- `A` at `(0,0)` and `B` at `(79,0)`;
- `C` at `(0,24)` and `D` at `(79,24)`.

The header is on row 2 and the changing step line is on row 3, leaving the marker cells unobstructed. ANSI colors normalize using the run's `palette.json`; CtrlCore attributes come from its `.attrs` snapshots.

## First milestone result: four corners

Replays `boundary-corners-a` and `boundary-corners-b` produced byte-identical palette files, ncurses and CtrlCore step 0/1 text and ANSI captures, CtrlCore step 0/1 attribute dumps, and coordinate reports.

Both steps report **220 matching text cells and 0 differing cells**. Each corner marker appears at the expected coordinate on both sides. The marker attributes match as #00CDCD foreground on #000000; the title and step line also match. The full coordinate reports are under `tmp/tui-comparison/<run-id>/step0-attribute-report.txt` and `step1-attribute-report.txt`.

This completes only the corner-cell scenario. Line/box glyphs, clipping, scrolling, and resize have not been tested in this milestone.

## Second milestone result: line/box glyphs and clear/redraw

This case follows `introTest` in ncurses 6.6 `src/test/testcurs.c`: draw horizontal and vertical ACS lines, clear the screen, then draw a box. The existing probes expose it as `TUI_TEST_CASE=linebox`:

```sh
TUI_TEST_CASE=linebox patches/tui-comparison/run-smoke.sh <run-id>
```

At step 0 the probes draw a cyan horizontal/vertical cross. `Space` advances to step 1, which erases the prior cross and redraws a centered 60x13 box plus `box after clear`; `q` exits. The run stays at 80x25 and captures the same step0/step1 text, ANSI and CtrlCore attrs as the dots smoke.

Ncurses sends DEC Special Graphics in SO/SI charset mode. Its raw tmux text capture therefore contains `q`/`x` for horizontal/vertical lines and `l`/`k`/`m`/`j` for box corners. `compare-attrs.py` now decodes those bytes from the ANSI capture to their visible Unicode glyphs before comparing against CtrlCore. The saved raw text/ANSI captures are unchanged.

Two replays, `linebox-testcurs-a` and `linebox-testcurs-b`, were byte-identical across both sides' step0/step1 text and ANSI captures, the palette, CtrlCore attrs, and coordinate reports.

- Step 0: 483 compared cells; all text and attributes match. The crossing cell `(40,12)` is vertical because the vertical stroke is drawn after the horizontal stroke in both probes.
- Step 1: 974 compared cells; all text/glyphs match after ACS decoding. Attributes match at 945 cells and differ at 29, all on row 9 or at x=40. Background is black and bold is off in these differences:
  - `(20..34,9)`: the `box after clear` label is #E5E5E5 in ncurses (palette slot 7) and #FFFFFF in CtrlCore.
  - `(35..40,9)` and `(40,7..8)`, `(40,10..11)`, `(40,13..16)`: ncurses blanks have #E5E5E5 foreground; CtrlCore blanks have default foreground.

No CtrlCore or general theme adjustment was made. Full per-coordinate values are in `tmp/tui-comparison/<run-id>/step0-attribute-report.txt` and `step1-attribute-report.txt`. No scrolling, clipping, or resize scenario was run.

## Third milestone result: one-row scroll

This case is derived from ncurses 6.6 `testcurs.c`'s `scrollTest` (`scrollok` followed by `scroll`) and the one-row forward operation described in `view.c`. It is available through the existing probes and harness:

```sh
TUI_TEST_CASE=scroll patches/tui-comparison/run-smoke.sh <run-id>
```

The viewport is 8 rows by 40 columns at `(20,8)`. Step 0 shows `row 00` through `row 07`. The single scripted `Space` performs exactly one upward scroll and appends `row 08`; step 1 shows `row 01` through `row 08`. The script then sends `q`. No clipping, resize, box, or skin behavior is included.

Replays `scroll-one-row-a` and `scroll-one-row-b` were byte-identical across palette, both sides' step0/step1 text and ANSI captures, CtrlCore attrs, and coordinate reports. At both steps, all **387 compared cells** matched in text and attributes: zero text differences and zero attribute differences. The captures confirm the viewport moved exactly one row on both sides.

Full outputs are under `tmp/tui-comparison/<run-id>/`.

## Fourth milestone result: fixed-viewport clipping

This case follows ncurses 6.6 `src/test/clip_printw.c`: formatted output is written through a derived window that ends at a fixed clipping boundary. The paired probes expose it through:

```sh
TUI_TEST_CASE=clip patches/tui-comparison/run-smoke.sh <run-id>
```

Both probes run in an 80x25 tmux pane. The fixed viewport is 20 columns by 8 rows at screen origin `(20,8)`. Each draws `ABCDEFGHIJKL` at screen coordinate `(35,11)`, so the 12 requested cells cross the viewport's right edge at x=40. `Space` erases and redraws the same content for step 1; `q` exits. This case does not combine scrolling, resize, box drawing, or skin changes.

`compare-attrs.py` records each requested cell and its expected visible/clipped classification in the step coordinate reports. `ncurses/clip-attempts.txt` records the ncurses `vw_printw` return status. It is `ERR` on both steps because the formatted string extends past the derived window; the rendered prefix is still retained and refreshed.

Replays `clip-printw-a` and `clip-printw-b` were byte-identical across palette, viewport metadata, ncurses attempt reports, both sides' step0/step1 text and ANSI captures, CtrlCore attrs, and coordinate reports. At both steps, all **99 captured cells** match in text and normalized attributes (0 text differences, 0 attribute differences). The visible prefix `A`–`E` matches at `(35..39,11)`; requested `F`–`L` at `(40..46,11)` is absent from both captures and reported clipped. No general CtrlCore rendering changes were made.

Full dumps and per-coordinate reports are under `tmp/tui-comparison/clip-printw-a/` and `tmp/tui-comparison/clip-printw-b/`.

## Fifth milestone result: terminal resize

This opt-in case exercises only a terminal size change:

```sh
TUI_TEST_CASE=resize patches/tui-comparison/run-smoke.sh <run-id>
```

Both private tmux sessions start at 80x25 and capture step 0. The harness then runs `resize-window -x 90 -y 30` separately for the ncurses and CtrlCore sessions. It checks tmux pane geometry and queries each live pane PTY with `stty -F <pane-tty> size` before proceeding. Both checks read 90x30 and `30 90`. The ncurses probe waits for `KEY_RESIZE`; both probes draw `resize: 90x30` at row 26 only after their resize path has redrawn, and the harness waits for this marker plus two identical consecutive ANSI captures. It also waits for the CtrlCore periodic text dump to contain the marker before attribute matching. No Xvfb or CtrlCore source change is involved.

Replays `resize-final-a` and `resize-final-b` completed successfully. The complete output directories compare byte-for-byte identical (`diff -qr` reports no differences), including binaries, palette and case metadata, initial/post-resize pane and PTY verification, step0/step1 text and ANSI captures, CtrlCore attrs, and coordinate reports.

- Step 0, at 80x25: **60 compared cells**, all text and normalized attributes match; 0 differences.
- Step 1, at 90x30: **73 compared cells**, all text and normalized attributes match; 0 differences. The `resize: 90x30` marker at row 26 is present on both sides. No text or attribute exceptions remain.

The recorded dimension checks are in `ncurses/resize-verification.txt` and `ctrlcore/resize-verification.txt` for each replay. Full captures and per-coordinate reports are under `tmp/tui-comparison/resize-final-a/` and `tmp/tui-comparison/resize-final-b/`.
