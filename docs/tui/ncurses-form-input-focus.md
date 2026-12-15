# Ncurses / CtrlCore form input and field focus comparison

Task 37 adds an opt-in paired case based on the first editable fields in ncurses 6.6 `src/test/demo_forms.c` and the `REQ_NEXT_FIELD` / `REQ_PREV_FIELD` key handling in `src/test/edit_field.c`:

```sh
TUI_TEST_CASE=form-input patches/tui-comparison/run-smoke.sh <run-id>
```

Both probes run in private 80x25 tmux panes. The case starts with Last Name active and sends `Ada`, Ctrl-N, `Lovelace`, Ctrl-P, then Ctrl-Q. It captures the initial screen and each state after typing or changing fields. Ctrl-Q is sent after the four post-action captures to exercise the quit/validation path; it is recorded in `exit.txt`.

The comparison probe draws the first page's Last Name and First Name fields, with the related labels, Comments label and Forms Entry Test heading at the source-derived positions. A visible `|` marks the active caret. A `FORM` status line includes both field values, active-field name and caret coordinate, allowing the harness to wait for each specific response before saving text, ANSI and attribute dumps. This is a deliberately bounded comparison path, not a full reproduction of the ncurses forms library.

| Capture | Action just completed | Last Name | First Name | Active field | Caret `(x,y)` | Compared cells | Text diffs | Attribute diffs |
| --- | --- | --- | --- | --- | ---: | ---: | ---: | ---: |
| step0 | Initial | empty | empty | Last Name | (2,4) | 221 | 0 | 0 |
| step1 | Type `Ada` | Ada | empty | Last Name | (5,4) | 224 | 0 | 0 |
| step2 | Ctrl-N | Ada | empty | First Name | (22,4) | 226 | 0 | 0 |
| step3 | Type `Lovelace` | Ada | Lovelace | First Name | (30,4) | 234 | 0 | 0 |
| step4 | Ctrl-P | Ada | Lovelace | Last Name | (5,4) | 232 | 0 | 0 |

Across all captures, every compared text cell and normalized attribute matched. The `|` caret is #E5E5E5 on black with bold off at the listed coordinate in each implementation. Field values, active-field markers, and caret locations agree at every step. Ctrl-Q then exits both probes.

Replays `task37-form-final-a` and `task37-form-final-b` were byte-identical across their complete output directories (`diff -qr` reported no differences), including text/ANSI/attrs, palette and form metadata, input/exit records, coordinate reports, and built probe binaries. The per-cell reports are `step0-attribute-report.txt` through `step4-attribute-report.txt` in each run directory under `tmp/tui-comparison/`.

The CtrlCore probe handles the TUI's named shortcut constants `K_CTRL_N`, `K_CTRL_P`, and `K_CTRL_Q`. Matching only `K_CTRL | 'N'` did not recognize Ctrl-N because the TUI key decoder dispatches `K_N | K_CTRL`; the probe was corrected without changing CtrlCore. The form sequence is now covered by deterministic state-marker waits, stable ANSI captures, and matching CtrlCore dump markers.

No wide-character, mouse, resize, popup/subwindow, skin, or general CtrlCore behavior was included or changed. No CtrlCore/Xform3D source edits were made.
