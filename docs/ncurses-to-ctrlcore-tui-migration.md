# Migrating an ncurses TUI to CtrlCore-TUI

This guide maps common ncurses structures to BazaarCore's U++ CtrlCore TUI backend. It is a practical starting point, not a promise of pixel- or behavior-identical replacements. CtrlCore is a retained control tree with layout, focus, and control-specific behavior; ncurses programs commonly own windows and issue immediate drawing and input calls.

Use the labels below to separate evidence from recommendations:

- **Measured** means a paired gallery case captured and compared the behavior. Links point to the result.
- **API mapping** means the named declaration exists in the checked source, but this particular migration behavior has not been compared in a gallery case.
- **Guidance / untested** means an implementation approach to validate in the target application.

## Mapping at a glance

| ncurses pattern | CtrlCore-TUI starting point | Equivalence and evidence |
|---|---|---|
| `initscr`, `stdscr`, `getch` | `TopWindow::Run`, child controls, `Ctrl::Key` or a control's key handling | **API mapping.** The app owns controls and focus; it does not draw into a global `stdscr` surface. See [`TopWindow.h`](../staged/uppsrc/Ctrl/Core/TopWindow.h) and [`CtrlCore.h`](../staged/uppsrc/Ctrl/Core/CtrlCore.h). |
| `newwin`, `derwin`, `subwin`, `wrefresh` | `TopWindow`/`ParentCtrl` with child `Ctrl`s; `Add`, `AddFrame`, `SetFrame`, `SizePos`, `HSizePos`, `VSizePos` | **Nearest primitive.** Child controls are positioned and clipped through their parent/layout tree; they are not independent refreshable `WINDOW`s. See [`CtrlCore.h`](../staged/uppsrc/Ctrl/Core/CtrlCore.h) and [`StaticCtrl.h`](../staged/uppsrc/Ctrl/Lib/StaticCtrl.h). |
| `newpad`, `prefresh`, `pnoutrefresh` | `DocEdit` or `ArrayCtrl` for structured content; otherwise a custom content control plus `ScrollBar` and an offset | **Guidance / untested.** A pad's arbitrary source-to-screen viewport and refresh lifecycle have no direct one-call counterpart. Basic one-row scrolling and fixed clipping did match in the drawing gallery; they do not prove general pad equivalence. See [`ncurses-drawing-boundaries.md`](tui/ncurses-drawing-boundaries.md), [`TextEdit.h`](../staged/uppsrc/Ctrl/Lib/TextEdit.h), and [`ScrollBar.h`](../staged/uppsrc/Ctrl/Lib/ScrollBar.h). |
| `MENU`, `menu_driver`, `post_menu` | `MenuBar`, `Bar::Sub`, `Bar::Add`, `MenuBar::Set` | **Measured with a behavior difference.** On opening a submenu, ncurses selected `Open` while CtrlCore had no selected child; after the next Down, ncurses selected `Save` and CtrlCore selected `Open`. See [`ncurses-menubar-gallery.md`](tui/ncurses-menubar-gallery.md) and [`Bar.h`](../staged/uppsrc/Ctrl/Lib/Bar.h). |
| `FORM`, `FIELD`, `form_driver` | `EditString`, `EditInt`, `Option`, `Calendar`; connect values through `SetData`/`GetData` or `WhenAction` | **Measured for a small form and UTF-8 field.** The tested field values, active field and caret matched for the recorded sequences. ncurses field traversal and CtrlCore focus traversal are separate mechanisms. See [`form-input-focus`](tui/ncurses-form-input-focus.md), [`wide-character-input`](tui/ncurses-wide-character-input.md), [`EditCtrl.h`](../staged/uppsrc/Ctrl/Lib/EditCtrl.h), [`PushCtrl.h`](../staged/uppsrc/Ctrl/Lib/PushCtrl.h), and [`DateTimeCtrl.h`](../staged/uppsrc/Ctrl/Lib/DateTimeCtrl.h). |
| `wattron`, `wattrset`, `init_pair`, `COLOR_PAIR` | `Color(r,g,b)`, `StaticText::SetInk`, control styles, `Font::Bold`/`Underline`, or `Draw::DrawText` | **Measured, with differences.** Resolve ncurses pair indexes through the active terminal palette to RGB before comparing; the same pair number does not define the same color. MenuBar text aligned but its colors/emphasis differed. See [`ncurses-menubar-gallery.md`](tui/ncurses-menubar-gallery.md), [`Draw.h`](../staged/uppsrc/Draw/Draw.h), and [`Color.h`](../staged/uppsrc/Core/Color.h). |
| `mousemask`, `MEVENT`, `KEY_MOUSE` | `Ctrl::LeftDown`, `LeftUp`, `MouseMove`, `MouseWheel`, `WhenAction`; use `GetMousePos` for the current global position | **Measured with native event-name differences.** Ncurses reports `BUTTON1_*`; CtrlCore reports `LeftDown`/`MOUSEMOVE`/`LeftUp`. The TUI backend maps terminal cell positions to pixel-space cell centers. See [`ncurses-mouse-comparison.md`](tui/ncurses-mouse-comparison.md), [`ncurses-splitter-gallery.md`](tui/ncurses-splitter-gallery.md), [`CtrlCore.h`](../staged/uppsrc/Ctrl/Core/CtrlCore.h), and [`TuiMouse.cpp`](../staged/uppsrc/Ctrl/Core/TuiMouse.cpp). |
| `KEY_RESIZE`, `resizeterm`, `wresize` | `TopWindow` layout and child constraints such as `SizePos`, `HSizePos`, `VSizePos`; custom `Layout()` when needed | **Measured for terminal and Splitter resize.** The probes verified pane geometry and PTY size, and the Splitter reflowed from 80x25 to 100x30. Child geometry can remain fractional in pixel space and round to terminal cells differently. See [`ncurses-drawing-boundaries.md`](tui/ncurses-drawing-boundaries.md), [`ncurses-splitter-gallery.md`](tui/ncurses-splitter-gallery.md), and [`CtrlCore.h`](../staged/uppsrc/Ctrl/Core/CtrlCore.h). |
| `scrollok`, `scroll`, `wscrl` | `ScrollBar`, `DocEdit`, or `ArrayCtrl` scrolling APIs; maintain a model offset for custom views | **Measured only for one-row viewport movement.** The fixed case matched; this does not establish equivalence for arbitrary pad scrolling, nested viewports, or resize plus scroll. See [`ncurses-drawing-boundaries.md`](tui/ncurses-drawing-boundaries.md), [`ScrollBar.h`](../staged/uppsrc/Ctrl/Lib/ScrollBar.h), [`ArrayCtrl.h`](../staged/uppsrc/Ctrl/Lib/ArrayCtrl.h), and [`TextEdit.h`](../staged/uppsrc/Ctrl/Lib/TextEdit.h). |

