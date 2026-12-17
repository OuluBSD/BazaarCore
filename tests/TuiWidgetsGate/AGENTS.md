# TuiWidgetsGate

Reference test probe for `gate_widgets` (phase 08 / task 08/01).
Verifies that:
- `MenuBar`, `StatusBar`, `ArrayCtrl`, `EditField`, `Button`, `DropList`, `Splitter` operate correctly in TUI.
- Keyboard navigation (Tab, Arrow keys, Enter, text typing) works without pixel GUI dependencies.
- Mouse clicks route to buttons and array rows.
- Single-cell row metrics hold (`ArrayCtrl` linecy, `StatusBar` height, `Splitter` divider).
- Live skin switching repaints cleanly with no error graphics.
