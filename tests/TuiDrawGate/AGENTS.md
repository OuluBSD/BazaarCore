# TuiDrawGate

Probe for `SystemDraw`/`TuiDraw.cpp` (CtrlCoreTUI 04/01), checking the gate's
own condition -- gate_text: "a Label's text appears in the right cells, with
the right colours, clipped correctly."

Unlike `TuiTerminalGate`/`TuiScreenGate`, this never touches
`TheTuiTerminal()`: gate_text is about `Ctrl::Paint` becoming cells, not about
terminal I/O (already covered by gate_raw/gate_flush), so `TheTuiScreen()` is
sized by hand (`SetSize(Size(40,10))`) and inspected directly. No console, no
`TuiConPty` needed -- it runs and prints its report anywhere.

`Ctrl::UpdateArea`/`UpdateArea0`/`CtrlPaint` (the real per-Ctrl paint dispatch
with automatic clip/offset bookkeeping) are private to `Ctrl`, and there is no
real window behind this backend to drive them until phase 05
(`TuiWnd.cpp`/`TuiTop.cpp` are still gate_flag stubs). So this probe drives
the one public entry point, `Ctrl::Paint(Draw&)`, directly, wrapping it in
`Begin()`/`Clipoff()`/`End()` calls itself -- exactly what `UpdateArea0` would
have done for one widget.

## What it checks

- A `Label` painted after a `DrawRect` background: the label's text lands
  somewhere in its cell row with the ink `SetInk()` asked for, and every cell
  the background rect covered has that `paper` -- `paper` is left alone by
  the text write, exactly as the plan's "text is transparent-background"
  design requires.
- Cells outside the established `Clipoff` rect are untouched
  (`VTCell::IsNullInstance()`).
- A **nested** `Clipoff`, narrower than the outer one and narrower than the
  label itself: the text is truncated at the inner boundary (nothing beyond
  it), but what fits inside the narrow window still paints.
