# Ncurses / CtrlCore wide-character input comparison

This opt-in case follows the wide input path in ncurses 6.6 `src/test/form_driver_w.c`: `setlocale`, `get_wch`, and `form_driver_w(form, OK, wchar)` for printable input. It reduces the source's three fields to one empty 1x10 editable field, preserving the `A_UNDERLINE` field background and disabling `O_AUTOSKIP`. The scripted Backspace uses the form request `REQ_DEL_PREV`.

## Reproduction

From the BazaarCore root:

```sh
TUI_TEST_CASE=wide-input patches/tui-comparison/run-smoke.sh <run-id>
```

Both panes run at 80x25 under `LC_ALL=C.UTF-8` (`locale charmap` recorded as UTF-8). The harness sends each character in a separate tmux invocation: `A`, `é` (U+00E9), `界` (U+754C), Backspace (DEL byte), then `q`. It captures the initial field and every post-input state. The visible caret marker, state marker, and occupied-cell list make the one-cell and two-cell characters observable.

`compare-attrs.py` decodes UTF-8 code points and accounts for East Asian wide cells. The wide character occupies a leading cell and a continuation cell in both ANSI and CtrlCore attribute maps, so following coordinates are compared in terminal-cell space. Each step report contains all compared coordinates plus the expected field value, caret and occupied columns.

## Results

Replays `task38-wide-a` and `task38-wide-b` produced byte-identical complete artifact trees (`diff -qr` had no output). Both staged TuiTest01 builds succeeded. Text, normalized attributes, and complete cells match at all five states:

| Step | Field value | Caret cell | Occupied columns | Compared cells | Text / attribute differences |
|---|---|---|---|---:|---:|
| 0 | empty | (30,8) | none | 164 | 0 / 0 |
| 1 | `A` | (31,8) | 30 | 163 | 0 / 0 |
| 2 | `Aé` | (32,8) | 30–31 | 167 | 0 / 0 |
| 3 | `Aé界` | (34,8) | 30–33 | 175 | 0 / 0 |
| 4 | `Aé` after Backspace | (32,8) | 30–31 | 167 | 0 / 0 |

The `界` glyph occupies cells 32 and 33; the parser reports cell 32 as the glyph and cell 33 as its continuation. Field glyphs and underline attributes match, as do the visible caret and all state markers.

Artifacts are under `tmp/tui-comparison/task38-wide-a/` and `task38-wide-b/`: per-step text/ANSI/attrs, coordinate reports, palette snapshot, input metadata, and `locale.txt`.

## Scope

This verifies this fixed input sequence, a single-line field, and the tested UTF-8 locale. It does not cover combining marks, grapheme clusters, editing in the middle of a string, or locale-dependent ambiguous-width characters. No CtrlCore core/UI source changes were made.
