# TuiKbdGate

Probe for the keyboard decoder (`TuiKbd.h/.cpp`, CtrlCoreTUI 06/01), checking
the keyboard half of gate_input: "a key reaches the right `Ctrl` with the
right modifiers." Unlike the earlier phases' probes, this one needs a real
terminal driving real decoded bytes -- there is no way to hand-construct a
"decoded key event" the way earlier phases hand-constructed cells or draw
calls, so it must run under `TuiConPty` with a scripted byte sequence.

Tab order is `Add()` order: `ed1 -> ed2 -> ed3 -> rec`, wrapping back to
`ed1`. Run with a script like:

```
hello\x09world\x09\x1b[200~pasted\x1b[201~\x09\x03\x1b[A\x1bOP\x1b
```

(`TuiConPty`'s own script escapes are only `\xNN`, `\r`, `\n` -- there is no
`\t`, so Tab is `\x09`.) `TuiConPty` also sleeps ~1.5s before writing the
script at all (giving the child time to finish its own startup capability
probes), which is why the probe's own close timer is 3000ms, not something
tighter -- closing too early was this probe's first failure mode, with every
check failing because no bytes had even been sent yet.

- `hello` types into `ed1` (has focus from `SetFocus()`).
- `\x09` moves focus to `ed2`; `world` types there.
- `\x09` moves focus to `ed3`; the bracketed-paste sequence (`CSI 200~` ...
  `CSI 201~`) delivers `pasted` as one insert, not six key events.
- `\x09` moves focus to `rec` (a bare `Ctrl` that records every dispatched
  keycode, so arrow/function/modifier decoding can be checked directly
  without depending on how any particular widget reacts to them).
- `\x03` is Ctrl+C -- CtrlCoreTUI 06/01 changed this from force-quitting a
  loop level (phase 05's interim placeholder) to an ordinary `K_CTRL|'C'`
  key dispatch, so `rec` should see it, not have it stop the loop.
- `\x1b[A` is Up (CSI A); `\x1bOP` is F1 (SS3 P, the unmodified form
  `TuiTermVT.cpp`'s own encoder uses).
- The trailing lone `\x1b`, with nothing after it in the script, tests the
  escape-ambiguity timeout (`UPP_TUI_ESC_DELAY`, default 25ms): since nothing
  else arrives, it must resolve to `K_ESCAPE` on its own before the probe's
  own close timer fires and results are read.

## What it checks

- `ed1`/`ed2` end up containing `"hello"`/`"world"` -- typing and Tab focus
  navigation both worked.
- `ed3` ends up containing `"pasted"` -- bracketed paste landed as one
  operation (via the clipboard + a synthetic Ctrl+V, `TuiKbd.cpp`'s
  `FinishPaste`), not as six separate character keys racing whatever
  auto-indent/auto-complete a real text control might have.
- `rec.keys` contains `K_CTRL|'C'`, `K_UP`, `K_F1`, and `K_ESCAPE`.

## Not covered here

`Alt+F` opening a `MenuBar` menu and arrow-key navigation inside an
`ArrayCtrl` are part of this task's own verification list (task 10) but are
widget-behavior checks layered on top of decoding that is already exercised
directly against `rec` above; left for a phase 08 (widgets) audit rather than
duplicated here.
