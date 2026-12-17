# Imported source provenance

- `uppsrc/Ctrl/GroupedToolBar` and `examples/GroupedToolBarDemo`: grouped, draggable, right-aligned toolbar ported from `reference/ToolBar/main.cpp` in `~/Dev/ai-upp`, commit `2c6ff78ff7b464ca6ba64abecb08f0c30361b035`.
  - Local changes, not from source: the package is a reusable `GroupedToolBar` class instead of a demo-only window; `Bar::ToolGroup` does not exist in BazaarCore's `CtrlLib`, so group separation uses `ToolSeparator` and a zero-logic `GroupedSpacer` `Ctrl` between right-side groups (BarCtrl's right-gap width loop stops at a `ToolSeparator`); CtrlLib and CtrlCore are unchanged; JSON layout is the package's versioned format (`version`=2, `group_count`, `left_order`, `right_order`, `hide_handles`); binary layout persistence lives in the demo only.
  - Known limit: when the right group block wraps (narrow window, about 1200 px), its gap is 0 and it is not at the edge. Right alignment is verified at 1800 px width.
