#!/bin/bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUN_ID=${1:-latest}
CASE=${TUI_TEST_CASE:-dots}
OUT="$ROOT/tmp/tui-comparison/$RUN_ID"
SOCK="tui-smoke-$$"
SIZE_X=80
SIZE_Y=25
mkdir -p "$OUT/ncurses" "$OUT/ctrlcore"
if [[ "$CASE" == "clip" ]]; then
  cat > "$OUT/clip-case.json" <<'JSON'
{
  "viewport": {"x": 20, "y": 8, "width": 20, "height": 8},
  "origin": {"x": 35, "y": 11},
  "text": "ABCDEFGHIJKL"
}
JSON
fi
if [[ "$CASE" == "resize" ]]; then
  cat > "$OUT/resize-case.json" <<'JSON'
{
  "initial": {"width": 80, "height": 25},
  "resized": {"width": 90, "height": 30},
  "marker": "resize: 90x30"
}
JSON
  : > "$OUT/ncurses/resize-verification.txt"
  : > "$OUT/ctrlcore/resize-verification.txt"
fi
if [[ "$CASE" == "menu-nav" ]]; then
  cat > "$OUT/menu-case.json" <<'JSON'
{
  "title": "PDCurses Test Program",
  "items": ["General Test", "Pad Test", "Scroll Test", "Input Test", "Output Test"],
  "item_origin": {"x": 25, "y": 5},
  "selected_steps": ["General Test", "Pad Test", "Scroll Test", "Pad Test"],
  "input": ["Down", "Down", "Up", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-menu" ]]; then
  cat > "$OUT/banner-menu-case.json" <<'JSON'
{
  "title": "demo_menus banner/list parity",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "Select", "item": "Tigers"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Right", "Down", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-wrap" ]]; then
  cat > "$OUT/banner-wrap-case.json" <<'JSON'
{
  "title": "demo_menus banner wrap parity",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "File", "item": "Exit"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Right", "Right", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-wrap-left" ]]; then
  cat > "$OUT/banner-wrap-left-case.json" <<'JSON'
{
  "title": "demo_menus banner left-wrap parity",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "File", "item": "Exit"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Left", "Left", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-pattern" ]]; then
  cat > "$OUT/banner-pattern-case.json" <<'JSON'
{
  "title": "demo_menus item pattern search",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "Select", "item": "Tigers"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Right", "T", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-previous" ]]; then
  cat > "$OUT/banner-previous-case.json" <<'JSON'
{
  "title": "demo_menus previous item navigation",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "Select", "item": "Tigers"},
    {"active": "Select", "item": "Lions"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Right", "Down", "Up", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "banner-up-boundary" ]]; then
  cat > "$OUT/banner-up-boundary-case.json" <<'JSON'
{
  "title": "demo_menus first-item Up boundary",
  "states": [
    {"active": "File", "item": "Exit"},
    {"active": "Select", "item": "Lions"},
    {"active": "Select", "item": "Lions"}
  ],
  "banner_samples": {"file": [8, 2], "select": [16, 2]},
  "menu_origin": [8, 5],
  "item_names": ["Exit", "Lions", "Tigers", "Bears", "(Oh my!)"],
  "animal_names": ["Lions", "Tigers", "Bears", "(Oh my!)"],
  "input": ["Right", "Up", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0
}
JSON
fi
if [[ "$CASE" == "form-input" ]]; then
  cat > "$OUT/form-case.json" <<'JSON'
{
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "states": [
    {"active": "Last Name", "caret": [2, 4], "last_name": "", "first_name": ""},
    {"active": "Last Name", "caret": [5, 4], "last_name": "Ada", "first_name": ""},
    {"active": "First Name", "caret": [22, 4], "last_name": "Ada", "first_name": ""},
    {"active": "First Name", "caret": [30, 4], "last_name": "Ada", "first_name": "Lovelace"},
    {"active": "Last Name", "caret": [5, 4], "last_name": "Ada", "first_name": "Lovelace"}
  ],
  "input": ["Ada", "Ctrl-N", "Lovelace", "Ctrl-P", "Ctrl-Q"]
}
JSON
fi
if [[ "$CASE" == "ncurses-skin" ]]; then
  cat > "$OUT/skin-case.json" <<'JSON'
{
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "buttons": [
    {"label": "Normal", "rect": [4, 5, 20, 3], "normal": [7, 8], "focus": [0, 7]},
    {"label": "Selected", "rect": [30, 5, 20, 3], "selected": [0, 7], "focus": [0, 7]},
    {"label": "Focused", "rect": [56, 5, 20, 3], "normal": [7, 8], "focus": [0, 7]}
  ],
  "states": ["Normal", "Selected", "Focused"],
  "input": ["Tab", "Tab", "q"]
}
JSON
fi
if [[ "$CASE" == "subwindow" ]]; then
  cat > "$OUT/subwindow-case.json" <<'JSON'
{
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "child": {"origin": [48, 10], "size": [28, 7], "backing_sample": [50, 13], "border_sample": [48, 10]},
  "states": ["parent-only", "child-present", "child-removed"],
  "input": ["Space", "Space", "q"],
  "child_pair": [7, 1],
  "child_bold": true
}
JSON
fi
if [[ "$CASE" == "wide-input" ]]; then
  cat > "$OUT/wide-input-case.json" <<'JSON'
{
  "locale": "C.UTF-8",
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "field": {"origin": [30, 8], "width": 10},
  "states": [
    {"value": "", "caret": [30, 8], "occupied": []},
    {"value": "A", "caret": [31, 8], "occupied": [30]},
    {"value": "Aé", "caret": [32, 8], "occupied": [30, 31]},
    {"value": "Aé界", "caret": [34, 8], "occupied": [30, 31, 32, 33]},
    {"value": "Aé", "caret": [32, 8], "occupied": [30, 31]}
  ],
  "input": ["A", "é", "界", "Backspace", "q"],
  "wide_char": {"value": "界", "codepoint": "U+754C", "cell_width": 2}
}
JSON
  printf 'LC_ALL=C.UTF-8\n' > "$OUT/locale.txt"
  LC_ALL=C.UTF-8 locale charmap >> "$OUT/locale.txt"
fi
if [[ "$CASE" == "popup" ]]; then
  cat > "$OUT/popup-case.json" <<'JSON'
{
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "popup": {"origin": [4, 2], "size": [70, 19], "parent_sample": [20, 9], "popup_sample": [12, 9], "border_sample": [4, 2]},
  "states": ["parent", "open", "restored"],
  "focus": ["parent", "popup", "parent"],
  "input": ["F1", "Escape", "q"],
  "popup_lines": [
    "Defined form edit/traversal keys:",
    "F1 -- show this help window",
    "Escape -- dismiss this window",
    "Backspace -- delete previous character",
    "Arrow keys move within a field as expected."
  ],
  "sample_chars": {"parent": "P", "popup": "e", "border": "┌"}
}
JSON
fi

cleanup() { tmux -L "$SOCK" kill-server 2>/dev/null || true; }
trap cleanup EXIT
tmux -L "$SOCK" new-session -d -s keeper -x "$SIZE_X" -y "$SIZE_Y" "sleep 300"
PALETTE=(000000 CD0000 00CD00 CDCD00 0000EE CD00CD 00CDCD E5E5E5 7F7F7F FF0000 00FF00 FFFF00 5C5CFF FF00FF 00FFFF FFFFFF)
for i in "${!PALETTE[@]}"; do tmux -L "$SOCK" set-option -gw "pane-colours[$i]" "#${PALETTE[$i]}"; done
printf '{\n  "source": "tmux show-window-options -g pane-colours[]",\n  "palette": {\n' > "$OUT/palette.json"
for i in "${!PALETTE[@]}"; do
  comma=,; (( i == 15 )) && comma=
  value=$(tmux -L "$SOCK" show-window-options -gv "pane-colours[$i]")
  printf '    "%d": "%s"%s\n' "$i" "$value" "$comma" >> "$OUT/palette.json"
done
printf '  },\n  "default_fg_bg": "visible ncurses cells use explicit color pairs"\n}\n' >> "$OUT/palette.json"
cc "$ROOT/patches/tui-comparison/ncurses-dots-smoke.c" -o "$OUT/ncurses-dots" $(pkg-config --cflags --libs ncursesw formw)
uppbuilder --umk "$HOME/OuluBSD/UppBootstrap/bin/umk" --uppsrc-dir "$ROOT/staged/uppsrc" --mainconf TUI -a "$ROOT/staged/upptst" TuiTest01 -o "$OUT/TuiTest01"

wait_for_text() {
  local target=$1 needle=$2 output=$3 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -t "$target" > "$output/.poll.txt" 2>/dev/null || return 1
    if grep -Fq "$needle" "$output/.poll.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for %s in %s\n' "$needle" "$target" >&2
  return 1
}
capture_step() {
  local target=$1 output=$2 step=$3
  tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/step$step.ansi"
  tmux -L "$SOCK" capture-pane -p -t "$target" > "$output/step$step.txt"
}
pane_geometry() {
  tmux -L "$SOCK" display-message -p -t "$1" '#{pane_width}x#{pane_height}'
}
pane_pty_size() {
  local tty
  tty=$(tmux -L "$SOCK" display-message -p -t "$1" '#{pane_tty}')
  stty -F "$tty" size
}
wait_for_geometry_and_pty() {
  local target=$1 expected_geometry=$2 expected_stty=$3 output=$4 phase=$5
  local deadline=$((SECONDS + 10)) geometry tty_size
  while (( SECONDS < deadline )); do
    geometry=$(pane_geometry "$target")
    tty_size=$(pane_pty_size "$target" 2>/dev/null || true)
    if [[ "$geometry" == "$expected_geometry" && "$tty_size" == "$expected_stty" ]]; then
      if [[ "$phase" == "initial" ]]; then
        printf 'phase=%s pane=%s pty_stty=%s\n' "$phase" "$geometry" "$tty_size" > "$output/resize-verification.txt"
      else
        printf 'phase=%s pane=%s pty_stty=%s\n' "$phase" "$geometry" "$tty_size" >> "$output/resize-verification.txt"
      fi
      return 0
    fi
    sleep 0.05
  done
  printf 'Timed out waiting for %s geometry=%s stty=%s (got %s / %s)\n' "$target" "$expected_geometry" "$expected_stty" "$geometry" "$tty_size" >&2
  return 1
}
wait_for_stable_resize_capture() {
  local target=$1 output=$2 marker='resize: 90x30' deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.resize-current.ansi"
    if grep -Fq "$marker" "$output/.resize-current.ansi" && cmp -s "$output/.resize-current.ansi" "$output/.resize-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.resize-current.ansi" "$output/.resize-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable post-resize capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_resize_dump() {
  local output=$1 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    if [[ -f "$output/.dump/TuiTest01_latest.txt" ]] && grep -Fq 'resize: 90x30' "$output/.dump/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore post-resize dump marker in %s\n' "$output" >&2
  return 1
}
wait_for_stable_nav_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.nav-current.ansi"
    if grep -Fq "$marker" "$output/.nav-current.ansi" && cmp -s "$output/.nav-current.ansi" "$output/.nav-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.nav-current.ansi" "$output/.nav-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable menu capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_nav_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    local dump_dir="$output"
    [[ -d "$output/.dump" ]] && dump_dir="$output/.dump"
    if [[ -f "$dump_dir/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$dump_dir/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore menu dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
wait_for_stable_form_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.form-current.ansi"
    if grep -Fq "$marker" "$output/.form-current.ansi" && cmp -s "$output/.form-current.ansi" "$output/.form-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.form-current.ansi" "$output/.form-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable form capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_form_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    local dump_dir="$output"
    [[ -d "$output/.dump" ]] && dump_dir="$output/.dump"
    if [[ -f "$dump_dir/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$dump_dir/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore form dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
wait_for_stable_skin_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.skin-current.ansi"
    if grep -Fq "$marker" "$output/.skin-current.ansi" && cmp -s "$output/.skin-current.ansi" "$output/.skin-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.skin-current.ansi" "$output/.skin-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable skin capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_skin_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    local dump_dir="$output"
    [[ -d "$output/.dump" ]] && dump_dir="$output/.dump"
    if [[ -f "$dump_dir/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$dump_dir/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore skin dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
wait_for_stable_subwindow_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.subwindow-current.ansi"
    if grep -Fq "$marker" "$output/.subwindow-current.ansi" && cmp -s "$output/.subwindow-current.ansi" "$output/.subwindow-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.subwindow-current.ansi" "$output/.subwindow-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable subwindow capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_subwindow_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    if [[ -f "$output/.dump/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$output/.dump/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore subwindow dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
wait_for_stable_wide_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.wide-current.ansi"
    if grep -Fq "$marker" "$output/.wide-current.ansi" && cmp -s "$output/.wide-current.ansi" "$output/.wide-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.wide-current.ansi" "$output/.wide-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable wide-input capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_wide_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    if [[ -f "$output/.dump/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$output/.dump/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore wide-input dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
wait_for_stable_popup_capture() {
  local target=$1 output=$2 marker=$3 deadline=$((SECONDS + 10)) stable=0
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/.popup-current.ansi"
    if grep -Fq "$marker" "$output/.popup-current.ansi" && cmp -s "$output/.popup-current.ansi" "$output/.popup-previous.ansi" 2>/dev/null; then
      ((stable += 1))
      if (( stable >= 2 )); then return 0; fi
    else
      stable=0
    fi
    cp "$output/.popup-current.ansi" "$output/.popup-previous.ansi"
    sleep 0.05
  done
  printf 'Timed out waiting for stable popup capture with marker %s in %s\n' "$marker" "$target" >&2
  return 1
}
wait_for_ctrlcore_popup_dump() {
  local output=$1 marker=$2 deadline=$((SECONDS + 10))
  while (( SECONDS < deadline )); do
    if [[ -f "$output/.dump/TuiTest01_latest.txt" ]] && grep -Fq "$marker" "$output/.dump/TuiTest01_latest.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for CtrlCore popup dump marker %s in %s\n' "$marker" "$output" >&2
  return 1
}
run_case() {
  local target=$1 output=$2 command=$3
  tmux -L "$SOCK" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
  local initial_marker='Step: 0'
  if [[ "$CASE" == "menu-nav" ]]; then initial_marker='NAV step=0 selected=General Test'; fi
  if [[ "$CASE" == "banner-menu" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "banner-wrap" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "banner-wrap-left" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "banner-pattern" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "banner-previous" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "banner-up-boundary" ]]; then initial_marker='BANNER step=0 active=File item=Exit'; fi
  if [[ "$CASE" == "form-input" ]]; then initial_marker='FORM active=Last Name caret=(2,4) Last Name= First Name='; fi
  if [[ "$CASE" == "ncurses-skin" ]]; then initial_marker='SKIN state=0 focus=Normal selected=Selected'; fi
  if [[ "$CASE" == "subwindow" ]]; then initial_marker='SUBWIN step=0 state=parent-only'; fi
  if [[ "$CASE" == "wide-input" ]]; then initial_marker='WIDE step=0 value= caret=(30,8) occupied=none'; fi
  if [[ "$CASE" == "popup" ]]; then initial_marker='POPUP step=0 state=parent focus=parent'; fi
  wait_for_text "$target" "$initial_marker" "$output"
  if [[ "$CASE" == "menu-nav" ]]; then
    wait_for_stable_nav_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_nav_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "banner-menu" || "$CASE" == "banner-wrap" || "$CASE" == "banner-wrap-left" || "$CASE" == "banner-pattern" || "$CASE" == "banner-previous" || "$CASE" == "banner-up-boundary" ]]; then
    wait_for_stable_nav_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_nav_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "form-input" ]]; then
    wait_for_stable_form_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_form_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "ncurses-skin" ]]; then
    wait_for_stable_skin_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_skin_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "subwindow" ]]; then
    wait_for_stable_subwindow_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_subwindow_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "wide-input" ]]; then
    wait_for_stable_wide_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_wide_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "popup" ]]; then
    wait_for_stable_popup_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_popup_dump "$output" "$initial_marker"; fi
  fi
  capture_step "$target" "$output" 0
  if [[ "$CASE" == "menu-nav" ]]; then
    local keys=(Down Down Up)
    local selections=("Pad Test" "Scroll Test" "Pad Test")
    local step=1 marker
    for i in "${!keys[@]}"; do
      tmux -L "$SOCK" send-keys -t "$target" "${keys[$i]}"
      marker="NAV step=$step selected=${selections[$i]}"
      wait_for_text "$target" "$marker" "$output"
      wait_for_stable_nav_capture "$target" "$output" "$marker"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_nav_dump "$output" "$marker"; fi
      capture_step "$target" "$output" "$step"
      ((step += 1))
    done
    tmux -L "$SOCK" send-keys -t "$target" q
    printf 'Down, Down, Up captured; q sent without activating an option\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "banner-menu" || "$CASE" == "banner-wrap" || "$CASE" == "banner-wrap-left" || "$CASE" == "banner-pattern" || "$CASE" == "banner-previous" || "$CASE" == "banner-up-boundary" ]]; then
    local markers keys
    if [[ "$CASE" == "banner-up-boundary" ]]; then
      markers=('BANNER step=1 active=Select item=Lions' 'BANNER step=2 active=Select item=Lions')
      keys=(Right Up)
    elif [[ "$CASE" == "banner-previous" ]]; then
      markers=('BANNER step=1 active=Select item=Lions' 'BANNER step=2 active=Select item=Tigers' 'BANNER step=3 active=Select item=Lions')
      keys=(Right Down Up)
    elif [[ "$CASE" == "banner-wrap" || "$CASE" == "banner-wrap-left" ]]; then
      markers=('BANNER step=1 active=Select item=Lions' 'BANNER step=2 active=File item=Exit')
      if [[ "$CASE" == "banner-wrap-left" ]]; then keys=(Left Left); else keys=(Right Right); fi
    elif [[ "$CASE" == "banner-pattern" ]]; then
      markers=('BANNER step=1 active=Select item=Lions' 'BANNER step=2 active=Select item=Tigers')
      keys=(Right T)
    else
      markers=('BANNER step=1 active=Select item=Lions' 'BANNER step=2 active=Select item=Tigers')
      keys=(Right Down)
    fi
    for i in "${!keys[@]}"; do
      local state=$((i + 1))
      tmux -L "$SOCK" send-keys -t "$target" "${keys[$i]}"
      wait_for_text "$target" "${markers[$i]}" "$output"
      wait_for_stable_nav_capture "$target" "$output" "${markers[$i]}"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_nav_dump "$output" "${markers[$i]}"; fi
      capture_step "$target" "$output" "$state"
    done
    tmux -L "$SOCK" send-keys -t "$target" q
    printf '%s captured; q sent after final state\n' "${keys[*]}" > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "form-input" ]]; then
    local markers=(
      'FORM active=Last Name caret=(5,4) Last Name=Ada First Name='
      'FORM active=First Name caret=(22,4) Last Name=Ada First Name='
      'FORM active=First Name caret=(30,4) Last Name=Ada First Name=Lovelace'
      'FORM active=Last Name caret=(5,4) Last Name=Ada First Name=Lovelace'
    )
    local step=1 marker
    for step in 1 2 3 4; do
      case "$step" in
        1) tmux -L "$SOCK" send-keys -t "$target" -l 'Ada' ;;
        2) tmux -L "$SOCK" send-keys -t "$target" C-n ;;
        3) tmux -L "$SOCK" send-keys -t "$target" -l 'Lovelace' ;;
        4) tmux -L "$SOCK" send-keys -t "$target" C-p ;;
      esac
      marker=${markers[$((step - 1))]}
      wait_for_text "$target" "$marker" "$output"
      wait_for_stable_form_capture "$target" "$output" "$marker"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_form_dump "$output" "$marker"; fi
      capture_step "$target" "$output" "$step"
    done
    tmux -L "$SOCK" send-keys -t "$target" C-q
    printf 'Ada, Ctrl-N, Lovelace, Ctrl-P captured; Ctrl-Q sent to validate and exit\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "ncurses-skin" ]]; then
    local focuses=(Selected Focused)
    for step in 1 2; do
      tmux -L "$SOCK" send-keys -t "$target" Tab
      marker="SKIN state=$step focus=${focuses[$((step - 1))]} selected=Selected"
      wait_for_text "$target" "$marker" "$output"
      wait_for_stable_skin_capture "$target" "$output" "$marker"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_skin_dump "$output" "$marker"; fi
      capture_step "$target" "$output" "$step"
    done
    tmux -L "$SOCK" send-keys -t "$target" q
    printf 'Tab, Tab, q; captures include normal, selected and focus-underlined button states\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "subwindow" ]]; then
    local states=(child-present child-removed)
    for step in 1 2; do
      tmux -L "$SOCK" send-keys -t "$target" Space
      marker="SUBWIN step=$step state=${states[$((step - 1))]}"
      wait_for_text "$target" "$marker" "$output"
      wait_for_stable_subwindow_capture "$target" "$output" "$marker"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_subwindow_dump "$output" "$marker"; fi
      capture_step "$target" "$output" "$step"
    done
    tmux -L "$SOCK" send-keys -t "$target" q
    printf 'Space, Space, q; captures show parent-only, child-present and child-removed states\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "wide-input" ]]; then
    local markers=(
      'WIDE step=1 value=A caret=(31,8) occupied=30'
      'WIDE step=2 value=Aé caret=(32,8) occupied=30,31'
      'WIDE step=3 value=Aé界 caret=(34,8) occupied=30,31,32,33'
      'WIDE step=4 value=Aé caret=(32,8) occupied=30,31'
    )
    local inputs=(A é 界)
    local i marker step=1
    for i in 0 1 2; do
      tmux -L "$SOCK" send-keys -l -t "$target" "${inputs[$i]}"
      marker=${markers[$i]}
      wait_for_text "$target" "$marker" "$output"
      wait_for_stable_wide_capture "$target" "$output" "$marker"
      if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_wide_dump "$output" "$marker"; fi
      capture_step "$target" "$output" "$step"
      ((step += 1))
    done
    tmux -L "$SOCK" send-keys -H -t "$target" 7f
    marker=${markers[3]}
    wait_for_text "$target" "$marker" "$output"
    wait_for_stable_wide_capture "$target" "$output" "$marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_wide_dump "$output" "$marker"; fi
    capture_step "$target" "$output" "$step"
    tmux -L "$SOCK" send-keys -t "$target" q
    printf 'A, é, 界, Backspace, q; each UTF-8 character sent in a separate tmux invocation\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "popup" ]]; then
    tmux -L "$SOCK" send-keys -t "$target" F1
    marker='POPUP step=1 state=open focus=popup'
    wait_for_text "$target" "$marker" "$output"
    wait_for_stable_popup_capture "$target" "$output" "$marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_popup_dump "$output" "$marker"; fi
    capture_step "$target" "$output" 1
    tmux -L "$SOCK" send-keys -t "$target" Escape
    marker='POPUP step=2 state=restored focus=parent'
    wait_for_text "$target" "$marker" "$output"
    wait_for_stable_popup_capture "$target" "$output" "$marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_popup_dump "$output" "$marker"; fi
    capture_step "$target" "$output" 2
    tmux -L "$SOCK" send-keys -t "$target" q
    printf 'F1, Escape, q; captures show parent, popup with focus, and restored parent\n' > "$output/exit.txt"
    return
  fi
  if [[ "$CASE" == "resize" ]]; then return; fi
  tmux -L "$SOCK" send-keys -t "$target" Space
  wait_for_text "$target" 'Step: 1' "$output"
  capture_step "$target" "$output" 1
  tmux -L "$SOCK" send-keys -t "$target" q
  printf 'q sent after step1 capture\n' > "$output/exit.txt"
}
locale_env=''
if [[ "$CASE" == "wide-input" ]]; then locale_env='LC_ALL=C.UTF-8'; fi
run_case ncurses "$OUT/ncurses" "$locale_env TERM=xterm-256color TUI_TEST_CASE=$CASE CLIP_REPORT=$OUT/ncurses/clip-attempts.txt $OUT/ncurses-dots"
ctrlcore_theme_env=''
if [[ "$CASE" == "ncurses-skin" ]]; then ctrlcore_theme_env='UPP_TUI_THEME=ncurses'; fi
  if [[ "$CASE" == "resize" || "$CASE" == "menu-nav" || "$CASE" == "banner-menu" || "$CASE" == "banner-wrap" || "$CASE" == "banner-wrap-left" || "$CASE" == "banner-pattern" || "$CASE" == "banner-previous" || "$CASE" == "banner-up-boundary" || "$CASE" == "form-input" || "$CASE" == "ncurses-skin" || "$CASE" == "subwindow" || "$CASE" == "wide-input" || "$CASE" == "popup" ]]; then
  mkdir -p "$OUT/ctrlcore/.work" "$OUT/ctrlcore/.dump"
  ctrlcore_command="cd $OUT/ctrlcore/.work && $locale_env TERM=xterm-256color TUI_TEST_CASE=$CASE $ctrlcore_theme_env UPP_TUI_DUMP_DIR=$OUT/ctrlcore/.dump UPP_TUI_DUMP_INTERVAL=100 $OUT/TuiTest01"