### Common U++ controls

These are API-level starting points. Only the cases linked above have measured comparison results; the remaining rows are **not** claims of ncurses parity.

| U++ control | Typical ncurses source pattern | Notes |
|---|---|---|
| `Button` | Key command, menu item, or drawn button-like window | ncurses has no standard push-button widget in the base library. Use a real CtrlCore button for focus/action behavior; use a custom curses widget only if preserving the old interaction is required. [`PushCtrl.h`](../staged/uppsrc/Ctrl/Lib/PushCtrl.h) |
| `Label` | `mvwaddstr` / `mvwprintw` | Static text with an optional label/access-key relationship. [`StaticCtrl.h`](../staged/uppsrc/Ctrl/Lib/StaticCtrl.h) |
| `LabelBox` | `box` plus a title string | The nearest framed-label control; border geometry and glyph style may differ. [`StaticCtrl.h`](../staged/uppsrc/Ctrl/Lib/StaticCtrl.h) |
| `EditInt`, `EditString` | `FORM` fields or custom `wgetch` editor | Prefer typed controls and their data conversion/validation over duplicating cursor-editing logic. [`EditCtrl.h`](../staged/uppsrc/Ctrl/Lib/EditCtrl.h) |
| `Option` | Boolean form field or custom checkbox | Provides a value and control behavior; ncurses form field types and option rendering are not identical. [`PushCtrl.h`](../staged/uppsrc/Ctrl/Lib/PushCtrl.h) |
| `Calendar` | Hand-drawn month grid and key/mouse navigation | A higher-level date control, not a direct curses primitive. [`DateTimeCtrl.h`](../staged/uppsrc/Ctrl/Lib/DateTimeCtrl.h) |
| `DocEdit` | Multiline form field, text window, or scrolling pad | Use for editable text; a pad is still a different storage/viewport model. [`TextEdit.h`](../staged/uppsrc/Ctrl/Lib/TextEdit.h) |
| `ImageCtrl` | No direct cell-based equivalent; perhaps a block/ACS approximation | Images depend on the TUI backend's image rendering path and terminal capabilities. [`StaticCtrl.h`](../staged/uppsrc/Ctrl/Lib/StaticCtrl.h) |
| `ArrayCtrl` | Table rendered into a window/pad with cursor and scrolling | Provides rows, columns, cursor and scrolling, but its selection/editing lifecycle is not ncurses `FORM`. [`ArrayCtrl.h`](../staged/uppsrc/Ctrl/Lib/ArrayCtrl.h) |
| `Splitter` | Two windows with a drawn divider and mouse/key resizing | Uses child controls and a draggable divider. The gallery needed a probe-local wider hit target for cell-centered mouse input; see the measured caveat below. [`Splitter.h`](../staged/uppsrc/Ctrl/Lib/Splitter.h) |
| Placeholder `Ctrl` + frame | Empty `WINDOW`/`derwin` region with `box` or custom border | Use a `ParentCtrl` or small custom `Ctrl`, plus `AddFrame`/`SetFrame`; a frame is decoration/inset geometry around a control, not a separate content window. [`CtrlCore.h`](../staged/uppsrc/Ctrl/Core/CtrlCore.h), [`StaticCtrl.h`](../staged/uppsrc/Ctrl/Lib/StaticCtrl.h) |

