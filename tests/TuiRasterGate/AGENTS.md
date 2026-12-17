# TuiRasterGate

Reference test probe verifying Phase 09/01 (`gate_raster`):
- `DrawImageOp` / `SysDrawImageOp` image downsampling
- `DrawEllipseOp`, `DrawArcOp` vector arcs and circles
- `DrawLineOp` diagonal lines
- `DrawPolyPolylineOp` and `DrawPolyPolyPolygonOp` arbitrary polygons
- `DrawDrawingOp` and `DrawPaintingOp` vector drawing playback
- `DrawTextOp` with `TUI_FONT_RASTER` oversized block font (scale 2x, 3x)
- Sub-cell block resolution ladder (L0, L1, L2, L3, Braille)
- Block cache hit/miss semantics
- Complete absence of magenta error graphics
