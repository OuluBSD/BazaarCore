# TuiFontSysGate

Probe for the `CUSTOM_FONTSYS` synthetic 8x16 monospace font system
(`uppsrc/CtrlCore/TuiFontSys.h/.cpp`, CtrlCoreTUI 03/01). Checks the gate's own
condition -- `GetTextSize()` is cell-exact for `StdFont()` -- plus the width
agreement with phase 02's `TerminalCore::GetCharWidth()` and the three-bucket
font classification.

Unlike `TuiTerminalGate`/`TuiScreenGate`, this never calls
`TheTuiTerminal().Start()`: nothing here touches raw mode or the alternate
screen, so it runs and prints like an ordinary console program -- no
`TuiConPty` needed to read the result.

## What it checks

- `TuiCellSize()` is 8x16 by default.
- `GetTextSize("Hello", StdFont())` == 40x16, and a 50-character string ==
  400x16 -- `fixedpitch` really did turn `GetTextSize` into a multiplication.
- A 4-character CJK string == 64x16 -- `TuiFontSys`'s glyph widths agree with
  `TerminalCore::GetCharWidth()` (the same table phase 02's `VTCell::GetWidth()`
  uses), so a wide character measures as 2 cells here and occupies 2 cells in
  `TuiScreen`.
- `ClassifyTuiFont`: `StdFont()` is `TUI_FONT_CELL_TEXT`; a named face
  (`Arial(9)`) and a right-face-wrong-height font (`StdFont().Height(24)`) are
  both `TUI_FONT_ERROR` under the strict default.
- A hand-written `.lay` (`test.lay`, 160x80 -- 20x5 cells at the default size)
  reports a `GetLayoutSize()` that matches `Ctrl::LayoutZoom(160,80)` computed
  directly -- i.e. the zoom machinery is well-defined and deterministic with
  this font system. It is *not* pixel-identical to 160x80: `Ctrl::LayoutZoom`
  scales by `Csize/Dsize`, where `Dsize` is a fixed legacy reference (99,13)
  unrelated to the chosen cell size, so `.lay` widget rects do not land on
  exact cell boundaries from font metrics alone (this is true on every
  backend, not new to TUI -- see the phase 03/01 plan doc's Status section).

Exits 0 and prints `ALL CHECKS PASSED` when every check holds, 1 and
`SOME CHECKS FAILED` otherwise; each check also prints its own OK/FAIL line.
