# TuiThemeGate

Probe for the TUI Chameleon look function, dark/light/ansi16 skins, border policies, and ANSI 16 emission (CtrlCoreTUI 07/02, `gate_theme`).

## What this exercises

1. `ChSysInit()` sets up `TuiChLookFn` and defaults to dark theme (`ChTuiDarkSkin`).
2. Font attribute variables (`ChAttrLabel`, `ChAttrHeader`, etc.) and `WithAttr` helper.
3. Border policies: `CHBORDER_NONE` returns zero margins; `CHBORDER_GRAPHIC` returns 1 cell margin and paints box characters (`┌`, `─`, `┐`, `│`, `└`, `┘`).
4. Composite look support (`ChBorderData` and `ChLookWithData` in `Cham.h`).
5. Dark and light skins: switching between `ChTuiDarkSkin()` and `ChTuiLightSkin()` changes `SColorPaper()` and text colors live.
6. `ChTuiAnsi16Skin()` sets `Color::Special(0..15)` and switches `TheTuiScreen().GetColorPolicy()` to `COLOR_ANSI16`.
7. `EmitColor` emits direct ANSI color sequences (`CSI 30-37/90-97` and `40-47/100-107`) for `Color::Special(0..15)`.
8. Theme detection: `UPP_TUI_THEME` environment variable and OSC 11 background query.
9. `GetAllChSkins()` lists the TUI skins under `PLATFORM_TUI`.
