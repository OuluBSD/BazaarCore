# Ncurses / CtrlCore keyboard navigation comparison

Task 36 adds a bounded menu-selection case to the existing paired harness:

```sh
TUI_TEST_CASE=menu-nav patches/tui-comparison/run-smoke.sh <run-id>
```

The probe follows ncurses 6.6 `src/test/testcurs.c`: its `command[]` entries, `display_menu()` layout, `A_REVERSE` selected row and main-loop `KEY_DOWN` / `KEY_UP` handling. The source conditionally includes `Pad Test` when `HAVE_NEWPAD` is available; this case uses the corresponding five-item menu. It does not activate a menu item.

Both implementations run in private 80x25 tmux panes. The input is `Down`, `Down`, `Up`, then `q`. Captures are taken at the initial selection and after each arrow key:

Each probe displays a `NAV step=N selected=...` status marker. The harness waits for the expected marker and two consecutive stable ANSI captures after every key; for CtrlCore it also waits until the periodic screen dump contains that same state marker before matching attributes. This avoids treating the previous selection as the response to a newly sent key.

| Capture | Selection | Row | Compared cells | Text differences | Attribute differences |
| --- | --- | ---: | ---: | ---: | ---: |
| step0 | General Test | 5 | 312 | 0 | 0 |
| step1 | Pad Test | 6 | 308 | 0 | 0 |
| step2 | Scroll Test | 7 | 311 | 0 | 0 |
| step3 | Pad Test | 6 | 308 | 0 | 0 |

For all four captures, selected text and highlight coordinates match. The selected row uses black foreground on #E5E5E5 background with bold off; ordinary menu text is #E5E5E5 on black. The ANSI normalizer uses `palette.json` slots 7 and 0 as the pane's default foreground and background for this menu case, and resolves `SGR 7` reverse video by swapping them. CtrlCore's `.` default cell colors are normalized with the same mapping. This makes the comparison include the inverse highlight without reporting default blank-cell encoding as a false difference.

Replays `task36-nav-final-a` and `task36-nav-final-b` compare byte-identically across their complete output directories (`diff -qr` reports no differences), including binaries, palette and menu metadata, all step0-step3 text/ANSI/attrs captures, input/exit records and per-coordinate reports. No differences remain. Full per-cell details are in each run's `step0-attribute-report.txt` through `step3-attribute-report.txt`; explicit selection coordinate and style summaries are included at the end of each report.

No Task 37 form input, mouse, resize, skin, or general CtrlCore behavior was included or changed. No CtrlCore/Xform3D source edits were made.
