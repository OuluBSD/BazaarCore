# TuiExamplesGate

Phase 12 automated verification gate (`gate_examples`).
Validates all six `examples/TUI/*` packages:
- `TuiHello`: Smoke test, button click handling, label updates
- `TuiWidgets`: Catalogue widgets, tabs, grids, and live theme/block toggles
- `TuiEditor`: Text editor, monospace alignment, cursor tracking
- `TuiCommander`: Two-pane directory loading, sorting, pane switching
- `TuiDialogs`: `.lay` metrics calculation and dialog instantiation
- `TuiDraw`: Sub-cell block graphics canvas and mode switching

## Verification
- `./bin/build -j 12 -m GCC reference/TuiExamplesGate && bin/GCC/TuiExamplesGate`
