# Ncurses demo_menus banner wraparound

This case follows the boundary path in ncurses 6.6 `src/test/demo_menus.c` `perform_menus()`: when `REQ_RIGHT_ITEM` is denied at the last banner item, the demo sends `REQ_FIRST_ITEM`. It starts at File/Exit, moves Right to Select/Lions, and presses Right again to wrap back to File/Exit.

## Reproduction

Run the two fixed 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-wrap patches/tui-comparison/run-smoke.sh task43-banner-wrap-a
TUI_TEST_CASE=banner-wrap patches/tui-comparison/run-smoke.sh task43-banner-wrap-b
diff -qr tmp/tui-comparison/task43-banner-wrap-a tmp/tui-comparison/task43-banner-wrap-b
```

The scripted input is Right, Right, q. Captures are gated by state markers and contain each pane's text and ANSI stream, CtrlCore attribute cells, palette snapshot, and coordinate report. The report checks both banner labels at `(8,2)` and `(16,2)` plus the selected item origin.

## Results

Both staged TuiTest01 builds succeeded. The replay artifact trees were byte-identical. Text and normalized attributes match at every compared coordinate:

| Step | State | Compared cells | Text differences | Attribute differences |
|---|---|---:|---:|---:|
| 0 | File / Exit | 99 | 0 | 0 |
| 1 | Select / Lions | 146 | 0 | 0 |
| 2 | File / Exit after wrap | 99 | 0 | 0 |

The active-banner markers and coordinates match: File is marked at `(8,2)` with Exit at `(8,5)` before and after the wrap; Select is marked at `(16,2)` with Lions at `(8,5)` in the intermediate state. The selected style is green (`#00CD00`) and the inactive banner uses cyan (`#00CDCD`). No expected-layout or attribute differences remain.

As in the preceding case, the ncurses probe uses a minimal hand-drawn screen and applies the demo's explicit boundary request mapping; this isolates navigation and redraw state rather than launching the entire demo_menus executable. Artifacts are under `tmp/tui-comparison/task43-banner-wrap-a/` and `task43-banner-wrap-b/`.
