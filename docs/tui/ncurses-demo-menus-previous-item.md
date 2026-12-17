# Ncurses demo_menus previous-item navigation

This case follows ncurses 6.6 `src/test/demo_menus.c`: `menu_virtualize()` maps Down to `REQ_NEXT_ITEM` and Up to `REQ_PREV_ITEM`. It enters the Select menu, moves from Lions to Tigers, then moves back to Lions.

## Reproduction

Run the two fixed 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-previous patches/tui-comparison/run-smoke.sh task47-banner-previous-verified-a
TUI_TEST_CASE=banner-previous patches/tui-comparison/run-smoke.sh task47-banner-previous-verified-b
diff -qr tmp/tui-comparison/task47-banner-previous-verified-a tmp/tui-comparison/task47-banner-previous-verified-b
```

The sequence is Right, Down, Up, q. Each state is captured after its marker appears and includes text, ANSI, CtrlCore attribute cells, palette, and a per-coordinate report. The report checks both banner items and the current list item origin.

## Results

Both builds succeeded and the verified complete replay trees were byte-identical. All states have zero text and normalized attribute differences:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | File / Exit | 99 | 0 | 0 |
| 1 | Select / Lions | 146 | 0 | 0 |
| 2 | Select / Tigers | 147 | 0 | 0 |
| 3 | Select / Lions after Up | 146 | 0 | 0 |

The active banner stays Select during item movement. The selection origin moves from `(8,5)` to `(8,6)` and back to `(8,5)` with matching green (`#00CD00`) cells; both banner coordinates also match at every capture.

The ncurses probe models the documented Up/Down request path using a minimal hand-drawn view; it does not launch full demo_menus or call the installed menu library. Verified artifacts are under `tmp/tui-comparison/task47-banner-previous-verified-a/` and `task47-banner-previous-verified-b/`; the initial replay pair remains under `task47-banner-previous-a/` and `task47-banner-previous-b/`.
