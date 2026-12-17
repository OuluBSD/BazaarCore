# TuiMouseGate

Probe for the mouse decoder (`TuiMouse.h/.cpp`, CtrlCoreTUI 06/02), checking
the mouse half of gate_input: "a click reaches the right `Ctrl` at the right
position, and drag works."

## Why this does not use `TuiConPty` (unlike `TuiKbdGate`)

A first version of this probe injected SGR mouse bytes (`CSI < b;x;y M/m`)
into a `TuiConPty`-hosted console the same way `TuiKbdGate` injects
keystrokes -- and every report vanished before reaching `TuiProcessInput`.

Root cause: `TuiConPty`'s injection only *looks* like "raw bytes in" from
the outside. It actually writes into a real Windows console's input side,
and conhost's own (limited) VT-input translator turns sequences it
recognises (arrows, function keys, Tab, etc.) into `KEY_EVENT_RECORD`s,
which this backend's own encoder (`TuiTermVT.cpp`) then re-serialises back
into VT bytes -- a round trip that happens to reproduce `TuiKbdGate`'s test
cases exactly, but silently drops or mangles anything conhost's translator
does not recognise. Confirmed directly: even a plain numeric CSI parameter
like `"\x1b[5A"` arrived on the app side as `"\x1b[A"` -- the `5` silently
discarded, not misparsed into something merely wrong. SGR mouse reports are
not in conhost's recognised vocabulary at all -- real Windows mouse input
arrives as `MOUSE_EVENT_RECORD`, a wholly different mechanism the plan doc
itself defers to phase 11 -- so no number of injected bytes reaches
`TuiProcessInput` this way on this host, regardless of content.

So: this probe calls `TuiHandleMouseCsi()` directly with hand-built
`VTInStream::Sequence` values -- exactly what `TuiKbd.cpp`'s parser would
have produced from real bytes on a real POSIX pty or a real terminal
emulator's own input side (neither reachable from this host). That tests the
decoder and `Ctrl::DoMouseTui` routing just as thoroughly, without the
ConPTY/conhost round trip in the way. `TheTuiTerminal().Start()` is
deliberately never called either -- nothing here needs a live terminal, and
`GetCapabilities().mouse_pixels` defaults to `false` (its value before
`Start()` ever runs), which is exactly what selects the cell-centre path
under test.

## What it checks

A `MouseRecorder` (a bare `Ctrl` overriding the catch-all `MouseEvent(int
event, Point p, int zdelta, dword keyflags)`, which `Ctrl`'s own default
implementation dispatches `LeftDown`/`LeftUp`/etc from) occupies cells
(2,1)-(21,3). All synthetic reports target cell (5,2) (SGR is 1-based, so
`x=6;y=3`):

- A plain left click (`b=0` press, `b=0` release) arrives as `LEFTDOWN` then
  `LEFTUP`.
- An immediate second press at the same cell synthesises as `LEFTDOUBLE`,
  not a second `LEFTDOWN` (`TuiMouse.cpp`'s own `ClassifyDown`).
- A button-event motion report (`b=32`, bit 5 set, left still down, one cell
  over) arrives as `LEFTDRAG`, not a plain `MOUSEMOVE` -- queued by the
  motion-coalescing path and requires an explicit `TuiFlushPendingMotion()`
  call, same as `Ctrl::ProcessEvent` would make once per loop turn.
- A right click (`b=2`) arrives as `RIGHTDOWN`/`RIGHTUP`.
- A wheel-up report (`b=64`) arrives as `MOUSEWHEEL` with `zdelta=+120` (the
  `zdelta/120`-per-notch convention `Timing.cpp` already assumes).

## Not covered here

Task 6's third-click-becomes-`LEFTTRIPLE` promotion is `Ctrl::DispatchMouse`'s
own common-code behaviour (`CtrlMouse.cpp`), triggered automatically once
this backend has sent one real `LEFTDOUBLE` -- not re-verified here since it
is not this backend's own logic. SGR-Pixels (`CSI ?1016h`) sub-cell precision
is only available on terminals this host cannot exercise either way (xterm,
kitty, foot, WezTerm; not Windows Terminal/conhost), so it is exercised by
code inspection (`TuiHandleMouseCsi`'s `mouse_pixels` branch) rather than a
probe. `Ctrl::DragRectDraw` (task 8) has no common `CtrlLib` caller in this
tree (confirmed by grep -- `TuiGui.h`'s own gate_flag-era comment already
noted this), so there is nothing to verify.