else
  ctrlcore_command="cd $OUT/ctrlcore && $locale_env TERM=xterm-256color TUI_TEST_CASE=$CASE UPP_TUI_DUMP_DIR=$OUT/ctrlcore UPP_TUI_DUMP_INTERVAL=100 $OUT/TuiTest01"
fi
run_case ctrlcore "$OUT/ctrlcore" "$ctrlcore_command"
if [[ "$CASE" == "resize" ]]; then
  for target in ncurses ctrlcore; do
    output="$OUT/$target"
    wait_for_geometry_and_pty "$target:0" '80x25' '25 80' "$output" initial
    tmux -L "$SOCK" resize-window -t "$target:0" -x 90 -y 30
    wait_for_geometry_and_pty "$target:0" '90x30' '30 90' "$output" resized
    wait_for_text "$target" 'resize: 90x30' "$output"
    wait_for_stable_resize_capture "$target" "$output"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_resize_dump "$output"; fi
    capture_step "$target" "$output" 1
  done
  for target in ncurses ctrlcore; do
    tmux -L "$SOCK" send-keys -t "$target:0" q
    printf 'q sent after post-resize capture\n' > "$OUT/$target/exit.txt"
  done
  printf 'Captures saved to %s; case: resize; input sequence: resize-window 90x30, q (initial 80x25).\n' "$OUT"