## Worked conversions

The snippets are minimal patterns, not drop-in application ports. Include the relevant CtrlLib package in the U++ package so controls such as `EditString` and `MenuBar` are available.

### 1. Window, child field, and resize-aware layout

An ncurses window owns its coordinates and is explicitly refreshed:

```c
WINDOW *form = newwin(8, 40, 3, 10);
box(form, 0, 0);
mvwprintw(form, 1, 1, "Name:");
mvwprintw(form, 2, 1, "");
wrefresh(form);
int ch = wgetch(form);
```

In CtrlCore, create a parent control, add children, and express their layout relative to that parent. Layout coordinates are logical pixels; `TuiCellSize()` reports the TUI cell size (default 8x16), so a fixed terminal-cell offset can be converted by multiplying by the cell width/height.

```cpp
struct FormPane : Upp::ParentCtrl {
    Upp::Label     name_label;
    Upp::EditString name;

    FormPane() {
        Add(name_label);
        name_label.SetLabel("Name:").LeftPos(1 * 8, 8 * 8).TopPos(1 * 16, 16);
        Add(name);
        name.HSizePos(10 * 8, 1 * 8).TopPos(1 * 16, 20);
    }
};

struct MainWindow : Upp::TopWindow {
    FormPane form;
    MainWindow() {
        SetRect(0, 0, 80 * 8, 25 * 16);
        Add(form.SizePos());
    }
};
```

**Guidance / untested:** For production code, derive offsets from `TuiCellSize()` rather than hard-coding 8 and 16. Use `SizePos()` for full-parent children and `HSizePos`/`VSizePos` for fixed margins. Attach a `CtrlFrame` with `AddFrame` or `SetFrame` when the border/inset belongs to the control. There is no `wrefresh` equivalent per child; the backend repaints invalidated controls through the parent tree.

**Measured:** The popup case restored the parent content after dismissing an overlay on both sides. It does not show that ncurses `dupwin`/pad save-and-restore and a CtrlCore child overlay have identical stacking or lifetime rules. See [`popup visibility results`](tui/ncurses-popup-visibility.md).

### 2. Menu definitions and callbacks

An ncurses menu is posted over a window and driven with menu requests:

```c
ITEM *items[] = { new_item("Open", "Open file"), new_item("Save", "Save file"), NULL };
MENU *menu = new_menu(items);
set_menu_win(menu, stdscr);
post_menu(menu);
int ch = getch();
if(ch == KEY_DOWN) menu_driver(menu, REQ_DOWN_ITEM);
```

Define the menu structure declaratively in `MenuBar` and bind each item to an action:

```cpp
Upp::MenuBar menu;
AddFrame(menu);
menu.Set([](Upp::Bar& bar) {
    bar.Sub("File", [](Upp::Bar& sub) {
        sub.Add("Open", [] { OpenDocument(); });
        sub.Add("Save", [] { SaveDocument(); });
    });
});
```

