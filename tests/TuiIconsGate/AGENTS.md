# TuiIconsGate

Reference test probe verifying Phase 09/02 (`gate_icons`):
- `TuiRegisterIconGlyph` icon substitution registry and `Image::GetSerialId()` lookup
- Default glyph table for `CtrlImg` and `CtrlsImg` (scrollbar/drop arrows, checkboxes, radio buttons, resize grip, tree expanders, standard tools)
- Three-tier substitution order:
  1. Standard Unicode widely-shipped glyphs (Tier 1)
  2. Nerd Fonts PUA glyphs via `UPP_TUI_NERDFONT=1` / `SetTuiNerdFontMode` (Tier 2)
  3. ToolBar button text label mode via `ChStyle` (Tier 3)
  4. Block rasterisation fallback for unregistered standalone images
- Direct cell glyph rendering without block-downsample artifacts
- Disabled icon state handling (`DisabledImage`)
- ToolBar text mode rendering and buttonkind style configuration
- `TuiGraphics` terminal protocol seam and `TuiGraphicsNull` driver
