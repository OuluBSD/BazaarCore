# Ncurses demo_menus item pattern search

This case follows ncurses 6.6 `src/test/demo_menus.c`: `menu_virtualize()` maps navigation keys and passes ordinary characters through to `menu_driver()`. On the Select menu, entering `T` advances the current item from Lions to Tigers through menu pattern matching.

## Reproduction

Run the two fixed 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-pattern patches/tui-comparison/run-smoke.sh task45-banner-pattern-verified-a
TUI_TEST_CASE=banner-pattern patches/tui-comparison/run-smoke.sh task45-banner-pattern-verified-b
diff -qr tmp/tui-comparison/task45-banner-pattern-verified-a tmp/tui-comparison/task45-banner-pattern-verified-b
```

The sequence is Right, `T`, q. Captures contain File/Exit, Select/Lions, and Select/Tigers states with text, ANSI, CtrlCore attribute cells, palette, and per-coordinate reports. The reports check the banner labels and selected item origin.

## Results

Both builds succeeded and the two verified complete artifact trees were byte-identical. Every compared cell matched in text and normalized attributes:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | File / Exit | 99 | 0 | 0 |
| 1 | Select / Lions | 146 | 0 | 0 |
| 2 | Select / Tigers after `T` | 147 | 0 | 0 |

Both probes report the expected active banner and selected item at every state. The selected item starts at `(8,5)` for Lions and moves to `(8,6)` for Tigers. No visual or normalized attribute differences remain.

The ncurses comparison probe models the ordinary-character handoff to the menu pattern path with a minimal hand-drawn view; it does not launch full demo_menus or call the installed menu library. Verified artifacts are under `tmp/tui-comparison/task45-banner-pattern-verified-a/` and `task45-banner-pattern-verified-b/`; the initial replay pair remains under `task45-banner-pattern-a/` and `task45-banner-pattern-b/`.
