# Ncurses / CtrlCore TUI smoke comparison

Run from the BazaarCore checkout with:

```sh
patches/tui-comparison/run-smoke.sh [run-id]
```

The script builds the ncurses and CtrlCore probes, then runs each in a private tmux server at 80x25. It waits until `Step: 0` is visible, captures the initial screen, sends Space, waits until `Step: 1`, captures again, then sends q. Polling is event-state based with a 10-second failure timeout. The default run id is `latest`.

Outputs are written under `tmp/tui-comparison/<run-id>/`. Each side has `step0.txt` and `step1.txt` plain text captures and matching `.ansi` captures. CtrlCore additionally writes frame `.txt` and `.attrs` snapshots plus diagnostics. `palette.json` records the active tmux `pane-colours[]` mapping read back from tmux. `step0-attribute-report.txt` and `step1-attribute-report.txt` list matching and differing cells by coordinate.

## Replay determinism

Use distinct ids, then compare the captured outputs:

```sh
patches/tui-comparison/run-smoke.sh replay-a
patches/tui-comparison/run-smoke.sh replay-b
for side in ncurses ctrlcore; do
  for file in step0.txt step1.txt step0.ansi step1.ansi; do
    cmp "tmp/tui-comparison/replay-a/$side/$file" "tmp/tui-comparison/replay-b/$side/$file"
  done
done
for file in step0.attrs step1.attrs; do
  cmp "tmp/tui-comparison/replay-a/ctrlcore/$file" "tmp/tui-comparison/replay-b/ctrlcore/$file"
done
```

The generated files and binaries stay under Git-ignored `tmp/`.

## Mouse input limitation

`tmux send-keys -M` only forwards a mouse event already associated with a tmux mouse binding. It does not accept a synthetic event name or x/y coordinate, so this headless script cannot create a meaningful click for either probe. The probes currently have no click behavior. The smallest follow-up is a dedicated tmux mouse-event injector or a client-side driver that emits a real mouse report at a chosen pane coordinate, followed by a minimal shared click response in both probes. No mouse case is claimed by this smoke harness.

For mouse comparison, see [docs/tui/ncurses-mouse-comparison.md](../../docs/tui/ncurses-mouse-comparison.md). `run-mouse.sh <run-id>` uses the existing Xvfb `:91`, waits for the probe and tmux client to be ready, injects a calibrated mouse-down/up, and preserves each implementation's native event name.

## Color and text attributes

Run the isolated palette/default/bold case with `patches/tui-comparison/run-colors.sh <run-id>`. It builds ncurses and staged `TuiTest02`, captures both at 80x25 with the same `q` input, saves the active 16-color mapping, and generates a per-cell normalized report. See [docs/tui/ncurses-color-attributes.md](../../docs/tui/ncurses-color-attributes.md) for the sample matrix, replay procedure, and measured text/attribute differences.