**Measured:** In the gallery's shared `F10, Down, Down, Escape` sequence, ncurses selected `Open` as soon as the submenu opened; CtrlCore opened with no child selected. The next Down selected ncurses `Save` and CtrlCore `Open`. The comparison kept each control's native behavior rather than inserting a compensating key. See [`MenuBar result`](tui/ncurses-menubar-gallery.md).

**Migration advice:** Preserve user intent (open, navigate, cancel, activate) first, then decide whether your application depends on the exact initial selection. If it does, treat that as a deliberate interaction change or implement a focused adapter; do not assume `menu_driver` requests map one-for-one to `MenuBar::Key` behavior.

### 3. Colors, attributes, and custom drawing

Ncurses attributes are often applied as a current drawing state and then reset:

```c
init_pair(1, COLOR_CYAN, COLOR_BLACK);
wattr_set(win, A_BOLD, 1, NULL);
mvwaddstr(win, 0, 0, "Status");
wattroff(win, A_BOLD);
```

For application-specific drawing, use explicit RGB colors and a `Font` value. Ordinary controls should use their own APIs/styles; custom `Paint` is for content that really is custom-drawn.

```cpp
struct StatusView : Upp::Ctrl {
    void Paint(Upp::Draw& draw) override {
        Upp::Size cell = Upp::TuiCellSize();
        Upp::Font font = Upp::StdFont();
        font.Bold();
        draw.DrawRect(0, 0, GetSize().cx, GetSize().cy, Upp::Color(0, 0, 0));
        draw.DrawText(cell.cx, cell.cy, "Status", font, Upp::Color(0, 205, 205));
    }
};
```

`DrawText` and layout use pixel coordinates, so a cell position `(col,row)` maps to `(col * cell.cx,row * cell.cy)`. For a normal `Label`, set the text and ink with `SetText`/`SetInk`; for bold or underline, set its `Font` attributes.

**Measured:** In the MenuBar case all direct-control text cells aligned, but attributes differed across the direct region because the active menu colors and emphasis were different. In the drawing line/box case, text/glyph positions matched; 29 blank/label attribute cells differed after clear/redraw. The explicit slot-to-RGB palette mapping is necessary: an ncurses color-pair slot number does not itself specify the RGB seen by the terminal. See [`MenuBar`](tui/ncurses-menubar-gallery.md) and [`drawing results`](tui/ncurses-drawing-boundaries.md).

### 4. Pad scrolling and input fields

For a text document or data table, prefer a control that already owns its content and scrolling rather than recreating pad refresh logic. A minimal editable text conversion can begin as:

```cpp
Upp::DocEdit editor;
editor.SetData("line 1\nline 2\nline 3");
Add(editor.SizePos());
```

For custom virtual content, maintain the content model and visible offset yourself, connect a `ScrollBar`, and paint only the visible rows. `ScrollBar::Set(pagepos, pagesize, totalsize)`, `Get()`, and `WhenScroll` are declared in [`ScrollBar.h`](../staged/uppsrc/Ctrl/Lib/ScrollBar.h); `ArrayCtrl` exposes `ScrollInto`/`ScrollTo`, and `DocEdit` provides a multiline text control. This is **guidance / untested** for arbitrary ncurses pads.

**Measured:** The one-row scroll case moved an 8x40 viewport from rows 00–07 to 01–08; all 387 compared cells matched in text and normalized attributes. A separate fixed-viewport clipping case matched the visible `A`–`E` prefix and reported `F`–`L` clipped. These bounded results do not prove arbitrary pad scrolling, partial refresh, or nested scrolling equivalence. See [`scroll and clipping results`](tui/ncurses-drawing-boundaries.md).

## Input and data flow

For form-style screens, prefer typed controls over a large `getch` switch that edits strings manually:

- `EditString` stores text; `EditInt` converts and validates integer input.
- `Option` represents a boolean choice; `Calendar` represents a date selection.
- `SetData`/`GetData` transfer values through the common control interface. Use each control's `WhenAction` or more specific event when the user commits a change.
- Focus is owned by the Ctrl tree. A form's explicit ncurses `REQ_NEXT_FIELD` / `REQ_PREV_FIELD` policy may need to be rebuilt with key handling and focus changes; it is not inferred from the order of controls.
- For wide input, confirm the target locale and cell-width expectations. The measured gallery case covered `A`, `é`, `界`, and Backspace in one single-line field; it did not cover combining sequences or editing in the middle of text.

