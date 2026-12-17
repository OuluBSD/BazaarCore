# TuiWindowGate

Probe for the window/event-loop layer (`TuiWnd.cpp`/`TuiCtrl.h`/`.cpp`/
`TuiTop.cpp`, CtrlCoreTUI 05/01), checking the gate's own condition
(gate_window): "the main window fills the terminal, repaints on resize, and
popups/menus appear above it."

Unlike the earlier gates' probes, this one *does* call `TheTuiTerminal().
Start()` and runs a real `TopWindow::Run()` event loop -- gate_window is
specifically about that loop, `Ctrl::PopUp`'s stack and resize handling, not
about the `Draw`/font mechanisms the earlier gates already covered in
isolation. Run it directly in a console, or under `TuiConPty` with a script
like `"RESIZE;"` to also exercise resize reflow in the same pass. The window
and the modal both close themselves from `SetTimeCallback`s (see below), not
from a scripted key -- CtrlCoreTUI 06/01 changed Ctrl+C from force-quitting a
loop level to an ordinary `K_CTRL|'C'` key dispatch, so a scripted `\x03` no
longer ends `win.Run()` by itself.

## Why the modal is driven by timers, not real input

Real key/mouse dispatch works as of phase 06 (`TuiKbd.cpp`), but this probe
predates it and driving a dialog via decoded keystrokes through `TuiConPty`
is `TuiKbdGate`'s job, not this one's. Here a `SetTimeCallback` opens a modal `ModalDlg`
(`Execute()`, a nested nested `Ctrl::EventLoop`) shortly after the main loop
starts, and a *second* timer callback -- registered from inside the first,
i.e. while the modal's own nested loop is already running -- closes it. This
doubles as the direct test for two risks this task's plan doc calls out by
name: "nested event loops... test a `Ctrl::EndLoop` from a timer callback"
and "modal dialogs opened from modal dialogs" (the modal itself is opened
from a timer callback running inside the main loop, i.e. from a nested
context relative to `GUI_APP_MAIN`'s own call frame).

## What it checks

- The main window's rect equals the full terminal area in pixels, computed
  from `TheTuiTerminal().GetCellSize()` and `TuiCellSize()` -- confirms both
  the initial `TopWindow::Open()` sizing and, when run with a `RESIZE;`
  script prefix, that `Ctrl::TuiSyncResize()` picked up the resize and
  reflowed the main window before the loop exited.
- The modal was opened and, separately, was closed by the *second* timer
  callback while its own `Execute()` was still on the call stack -- if the
  nested-loop timer/callback plumbing were broken this would hang instead of
  reaching the `Close()` call at all.
- `Execute()` returned (did not hang) once `Close()` was called.
