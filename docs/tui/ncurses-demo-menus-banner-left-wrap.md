# Ncurses demo_menus banner left-wrap

This case follows the left boundary in ncurses 6.6 `src/test/demo_menus.c` `perform_menus()`: when `REQ_LEFT_ITEM` is denied at the first banner item, the demo sends `REQ_LAST_ITEM`. The case starts at File/Exit, sends Left to wrap to Select/Lions, and sends Left again to return to File/Exit.

## Reproduction

Run the two fixed 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-wrap-left patches/tui-comparison/run-smoke.sh task44-banner-wrap-left-a
TUI_TEST_CASE=banner-wrap-left patches/tui-comparison/run-smoke.sh task44-banner-wrap-left-b
diff -qr tmp/tui-comparison/task44-banner-wrap-left-a tmp/tui-comparison/task44-banner-wrap-left-b
```

The scripted input is Left, Left, q. Captures are state-gated and include text, ANSI, CtrlCore attribute cells, palette snapshot, and per-coordinate reports. Samples are the File and Select banner origins and the selected menu item origin.

## Results

Both TuiTest01 builds succeeded, and the complete replay artifact trees were byte-identical. All cells match in text and normalized attributes:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | File / Exit | 99 | 0 | 0 |
| 1 | Select / Lions after left-wrap | 146 | 0 | 0 |
| 2 | File / Exit | 99 | 0 | 0 |

The active-banner markers match at each step. File and Exit are green (`#00CD00`) at `(8,2)` and `(8,5)` before and after the wrap; Select and Lions are green at `(16,2)` and `(8,5)` in the intermediate state. No text or attribute differences remain.

The ncurses probe models the demo's explicit left-boundary request path with a minimal hand-drawn view; it does not launch the complete demo_menus executable. Artifacts are under `tmp/tui-comparison/task44-banner-wrap-left-a/` and `task44-banner-wrap-left-b/`.
