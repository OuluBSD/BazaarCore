# Ncurses demo_menus first-item Up boundary

This case uses the Select-menu path in ncurses 6.6 `src/test/demo_menus.c`. `menu_virtualize()` maps Up to `REQ_PREV_ITEM`; Lions is the first Select item. The sequence enters Select, sends Up at Lions, and captures that the current item remains Lions.

## Reproduction

Run the two fixed 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-up-boundary patches/tui-comparison/run-smoke.sh task48-banner-up-a
TUI_TEST_CASE=banner-up-boundary patches/tui-comparison/run-smoke.sh task48-banner-up-b
diff -qr tmp/tui-comparison/task48-banner-up-a tmp/tui-comparison/task48-banner-up-b
```

The sequence is Right, Up, q. Three state-gated captures include text, ANSI, CtrlCore attributes, palette and per-coordinate reports. The last two states deliberately have the same active item, so the no-movement result is visible in both the marker and selection-cell coordinates.

## Results

Both builds succeeded and complete replay trees were byte-identical. All states have identical text and normalized attributes:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | File / Exit | 99 | 0 | 0 |
| 1 | Select / Lions | 146 | 0 | 0 |
| 2 | Select / Lions after Up | 146 | 0 | 0 |

The last Up leaves Lions selected at `(8,5)` and Select active at `(16,2)`; the state marker agrees in ncurses and CtrlCore. No compared text or attribute differences remain.

The ncurses comparison probe models the documented key-to-request path with a minimal hand-drawn view; it does not launch full demo_menus or call the installed menu library. Artifacts are under `tmp/tui-comparison/task48-banner-up-a/` and `task48-banner-up-b/`.
