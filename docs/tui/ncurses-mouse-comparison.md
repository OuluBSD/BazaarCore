# Ncurses and CtrlCore TUI mouse comparison

The paired mouse smoke uses the existing Xvfb display `:91`, an xterm client, tmux, and xdotool. It does not start, stop, or configure Xvfb. Ensure that display is already running and that `xterm`, `tmux`, `xdotool`, `ncursesw`, and UppBuilder are available.

Run one comparison with:

```sh
patches/tui-comparison/run-mouse.sh replay-name
```

The script builds both comparison probes, starts a private 80x25 tmux server, and waits for each pane to show both the probe title and `mouse: none`. It then waits for the xterm client to attach before focusing the window and injecting a calibrated xdotool mouse-down at client pixel `(100,100)`. The calibrated tmux pane cell is `(10,6)`. After the probe reports the down event, the script sends mouse-up. If ncurses reports only a click after release, that native result is preserved as `BUTTON1_CLICKED`.

Ncurses and CtrlCore expose different native event names. The current ncurses/xterm path reports `BUTTON1_PRESSED`; CtrlCore reports `LeftDown`. Reports include the event name and zero-based pane-cell coordinates. The comparison checks coordinate parity and leaves the event names visible rather than normalizing away the semantic difference.

Artifacts are saved under `tmp/tui-comparison/<replay-name>/`, including pane captures, event reports, and injection metadata. Verify deterministic replay with two ids:

```sh
patches/tui-comparison/run-mouse.sh replay-a
patches/tui-comparison/run-mouse.sh replay-b
cmp tmp/tui-comparison/replay-a/ncurses/mouse-report.txt tmp/tui-comparison/replay-b/ncurses/mouse-report.txt
cmp tmp/tui-comparison/replay-a/ctrlcore/mouse-report.txt tmp/tui-comparison/replay-b/ctrlcore/mouse-report.txt
```
