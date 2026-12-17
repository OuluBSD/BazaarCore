# Ncurses-style CtrlCore TUI skin

`UPP_TUI_THEME=ncurses` selects the `TUI Ncurses` Chameleon skin for CtrlCore's terminal backend. It is an opt-in global role mapping intended to match common ncurses control states against the active terminal's ANSI 16-color palette. It does not impose application-local ncurses color pairs on every control.

The skin uses palette index 0 (black) for the paper/background, index 7 for normal text, and index 8 for disabled/shadow roles. The paired probe uses ncurses color pairs with explicit colors: normal buttons are index 7 on index 8, focused buttons are index 0 on index 7, and underline marks focus. The selected button has the focused colors without underline. Palette RGB values are captured from tmux `pane-colours[]` into each run's `palette.json`; this run used index 0 `#000000`, 7 `#e5e5e5`, and 8 `#7f7f7f`.

## Reproduction

From the BazaarCore root, run:

```sh
TUI_TEST_CASE=ncurses-skin patches/tui-comparison/run-smoke.sh <run-name>
```

The harness builds the staged `TuiTest01` and ncurses comparison probe, runs them at 80x25, and sends `Tab`, `Tab`, `q`. It captures steps 0–2 (initial, after first Tab, after second Tab), including text, ANSI, CtrlCore attribute, coordinate-difference reports, skin-state markers, and the active palette. Set `UPP_TUI_THEME=ncurses` for a standalone CtrlCore run; the harness sets it for the paired CtrlCore process.

## Result

The two deterministic runs `task24-skin-a` and `task24-skin-b` produced byte-identical artifact trees. At 80x25, the compared occupied cells were:

| Step | State | Text matches | Attribute matches | Full-cell differences |
|---|---|---:|---:|---:|
| 0 | Normal focused | 271/271 | 271/271 | 0 |
| 1 | Selected focused | 273/273 | 273/273 | 0 |
| 2 | Focused focused | 272/272 | 272/272 | 0 |

The normal, selected, and focused state markers agreed between probes at each capture. No text or normalized attribute differences remained in these three button states.

Artifacts are under `tmp/tui-comparison/task24-skin-a/` and `task24-skin-b/`, including per-step `*.txt`, `*.ansi`, `*.attrs` where available, `step*-attribute-report.txt`, `palette.json`, and `skin-case.json`.

## Scope and limitation

This verifies only a bounded set of Chameleon-backed button states and common skin roles. Ncurses color pairs are normally local to a demo/window, so forms, subwindows, and app-specific palettes need explicit per-case rendering; they cannot be represented faithfully by one global theme. The comparison normalizes ANSI palette indices using the recorded tmux palette. CtrlCore's `.attrs` dump currently does not preserve `Color::Special` palette indices, so the skin case compares the CtrlCore ANSI stream for palette identity while retaining `.attrs` as a capture artifact.
