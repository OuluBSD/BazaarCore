#!/bin/bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUN_ID=${1:-colors-latest}
OUT="$ROOT/tmp/tui-comparison/$RUN_ID"
SOCK="tui-colors-$$"
SIZE_X=80
SIZE_Y=25
mkdir -p "$OUT/ncurses" "$OUT/ctrlcore"

cleanup() { tmux -L "$SOCK" kill-server 2>/dev/null || true; }
trap cleanup EXIT
tmux -L "$SOCK" new-session -d -s keeper -x "$SIZE_X" -y "$SIZE_Y" "sleep 300"
PALETTE=(000000 CD0000 00CD00 CDCD00 0000EE CD00CD 00CDCD E5E5E5 7F7F7F FF0000 00FF00 FFFF00 5C5CFF FF00FF 00FFFF FFFFFF)
for i in "${!PALETTE[@]}"; do tmux -L "$SOCK" set-option -gw "pane-colours[$i]" "#${PALETTE[$i]}"; done
{
  printf '{\n  "source": "tmux show-window-options -g pane-colours[]",\n  "palette": {\n'
  for i in "${!PALETTE[@]}"; do
    comma=,
    (( i == 15 )) && comma=
    value=$(tmux -L "$SOCK" show-window-options -gv "pane-colours[$i]")
    printf '    "%d": "%s"%s\n' "$i" "$value" "$comma"
  done
  printf '  },\n  "default_fg_bg": "SGR 39/49 remain symbolic terminal defaults in reports"\n}\n'
} > "$OUT/palette.json"
cc "$ROOT/patches/tui-comparison/ncurses-colors.c" -o "$OUT/ncurses-colors" $(pkg-config --cflags --libs ncursesw)
uppbuilder --umk "$HOME/OuluBSD/UppBootstrap/bin/umk" --uppsrc-dir "$ROOT/staged/uppsrc" --mainconf TUI -a "$ROOT/staged/upptst" TuiTest02 -o "$OUT/TuiTest02"

wait_for_text() {
  local target=$1 needle=$2 output=$3 deadline=$((SECONDS + 15))
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -p -t "$target" > "$output/.poll.txt" 2>/dev/null || return 1
    if grep -Fq "$needle" "$output/.poll.txt"; then return 0; fi
    sleep 0.05
  done
  printf 'Timed out waiting for %s in %s\n' "$needle" "$target" >&2
  cat "$output/.poll.txt" >&2 || true
  return 1
}
capture_ncurses() {
  local target=ncurses output="$OUT/ncurses"
  wait_for_text "$target" 'NORMAL fg=slot7 bg=slot0' "$output"
  tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/step0.ansi"
  tmux -L "$SOCK" capture-pane -p -t "$target" > "$output/step0.txt"
  tmux -L "$SOCK" send-keys -t "$target" q
}
capture_ctrlcore() {
  local target=ctrlcore output="$OUT/ctrlcore" deadline=$((SECONDS + 15))
  wait_for_text "$target" 'NORMAL fg=slot7 bg=slot0' "$output"
  while (( SECONDS < deadline )); do
    if [[ -s "$output/TuiTest02_latest.attrs" ]] && grep -Fq 'E5E5E5' "$output/TuiTest02_latest.attrs"; then break; fi
    sleep 0.05
  done
  if [[ ! -s "$output/TuiTest02_latest.attrs" ]] || ! grep -Fq 'E5E5E5' "$output/TuiTest02_latest.attrs"; then
    echo 'Timed out waiting for CtrlCore attribute snapshot' >&2
    return 1
  fi
  tmux -L "$SOCK" capture-pane -p -e -t "$target" > "$output/step0.ansi"
  tmux -L "$SOCK" capture-pane -p -t "$target" > "$output/step0.txt"
  cp "$output/TuiTest02_latest.attrs" "$output/step0.attrs"
  cp "$output/TuiTest02_latest.txt" "$output/TuiTest02_latest-screen.txt"
  tmux -L "$SOCK" send-keys -t "$target" q
}
tmux -L "$SOCK" new-session -d -s ncurses -x "$SIZE_X" -y "$SIZE_Y" "TERM=xterm-256color $OUT/ncurses-colors"
capture_ncurses
tmux -L "$SOCK" new-session -d -s ctrlcore -x "$SIZE_X" -y "$SIZE_Y" "cd $OUT/ctrlcore && TERM=xterm-256color UPP_TUI_DUMP_DIR=$OUT/ctrlcore UPP_TUI_DUMP_INTERVAL=50 $OUT/TuiTest02"
capture_ctrlcore
python3 "$ROOT/patches/tui-comparison/compare-color-attrs.py" "$OUT"
printf 'Captures saved to %s at %sx%s; input sequence: q.\n' "$OUT" "$SIZE_X" "$SIZE_Y"
