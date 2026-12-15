# Ncurses / CtrlCore color and text-attribute comparison

Run from the BazaarCore checkout:

```sh
patches/tui-comparison/run-colors.sh <run-id>
```

The script builds the ncurses probe and staged `TuiTest02`, starts private 80x25 tmux sessions, captures both screen buffers plus the CtrlCore `.attrs` snapshot, and sends `q` to each probe. Ncurses uses extended color pairs after `start_color()` and `use_default_colors()`. The harness sets and reads back the same 16 tmux ANSI palette entries used by the smoke comparison. SGR default foreground/background remain symbolic defaults in the comparison; palette-indexed SGR colors resolve to RGB using the saved mapping.

The fixed sample rows cover:

- normal and bold #E5E5E5 foreground on #000000;
- #00CDCD foreground on #0000EE background;
- default foreground on explicit black;
- #E5E5E5 foreground on default background;
- default foreground and background together.

`compare-color-attrs.py` writes `color-attribute-report.txt` with a per-coordinate text result and normalized `(fg RGB/default, bg RGB/default, bold)` values. Run twice with distinct ids and compare `palette.json`, each side's `step0.ansi`/`step0.txt`, `ctrlcore/step0.attrs`, and `color-attribute-report.txt` to verify replay determinism.

## Current replay result

Runs `color-replay-a` and `color-replay-b` at 80x25 with `q` input produced byte-identical palette mappings, screen captures, CtrlCore attribute dumps, and coordinate reports. The active palette was slots 0 `#000000`, 4 `#0000EE`, 6 `#00CDCD`, and 7 `#E5E5E5` (the complete map is in each run's `palette.json`).

The comparison reports 209 shared test coordinates. All 209 normalized attribute tuples match, including normal versus bold and both default-color combinations. Text matches at 149 coordinates and differs at 60 coordinates, all on the default-foreground sample row (y=5) and default-foreground/default-background row (y=7): ncurses displays those labels while the CtrlCore probe's corresponding cells remain blank. No color/attribute mismatch was observed. This is recorded as a rendering limitation in the comparison result; this task makes no CtrlCore core/UI change.

Outputs are Git-ignored under `tmp/tui-comparison/<run-id>/`. The probe source of record is under `patches/tui-comparison/`; its staged U++ package is `staged/upptst/TuiTest02/`.
