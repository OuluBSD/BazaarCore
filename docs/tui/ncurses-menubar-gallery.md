# Ncurses menu-library and Upp::MenuBar gallery case

## Reproduction

Run the isolated, opt-in case:

```sh
TUI_CONTROL_CASE=menubar patches/tui-comparison/run-control-gallery.sh task49-menubar
```

The harness builds the ncurses probe and the staged `TuiControlGallery` package, then runs two independent 80x25 tmux replay pairs. Both sides receive `F10, Down, Down, Escape, q`; each state is captured after the same input. Artifacts are under `tmp/tui-comparison/task49-menubar/replay-1/` and `replay-2/`. Each replay contains the active tmux `palette.json`, case/input metadata, five text and ANSI captures per side, CtrlCore `.attrs` snapshots, normalized ncurses `.attrs`, per-step cell reports, and `gallery-coordinate-report.txt`.

## What is compared

The CtrlCore probe uses an actual `Upp::MenuBar` with File/Open, Save, Exit and Edit/Undo, Redo. The ncurses probe uses the ncurses menu library for the vertical File items and draws the File/Edit top row directly. Ncurses has no equivalent hierarchical menubar control here, so the top row is a primitive-level approximation; the popup list is a native `MENU`.

The same input does not produce identical selection semantics. `F10` focuses File on both. The first Down opens the submenu: ncurses `MENU` highlights Open immediately, while CtrlCore opens without a highlighted child. The second Down leaves ncurses on Save and CtrlCore highlighting Open. Escape dismisses both without activating an item. The report preserves those native states instead of inserting an extra key on either side.

## Measured result

Both builds succeeded. Both replay trees contain 46 files and are byte-identical; `replay-tree-comparison.txt` records `BYTE_IDENTICAL: yes`, and `diff -qr replay-1 replay-2` reports no differences.

The direct-control region is `(x=0, y=0, width=20, height=6)`. In all five states, every text cell in that region matches at the same coordinate. Closed/focused/dismissed states compare 11 control cells; open states compare 26. The direct-control attribute cells differ in all states because the configured ncurses palette colors differ from CtrlCore's active menu colors and emphasis. Full-screen reports separate this region from the remaining help/status chrome:

| State after input | Direct control region | Full-screen text | Full-screen attributes |
|---|---:|---:|---:|
| Initial, closed | 11/11 text match; 11/11 attrs differ | 149 match, 0 differ | 138 match, 11 differ |
| F10, File focused | 11/11 text match; 11/11 attrs differ | 158 match, 0 differ | 147 match, 11 differ |
| Down, submenu open | 26/26 text match; 26/26 attrs differ | 158 match, 4 differ | 136 match, 26 differ |
| Down, one selection move | 26/26 text match; 26/26 attrs differ | 158 match, 4 differ | 136 match, 26 differ |
| Escape, dismissed | 11/11 text match; 11/11 attrs differ | 152 match, 0 differ | 141 match, 11 differ |

The four full-screen text differences in the two open states are the different expected `selected=` values in the state markers. Outside the control region, attributes match in every state. The direct control labels align as File `(1,0)`, Edit `(7,0)`, Open `(1,1)`, Save `(1,2)`, and Exit `(1,3)`.

At F10, ncurses renders File as #E5E5E5 on #0000EE with bold; CtrlCore renders it as #FFFFFF on #005AB4 without bold. On submenu open, ncurses highlights Open as #000000 on #E5E5E5 with bold, while CtrlCore has no selected child. After the second Down, ncurses highlights Save at `(1,2)` with the same reverse/bold colors, while CtrlCore highlights Open at `(1,1)` with #FFFFFF on #005AB4. Unselected ncurses items use #E5E5E5 on #000000; CtrlCore uses #FFFFFF on #202020, and its disabled Exit item uses #606060 foreground.

`palette.json` records slots 0–15 from tmux, including slot 4 #0000EE and slot 7 #E5E5E5. The coordinate report and `step0-attribute-report.txt` through `step4-attribute-report.txt` contain the full per-cell evidence.

## Scope

This establishes the opt-in gallery foundation and the first isolated MenuBar case only. The ncurses top row remains an approximation, and the measured color/style differences are results, not adjustments to the shared CtrlCore skin. The advanced nested Splitter, placeholder/widget, `SizePos`, frame and resize behavior is tracked separately in Manager Task52.