The measured form case matched every compared text and attribute cell through `Ada`, Ctrl-N, `Lovelace`, and Ctrl-P. The wide-character case also matched all field glyph and caret coordinates for its bounded UTF-8 sequence. See [`form results`](tui/ncurses-form-input-focus.md) and [`wide input results`](tui/ncurses-wide-character-input.md).

## Mouse, resize, and coordinate units

CtrlCore's TUI mouse contract uses terminal cells as its input granularity and maps those cells to pixel-space cell centers. In custom controls, `LeftDown`, `MouseMove`, and `LeftUp` receive control-local pixel positions; convert them to cell indices using `TuiCellSize()` when the interaction itself is defined in terminal cells. `GetMousePos()` is the global current position. Connect semantic actions through `WhenAction` or a control-specific event.

The paired mouse smoke preserves native names (`BUTTON1_PRESSED` vs `LeftDown`) and verifies the same pane cell. The Splitter gallery also verified press, drag motion, release and `WhenAction split_cell=50`. Its default style divider was 4 px, narrower than the 8 px cell step between mouse cell centers at the tested default cell width. That comparison instance used a local 16 px divider style to make the test target reachable. This is a probe adaptation, not a general recommendation to widen every Splitter. See [`mouse comparison`](tui/ncurses-mouse-comparison.md) and [`Splitter measurements`](tui/ncurses-splitter-gallery.md).

On resize, check terminal-cell dimensions separately from the control's pixel layout. The smoke harness verified pane and PTY dimensions before capturing the redraw. A Splitter dragged to cell 50 at 80 columns reflowed to marker 63 at 100 columns; nested CtrlCore child rectangles retained fractional pixel-derived boundaries while ncurses used integer cell rectangles. If exact cell boundaries matter, report and compare the final visible cells rather than assuming equal internal geometry. See [`resize measurements`](tui/ncurses-drawing-boundaries.md) and [`Splitter measurements`](tui/ncurses-splitter-gallery.md).

## Non-equivalences to account for

1. **Window lifetime and clipping:** `WINDOW`/`derwin`/`dupwin` objects have their own storage and refresh operations. CtrlCore controls participate in parent ownership, layout, invalidation and painting. Use a child control or frame for the closest shape, then explicitly port lifetime and clipping assumptions.
2. **Pads:** A pad's source rectangle can be refreshed into an arbitrary screen rectangle. `DocEdit`, `ArrayCtrl`, or a custom view plus `ScrollBar` is usually a better semantic match, but none is a drop-in `pnoutrefresh`.
3. **Menu selection:** Native menu libraries differ in whether the first item becomes selected on open and how Down advances. The gallery observed a concrete difference; preserve or intentionally change it.
4. **Forms and caret:** `FORM` field traversal and CtrlCore focus are not the same state machine. The tested basic sequence matched, but other validation, field options, cursor placement, and editing requests need their own cases.
5. **Colors and styles:** ncurses pair indices resolve through a terminal palette. CtrlCore controls may use RGB colors and per-control style values. Compare actual foreground/background RGB and bold/underline flags, not pair IDs or theme names.
6. **Mouse semantics and precision:** Ncurses and CtrlCore name events differently. CtrlCore TUI mouse input is cell-granular and represented internally in pixel coordinates at cell centers; thin pixel hit targets can fall between those centers.
7. **Resize and scrolling:** A terminal resize changes cell dimensions, while CtrlCore layout uses pixel rectangles derived from its TUI cell metrics. Fractional child geometry and cell rounding can differ from ncurses integer rows/columns. A one-row scroll and fixed clip were measured; combinations and arbitrary pads were not.
8. **Control set:** ncurses supplies low-level primitives and optional menu/form libraries, not direct equivalents for every U++ widget. `Button`, `Calendar`, `ImageCtrl`, `ArrayCtrl`, and `Splitter` add behavior and layout policy; decide whether to adopt that policy or preserve the old interaction with a custom Ctrl.

## Checked references

The source links in this guide refer to current BazaarCore declarations and implementation. The evidence links refer to paired comparison reports under `docs/tui`. The gallery's remaining controls are separate cases; no claim in this guide marks those uncompleted cases as measured.
