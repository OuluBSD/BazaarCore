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
cc "$ROOT/patches/tui-comparison/ncurses-dots-smoke.c" -o "$OUT/ncurses-dots" $(pkg-config --cflags --libs ncursesw)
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
run_case() {
  local target=$1 output=$2 command=$3
  tmux -L "$SOCK" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
  local initial_marker='Step: 0'
  if [[ "$CASE" == "menu-nav" ]]; then initial_marker='NAV step=0 selected=General Test'; fi
  if [[ "$CASE" == "form-input" ]]; then initial_marker='FORM active=Last Name caret=(2,4) Last Name= First Name='; fi
  wait_for_text "$target" "$initial_marker" "$output"
  if [[ "$CASE" == "menu-nav" ]]; then
    wait_for_stable_nav_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_nav_dump "$output" "$initial_marker"; fi
  fi
  if [[ "$CASE" == "form-input" ]]; then
    wait_for_stable_form_capture "$target" "$output" "$initial_marker"
    if [[ "$target" == "ctrlcore" ]]; then wait_for_ctrlcore_form_dump "$output" "$initial_marker"; fi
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
  if [[ "$CASE" == "resize" ]]; then return; fi
  tmux -L "$SOCK" send-keys -t "$target" Space
  wait_for_text "$target" 'Step: 1' "$output"
  capture_step "$target" "$output" 1
  tmux -L "$SOCK" send-keys -t "$target" q
  printf 'q sent after step1 capture\n' > "$output/exit.txt"
}
run_case ncurses "$OUT/ncurses" "TERM=xterm-256color TUI_TEST_CASE=$CASE CLIP_REPORT=$OUT/ncurses/clip-attempts.txt $OUT/ncurses-dots"
if [[ "$CASE" == "resize" || "$CASE" == "menu-nav" || "$CASE" == "form-input" ]]; then
  mkdir -p "$OUT/ctrlcore/.work" "$OUT/ctrlcore/.dump"
  ctrlcore_command="cd $OUT/ctrlcore/.work && TERM=xterm-256color TUI_TEST_CASE=$CASE UPP_TUI_DUMP_DIR=$OUT/ctrlcore/.dump UPP_TUI_DUMP_INTERVAL=100 $OUT/TuiTest01"
else
  ctrlcore_command="cd $OUT/ctrlcore && TERM=xterm-256color TUI_TEST_CASE=$CASE UPP_TUI_DUMP_DIR=$OUT/ctrlcore UPP_TUI_DUMP_INTERVAL=100 $OUT/TuiTest01"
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
  elif [[ "$CASE" == "form-input" ]]; then
    printf 'Captures saved to %s at %sx%s; case: form-input; input sequence: Ada, Ctrl-N, Lovelace, Ctrl-P, Ctrl-Q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
  else
    printf 'Captures saved to %s at %sx%s; case: %s; input sequence: Space, q.\n' "$OUT" "$SIZE_X" "$SIZE_Y" "$CASE"
  fi
fi
python3 "$ROOT/patches/tui-comparison/compare-attrs.py" "$OUT"
if [[ "$CASE" == "resize" || "$CASE" == "menu-nav" || "$CASE" == "form-input" ]]; then
  python3 -c 'import shutil,sys; [shutil.rmtree(path) for path in sys.argv[1:]]' "$OUT/ctrlcore/.work" "$OUT/ctrlcore/.dump"
fi
