# Ncurses demo_menus banner and list navigation

This bounded case follows ncurses 6.6 `src/test/demo_menus.c`. `build_menus()` creates the File and Select banner items; the Select menu begins with Lions, Tigers, Bears, and more. `menu_virtualize()` maps Right to `REQ_RIGHT_ITEM` and Down to `REQ_NEXT_ITEM`. The case captures the initial File menu, switches to Select, then selects Tigers.

## Reproduction

From the BazaarCore root, run two independent 80x25 paired replays:

```sh
TUI_TEST_CASE=banner-menu patches/tui-comparison/run-smoke.sh task41-banner-a-verified
TUI_TEST_CASE=banner-menu patches/tui-comparison/run-smoke.sh task41-banner-b-verified
diff -qr tmp/tui-comparison/task41-banner-a-verified tmp/tui-comparison/task41-banner-b-verified
```

The scripted input is Right, Down, q. The first three keys are state-gated; the capture contains step0 File/Exit, step1 Select/Lions, and step2 Select/Tigers. Each state includes text, ANSI, CtrlCore attribute cells, palette snapshot, and a per-coordinate attribute report. The probe writes explicit state markers and samples the File and Select banner coordinates plus the selected item origin.

## Results

The verified replay trees were byte-identical (`diff -qr` returned no differences). Each state has identical text and normalized attributes:

| State | Compared cells | Text differences | Attribute differences |
|---|---:|---:|---:|
| File / Exit | 99 | 0 | 0 |
| Select / Lions | 146 | 0 | 0 |
| Select / Tigers | 147 | 0 | 0 |

Both probes reported the expected active banner item and list item. At step0 the File marker and Exit origin `(8,5)` are green (`#00CD00`); at step1 Select and Lions `(8,5)` are green; at step2 Select and Tigers `(8,6)` are green. Inactive banner labels use cyan (`#00CDCD`). All compared cells match at each coordinate.

The ncurses comparison probe uses a minimal hand-drawn view and applies the demo's explicit Right/Down request mapping; CtrlCore draws the same bounded view. This isolates those input transitions and their captures. It does not launch the complete demo_menus program or cover leftward navigation, banner wraparound, mouse input, menu scrolling, or Enter callbacks.

Artifacts are under `tmp/tui-comparison/task41-banner-a-verified/` and `task41-banner-b-verified/`, including `step0` through `step2` text/ANSI/attribute captures and per-coordinate reports. An earlier identical replay pair remains under `task41-banner-a-final/` and `task41-banner-b-final/`.