else
  if [[ "$CASE" == "menu-nav" ]]; then
    printf 'Captures saved to %s at %sx%s; case: menu-nav; input sequence: Down, Down, Up, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-menu" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-menu; input sequence: Right, Down, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-wrap" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-wrap; input sequence: Right, Right, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-wrap-left" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-wrap-left; input sequence: Left, Left, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-pattern" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-pattern; input sequence: Right, T, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-previous" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-previous; input sequence: Right, Down, Up, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "banner-up-boundary" ]]; then
    printf 'Captures saved to %s at %sx%s; case: banner-up-boundary; input sequence: Right, Up, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "form-input" ]]; then
    printf 'Captures saved to %s at %sx%s; case: form-input; input sequence: Ada, Ctrl-N, Lovelace, Ctrl-P, Ctrl-Q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "ncurses-skin" ]]; then
    printf 'Captures saved to %s at %sx%s; case: ncurses-skin; input sequence: Tab, Tab, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "subwindow" ]]; then
    printf 'Captures saved to %s at %sx%s; case: subwindow; input sequence: Space, Space, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "wide-input" ]]; then
    printf 'Captures saved to %s at %sx%s; case: wide-input; locale: C.UTF-8; input sequence: A, é, 界, Backspace, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  elif [[ "$CASE" == "popup" ]]; then
    printf 'Captures saved to %s at %sx%s; case: popup; input sequence: F1, Escape, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  else
    printf 'Captures saved to %s at %sx%s; case: %s; input sequence: Space, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y" "$CASE"
  fi
fi
python3 "$ROOT/patches/tui-comparison/compare-attrs.py" "$OUT"
if [[ "$CASE" == "resize" || "$CASE" == "menu-nav" || "$CASE" == "banner-menu" || "$CASE" == "banner-wrap" || "$CASE" == "banner-wrap-left" || "$CASE" == "banner-pattern" || "$CASE" == "banner-previous" || "$CASE" == "banner-up-boundary" || "$CASE" == "form-input" || "$CASE" == "ncurses-skin" || "$CASE" == "subwindow" || "$CASE" == "wide-input" || "$CASE" == "popup" ]]; then
  python3 -c 'import shutil,sys; [shutil.rmtree(path) for path in sys.argv[1:]]' "$OUT/ctrlcore/.work" "$OUT/ctrlcore/.dump"
fi
