#!/bin/bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
RUN_ID=${1:-mouse}
OUT="$ROOT/tmp/tui-comparison/$RUN_ID"
SOCK="tui-mouse-$$"
DISPLAY=:91
mkdir -p "$OUT/ncurses" "$OUT/ctrlcore"
command -v xdotool >/dev/null
xdpyinfo -display "$DISPLAY" >/dev/null
cleanup() {
  [[ -n ${XTERM_PID:-} ]] && kill "$XTERM_PID" 2>/dev/null || true
  tmux -L "$SOCK" kill-server 2>/dev/null || true
}
trap cleanup EXIT
tmux -L "$SOCK" new-session -d -s keeper -x 80 -y 25 'sleep 300'
tmux -L "$SOCK" set-option -g mouse on
tmux -L "$SOCK" set-option -g status off
cc "$ROOT/patches/tui-comparison/ncurses-dots-smoke.c" -o "$OUT/ncurses-dots" $(pkg-config --cflags --libs ncursesw)
uppbuilder --umk "$HOME/OuluBSD/UppBootstrap/bin/umk" --uppsrc-dir "$ROOT/staged/uppsrc" --mainconf TUI -a "$ROOT/staged/upptst" TuiTest01 -o "$OUT/TuiTest01"

wait_for_text() {
  local session=$1 expected=$2 capture=$3 deadline=$((SECONDS+10))
  while (( SECONDS < deadline )); do
    tmux -L "$SOCK" capture-pane -pt "$session" > "$capture" 2>/dev/null || true
    if grep -Fq 'dots parity smoke test' "$capture" && grep -Fq "$expected" "$capture"; then return 0; fi
    sleep 0.05
  done
  echo "Timed out waiting for probe readiness: $session ($expected)" >&2
  return 1
}
wait_report() {
  local report=$1 deadline=$((SECONDS+2))
  while (( SECONDS < deadline )); do [[ -s "$report" ]] && return 0; sleep 0.025; done
  return 1
}
run_mouse_case() {
  local session=$1 side=$2 command=$3 report="$OUT/$2/mouse-report.txt" title="tui-mouse-$RUN_ID-$2" wid
  : > "$OUT/$side/ready-screen.txt"
  : > "$report"
  tmux -L "$SOCK" new-session -d -s "$session" -x 80 -y 25 "$command"
  DISPLAY="$DISPLAY" xterm -title "$title" -T "$title" -geometry 80x25+20+20 -fn 9x15 -e tmux -L "$SOCK" attach -t "$session" >/dev/null 2>&1 &
  XTERM_PID=$!
  local deadline=$((SECONDS+10))
  while (( SECONDS < deadline )); do
    wid=$(DISPLAY="$DISPLAY" xdotool search --name "^$title$" 2>/dev/null | head -1 || true)
    [[ -n "$wid" ]] && break
    sleep 0.05
  done
  [[ -n "${wid:-}" ]] || { echo "xterm window did not appear: $title" >&2; return 1; }
  wait_for_text "$session" 'mouse: none' "$OUT/$side/ready-screen.txt"
  deadline=$((SECONDS+10))
  while (( SECONDS < deadline )); do
    if tmux -L "$SOCK" list-clients -F '#{client_session}' | grep -Fxq "$session"; then break; fi
    sleep 0.05
  done
  tmux -L "$SOCK" list-clients -F '#{client_session}' | grep -Fxq "$session" || { echo "xterm has not attached to $session" >&2; return 1; }
  DISPLAY="$DISPLAY" xdotool windowfocus --sync "$wid"
  # Calibrated against raw SGR and ncurses/TUI reports: client pixel (100,100) -> cell x=10,y=6.
  DISPLAY="$DISPLAY" xdotool mousemove --window "$wid" 100 100
  DISPLAY="$DISPLAY" xdotool mousedown 1
  local phase=press
  if ! wait_report "$report"; then
    phase=release-click
    DISPLAY="$DISPLAY" xdotool mouseup 1
    wait_report "$report" || { tmux -L "$SOCK" capture-pane -pt "$session" > "$OUT/$side/timeout-screen.txt" 2>/dev/null || true; echo "$side emitted no supported button event" >&2; return 1; }
  else
    DISPLAY="$DISPLAY" xdotool mouseup 1
  fi
  tmux -L "$SOCK" capture-pane -pt "$session" > "$OUT/$side/screen.txt"
  printf 'event_phase=%s\nclient_pixel=100,100\nexpected_pane_cell=10,6\n' "$phase" > "$OUT/$side/injection.txt"
  tmux -L "$SOCK" send-keys -t "$session" q || true
  kill "$XTERM_PID" 2>/dev/null || true
  wait "$XTERM_PID" 2>/dev/null || true
  XTERM_PID=
}
run_mouse_case ncurses ncurses "MOUSE_REPORT=$OUT/ncurses/mouse-report.txt TERM=xterm-256color $OUT/ncurses-dots"
run_mouse_case ctrlcore ctrlcore "cd $OUT/ctrlcore && MOUSE_REPORT=$OUT/ctrlcore/mouse-report.txt TERM=xterm-256color UPP_TUI_DUMP=0 $OUT/TuiTest01"
python3 - "$OUT" <<'PY'
import re,sys
from pathlib import Path
root=Path(sys.argv[1]); reports={}
for side in ('ncurses','ctrlcore'):
    report=(root/side/'mouse-report.txt').read_text().strip()
    m=re.fullmatch(r'event=([^ ]+) x=(\d+) y=(\d+)',report)
    if not m: raise SystemExit(f'bad {side} report: {report!r}')
    reports[side]=m.groups()
    if reports[side][1:] != ('10','6'):
        raise SystemExit(f'{side} coordinate mismatch: {report}')
print('ncurses:',(root/'ncurses/mouse-report.txt').read_text().strip())
print('CtrlCore:',(root/'ctrlcore/mouse-report.txt').read_text().strip())
print('coordinate parity: x=10 y=6')
PY
