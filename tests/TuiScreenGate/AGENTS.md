# TuiScreenGate

Probe for `TuiScreen` (`uppsrc/CtrlCore/TuiScreen.h/.cpp`), the cell buffer and
diff/flush built in CtrlCoreTUI 02/02. It exists because the gate's own
condition -- "repeated flushes with no change emit near-zero bytes" -- is a
byte-count fact about a live terminal connection, not something a unit test
against an in-memory buffer can observe on its own.

Non-interactive, unlike `TuiTerminalGate` (gate_raw): it fills a screen,
flushes twice, and exits. Run directly in a console to see the fill, or drive
it through `TuiConPty` to capture the exact bytes sent.

## What it fills

- A checkerboard across the whole screen (paper colour alternates by parity).
- A styled text line (row 0): bold, explicit ink/paper.
- A wide-character line (row 1, if the screen has at least 2 rows): CJK glyphs
  built from explicit codepoints, not a source-literal, so the check does not
  depend on the compiler's execution charset.
- A full-RGB gradient row (row 2, if the screen has at least 3 rows).

## What it reports

Byte and `Put()`-call counts for the first flush (the real cost of painting
that screen) and the second flush (nothing changed -- this is the number
`gate_flush` is actually about). A `CountingTerminal` wraps the real
`TuiTerminal` to measure this without `TuiScreen` needing to know it is being
measured.

The second flush must be **zero** bytes, zero `Put()` calls: nothing in this
probe moves the caret or resizes between the two flushes, so there is nothing
for `TuiScreen::Flush()` to say the second time, not even a synchronised-output
wrapper (the wrapper itself is skipped when the body is empty -- see the
comment in `TuiScreen::Flush()`).
