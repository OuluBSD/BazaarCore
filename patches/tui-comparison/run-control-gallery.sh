#!/bin/bash
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
CASE=${TUI_CONTROL_CASE:-menubar}
RUN_ID=${1:-gallery-$(date -u +%Y%m%dT%H%M%SZ)}
if [[ ! "$RUN_ID" =~ ^[A-Za-z0-9._-]+$ ]]; then
	echo "run-id must contain only letters, digits, dot, underscore or dash" >&2
	exit 2
fi
if [[ "$CASE" != menubar && "$CASE" != button && "$CASE" != label && "$CASE" != forms && "$CASE" != calendar && "$CASE" != docedit && "$CASE" != splitter && "$CASE" != frame ]]; then
	echo "Unsupported TUI_CONTROL_CASE=$CASE; supported cases are menubar, button, label, forms, calendar, docedit, and splitter" >&2
	exit 2
fi

OUT="$ROOT/tmp/tui-comparison/$RUN_ID"
BUILD="$OUT/build"
SOURCE="$ROOT/patches/tui-comparison/TuiControlGallery"
STAGED="$ROOT/staged/upptst/TuiControlGallery"
SIZE_X=80
SIZE_Y=25
PALETTE=(000000 CD0000 00CD00 CDCD00 0000EE CD00CD 00CDCD E5E5E5 7F7F7F FF0000 00FF00 FFFF00 5C5CFF FF00FF 00FFFF FFFFFF)
SOCKS=()
XTERM_PIDS=()
DISPLAY_NAME=${DISPLAY:-:107}

cleanup_all() {
	for pid in "${XTERM_PIDS[@]}"; do kill "$pid" 2>/dev/null || true; done
	for sock in "${SOCKS[@]}"; do tmux -L "$sock" kill-server 2>/dev/null || true; done
}
trap cleanup_all EXIT

mkdir -p "$BUILD" "$ROOT/staged/upptst"
rm -rf "$STAGED"
cp -a "$SOURCE" "$STAGED"
if [[ "$CASE" == menubar ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-menu-case.c" -o "$BUILD/ncurses-menu-case" $(pkg-config --cflags --libs ncursesw menuw)
elif [[ "$CASE" == frame ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-frame-case.c" -o "$BUILD/ncurses-frame-case" $(pkg-config --cflags --libs ncursesw)
elif [[ "$CASE" == button ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-button-case.c" -o "$BUILD/ncurses-button-case" $(pkg-config --cflags --libs ncursesw)
elif [[ "$CASE" == label ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-label-case.c" -o "$BUILD/ncurses-label-case" $(pkg-config --cflags --libs ncursesw)
elif [[ "$CASE" == forms ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-form-controls-case.c" -o "$BUILD/ncurses-form-controls-case" $(pkg-config --cflags --libs ncursesw formw)
elif [[ "$CASE" == calendar ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-calendar-case.c" -o "$BUILD/ncurses-calendar-case" $(pkg-config --cflags --libs ncursesw)
elif [[ "$CASE" == docedit ]]; then
	cc "$ROOT/patches/tui-comparison/ncurses-docedit-case.c" -o "$BUILD/ncurses-docedit-case" $(pkg-config --cflags --libs ncursesw)
else
	command -v xterm >/dev/null
	command -v xdotool >/dev/null
	command -v xdpyinfo >/dev/null
	xdpyinfo -display "$DISPLAY_NAME" >/dev/null
	cc "$ROOT/patches/tui-comparison/ncurses-splitter-case.c" -o "$BUILD/ncurses-splitter-case" $(pkg-config --cflags --libs ncursesw)
fi
uppbuilder --umk "$HOME/OuluBSD/UppBootstrap/bin/umk" --uppsrc-dir "$ROOT/staged/uppsrc" --mainconf TUI -a "$ROOT/staged/upptst" TuiControlGallery -o "$BUILD/TuiControlGallery"

write_palette() {
	local output=$1 sock=$2
	{
		printf '{\n  "source": "tmux show-window-options -g pane-colours[]",\n  "palette": {\n'
		for i in "${!PALETTE[@]}"; do
			local comma=,
			(( i == 15 )) && comma=
			local value
			value=$(tmux -L "$sock" show-window-options -gv "pane-colours[$i]")
			printf '    "%d": "%s"%s\n' "$i" "$value" "$comma"
		done
		printf '  },\n  "default_fg_palette_index": 7,\n  "default_bg_palette_index": 0\n}\n'
	} > "$output/palette.json"
}

wait_stable_marker() {
	local sock=$1 target=$2 output=$3 marker=$4 deadline=$((SECONDS + 15)) stable=0
	while (( SECONDS < deadline )); do
		tmux -L "$sock" capture-pane -p -e -t "$target" > "$output/.current.ansi" 2>/dev/null || true
		if grep -Fq "$marker" "$output/.current.ansi" && cmp -s "$output/.current.ansi" "$output/.previous.ansi" 2>/dev/null; then
			((stable += 1))
			if (( stable >= 2 )); then return 0; fi
		else
			stable=0
		fi
		cp "$output/.current.ansi" "$output/.previous.ansi"
		sleep 0.05
	done
	echo "Timed out waiting for stable marker '$marker' in $target" >&2
	cat "$output/.current.ansi" >&2 || true
	return 1
}

capture_ctrl_dump() {
	local output=$1 step=$2 marker=$3 deadline=$((SECONDS + 15))
	local txt1="$output/.snapshot-1.txt" txt2="$output/.snapshot-2.txt"
	local attrs1="$output/.snapshot-1.attrs" attrs2="$output/.snapshot-2.attrs"
	while (( SECONDS < deadline )); do
		cp "$output/TuiControlGallery_latest.txt" "$txt1" 2>/dev/null || true
		cp "$output/TuiControlGallery_latest.attrs" "$attrs1" 2>/dev/null || true
		if [[ -s "$txt1" && -s "$attrs1" ]] && grep -Fq "$marker" "$txt1"; then
			sleep 0.05
			cp "$output/TuiControlGallery_latest.txt" "$txt2" 2>/dev/null || true
			cp "$output/TuiControlGallery_latest.attrs" "$attrs2" 2>/dev/null || true
			if [[ -s "$txt2" && -s "$attrs2" ]] && grep -Fq "$marker" "$txt2" && cmp -s "$txt1" "$txt2" && cmp -s "$attrs1" "$attrs2"; then
				cp "$txt2" "$output/step$step.dump.txt"
				cp "$attrs2" "$output/step$step.attrs"
				rm -f "$txt1" "$txt2" "$attrs1" "$attrs2"
				return 0
			fi
		fi
		sleep 0.05
	done
	rm -f "$txt1" "$txt2" "$attrs1" "$attrs2"
	echo "Timed out waiting for a byte-stable CtrlCore dump with marker '$marker'" >&2
	return 1
}

wait_label_ctrl_cursor() {
	local sock=$1 target=$2 step=$3 deadline=$((SECONDS + 15)) expected actual
	if (( step == 0 )); then expected='cursor=0,0 visible=0'; else expected='cursor=18,3 visible=1'; fi
	while (( SECONDS < deadline )); do
		actual=$(tmux -L "$sock" display-message -p -t "$target" 'cursor=#{cursor_x},#{cursor_y} visible=#{cursor_flag}')
		if [[ "$actual" == "$expected" ]]; then return 0; fi
		sleep 0.05
	done
	echo "Timed out waiting for Label caret '$expected'; last cursor was '$actual'" >&2
	return 1
}

wait_stable_cursor() {
	local sock=$1 target=$2 deadline=$((SECONDS + 15)) cursor previous=
	local stable=0
	while (( SECONDS < deadline )); do
		cursor=$(tmux -L "$sock" display-message -p -t "$target" 'cursor=#{cursor_x},#{cursor_y}')
		if [[ "$cursor" == "$previous" ]]; then
			((stable += 1))
			if (( stable >= 2 )); then return 0; fi
		else
			previous=$cursor
			stable=0
		fi
		sleep 0.05
	done
	echo "Timed out waiting for stable pane cursor in $target; last cursor was '$cursor'" >&2
	return 1
}

wait_forms_cursor() {
	local sock=$1 target=$2 step=$3 deadline=$((SECONDS + 15)) expected actual
	if (( step == 0 )); then
		if [[ "$target" == ncurses ]]; then expected='cursor=1,1'; else expected='cursor=0,0'; fi
	elif (( step == 1 )); then expected='cursor=15,3'
	elif (( step == 2 )); then expected='cursor=18,3'
	elif (( step == 3 )); then expected='cursor=17,3'
	elif (( step == 4 )); then expected='cursor=15,6'
	elif (( step == 5 )); then expected='cursor=17,6'
	else return 0
	fi
	while (( SECONDS < deadline )); do
		actual=$(tmux -L "$sock" display-message -p -t "$target" 'cursor=#{cursor_x},#{cursor_y}')
		if [[ "$actual" == "$expected" ]]; then return 0; fi
		sleep 0.05
	done
	echo "Timed out waiting for $target form cursor '$expected'; last cursor was '$actual'" >&2
	return 1
}

capture_state() {
	local sock=$1 target=$2 output=$3 step=$4 marker=$5
	wait_stable_marker "$sock" "$target" "$output" "$marker"
	if [[ "$target" == ctrlcore ]]; then capture_ctrl_dump "$output" "$step" "$marker"; fi
	if [[ "$CASE" == label && "$target" == ctrlcore ]]; then wait_label_ctrl_cursor "$sock" "$target" "$step"; fi
	if [[ "$CASE" == forms ]]; then wait_forms_cursor "$sock" "$target" "$step"; fi
	tmux -L "$sock" capture-pane -p -e -t "$target" > "$output/step$step.ansi"
	tmux -L "$sock" capture-pane -p -t "$target" > "$output/step$step.txt"
	if [[ "$target" == ctrlcore ]]; then
		if [[ "$CASE" != forms ]]; then
			cp "$output/TuiControlGallery_latest.attrs" "$output/step$step.attrs"
			cp "$output/TuiControlGallery_latest.txt" "$output/step$step.dump.txt"
		fi
	fi
	if [[ "$CASE" == label || "$CASE" == forms ]]; then
		if [[ "$CASE" == forms ]]; then
			if (( step <= 5 )); then
				tmux -L "$sock" display-message -p -t "$target" 'cursor=#{cursor_x},#{cursor_y}' > "$output/step$step.cursor.txt"
			else
				printf 'cursor=not-applicable\n' > "$output/step$step.cursor.txt"
			fi
		else
			tmux -L "$sock" display-message -p -t "$target" 'cursor=#{cursor_x},#{cursor_y} visible=#{cursor_flag}' > "$output/step$step.cursor.txt"
		fi
	fi
}

wait_geometry_pty() {
	local sock=$1 target=$2 expected=$3 output=$4 deadline=$((SECONDS + 15)) geometry tty
	while (( SECONDS < deadline )); do
		geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
		local pane_tty
		pane_tty=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_tty}')
		tty=$(stty -F "$pane_tty" size 2>/dev/null || true)
		if [[ "$geometry" == "$expected" && "$tty" == "${expected#*x} ${expected%x*}" ]]; then
			printf 'pane=%s pty_stty=%s\n' "$geometry" "$tty" >> "$output/resize-verification.txt"
			return 0
		fi
		sleep 0.05
	done
	echo "Timed out waiting for $target pane=$expected and matching PTY; got pane=$geometry stty=$tty" >&2
	return 1
}

wait_for_client() {
	local sock=$1 target=$2 deadline=$((SECONDS + 15))
	while (( SECONDS < deadline )); do
		if tmux -L "$sock" list-clients -F '#{client_session}' | grep -Fxq "$target"; then return 0; fi
		sleep 0.05
	done
	echo "Timed out waiting for xterm to attach to tmux session $target" >&2
	return 1
}

wait_ctrl_mouse_delivery() {
	local output=$1 deadline=$((SECONDS + 3))
	while (( SECONDS < deadline )); do
		if [[ -f "$output/mouse-report.txt" ]] && grep -q '^splitter_callback=LeftUp ' "$output/mouse-report.txt"; then
			cat "$output/mouse-report.txt"
			return 0
		fi
		sleep 0.05
	done
	cat "$output/mouse-report.txt" >&2 2>/dev/null || true
	if [[ -f "$output/mouse-report.txt" ]] && grep -q '^delivered=Up ' "$output/mouse-report.txt"; then
		echo "CtrlCore delivered the click outside Splitter; see $output/mouse-report.txt" >&2
	else
		echo "No CtrlCore MouseHook LeftDown/LeftUp reached the app within 3s; see $output/mouse-report.txt" >&2
	fi
	return 1
}

wait_ncurses_drag_motion() {
	local output=$1 deadline=$((SECONDS + 3))
	while (( SECONDS < deadline )); do
		if [[ -f "$output/mouse-report.txt" ]] && grep -q '^event=BUTTON1_MOVED ' "$output/mouse-report.txt"; then
			return 0
		fi
		sleep 0.05
	done
	cat "$output/mouse-report.txt" >&2 2>/dev/null || true
	echo "ncurses did not report BUTTON1_MOVED within 3s" >&2
	return 1
}

wait_motion_diagnostic() {
	local target=$1 output=$2 deadline=$((SECONDS + 3)) found=0
	while (( SECONDS < deadline )); do
		if [[ "$target" == ncurses ]] && grep -q '^event=BUTTON1_MOVED ' "$output/mouse-report.txt" 2>/dev/null; then found=1; break; fi
		if [[ "$target" == ctrlcore ]] && grep -q '^delivered=Motion ' "$output/mouse-report.txt" 2>/dev/null; then found=1; break; fi
		sleep 0.05
	done
	if (( found )); then echo 'motion=observed' > "$output/motion-wait.txt"; else echo 'motion=not-observed-within-3s' > "$output/motion-wait.txt"; fi
	cat "$output/mouse-report.txt" >> "$output/motion-wait.txt" 2>/dev/null || true
}

drive_splitter_side() {
	local sock=$1 target=$2 output=$3 command=$4 index=$5
	local title="tui-split-${RUN_ID}-${index}-${target}" wid="" deadline
	local trace_dir="$OUT/mode-traces/replay-$index"
	mkdir -p "$trace_dir"
	tmux -L "$sock" new-session -d -s "$target" -x 80 -y 25 "bash --noprofile --norc"
	tmux -L "$sock" pipe-pane -o -t "$target" "cat > '$trace_dir/$target.pane-stream.raw'"
	tmux -L "$sock" send-keys -l -t "$target" "$command"
	tmux -L "$sock" send-keys -t "$target" Enter
	DISPLAY="$DISPLAY_NAME" xterm -title "$title" -T "$title" -geometry 80x25+20+20 -fn 9x15 -e tmux -L "$sock" attach -t "$target" >/dev/null 2>&1 &
	XTERM_PIDS+=("$!")
	wid=""
	deadline=$((SECONDS + 15))
	while (( SECONDS < deadline )); do
		wid=$(DISPLAY="$DISPLAY_NAME" xdotool search --name "^$title$" 2>/dev/null | head -1 || true)
		[[ -n "$wid" ]] && break
		sleep 0.05
	done
	[[ -n "$wid" ]] || { echo "xterm window did not appear: $title" >&2; return 1; }
	wait_for_client "$sock" "$target"
	local marker0='SPLITTER step=0 mode=basic screen=80x25 drag=idle split=40'
	local marker1='SPLITTER step=1 mode=advanced screen=80x25 drag=idle split=40'
	local marker2='SPLITTER step=2 mode=advanced screen=80x25 drag=finished split=50'
	local marker3='SPLITTER step=3 mode=advanced screen=100x30 drag=finished split=63'
	capture_state "$sock" "$target" "$output" 0 "$marker0"
	tmux -L "$sock" send-keys -t "$target" a
	capture_state "$sock" "$target" "$output" 1 "$marker1"
	DISPLAY="$DISPLAY_NAME" xdotool windowfocus --sync "$wid"
	DISPLAY="$DISPLAY_NAME" xdotool mousemove --sync --window "$wid" 366 166
	DISPLAY="$DISPLAY_NAME" xdotool mousedown 1
	if [[ "$target" != ctrlcore ]]; then
		wait_stable_marker "$sock" "$target" "$output" 'SPLITTER step=1 mode=advanced screen=80x25 drag=armed split=40'
	fi
	DISPLAY="$DISPLAY_NAME" xdotool mousemove --sync --window "$wid" 456 166
	if [[ "${TUI_SPLITTER_MOTION_DIAG:-0}" == 1 ]]; then
		wait_motion_diagnostic "$target" "$output"
	elif [[ "$target" == ctrlcore ]]; then
		wait_stable_marker "$sock" "$target" "$output" 'SPLITTER step=1 mode=advanced screen=80x25 drag=moving split=50'
	else
		wait_ncurses_drag_motion "$output"
	fi
	DISPLAY="$DISPLAY_NAME" xdotool mouseup 1
	if [[ "${TUI_SPLITTER_MOTION_DIAG:-0}" == 1 ]]; then
		tmux -L "$sock" capture-pane -p -e -t "$target" > "$output/motion-final.ansi"
		tmux -L "$sock" capture-pane -p -t "$target" > "$output/motion-final.txt"
		tmux -L "$sock" send-keys -t "$target" q
		kill "${XTERM_PIDS[-1]}" 2>/dev/null || true
		wait "${XTERM_PIDS[-1]}" 2>/dev/null || true
		unset 'XTERM_PIDS[-1]'
		return 0
	fi
	if [[ "$target" == ctrlcore ]]; then wait_ctrl_mouse_delivery "$output"; fi
	capture_state "$sock" "$target" "$output" 2 "$marker2"
	tmux -L "$sock" resize-window -t "$target" -x 100 -y 30
	wait_geometry_pty "$sock" "$target" 100x30 "$output"
	capture_state "$sock" "$target" "$output" 3 "$marker3"
	{
		printf 'keys=a,q\n'
		printf 'drag_start_client_pixel=366,166 pane_cell=40,10\n'
		printf 'drag_end_client_pixel=456,166 pane_cell=50,10\n'
		printf 'tmux_resize_window=100x30 target_grid=100x30\n'
	} > "$output/input.txt"
	tmux -L "$sock" send-keys -t "$target" q
	kill "${XTERM_PIDS[-1]}" 2>/dev/null || true
	wait "${XTERM_PIDS[-1]}" 2>/dev/null || true
	unset 'XTERM_PIDS[-1]'
}

drive_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local markers=(
		'MENUBAR step=0 state=closed selected=none'
		'MENUBAR step=1 state=menubar-focused selected=none'
		'MENUBAR step=2 state=open selected=Open'
		'MENUBAR step=3 state=open selected=Save'
		'MENUBAR step=4 state=dismissed selected=none'
	)
	local ctrl_markers=(
		'MENUBAR step=0 state=closed selected=none'
		'MENUBAR step=1 state=menubar-focused selected=none'
		'MENUBAR step=2 state=open selected=none'
		'MENUBAR step=3 state=open selected=Open'
		'MENUBAR step=4 state=dismissed selected=none'
	)
	if [[ "$target" == ctrlcore ]]; then markers=("${ctrl_markers[@]}"); fi
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "${markers[0]}"
	local keys=(F10 Down Down Escape)
	for i in 0 1 2 3; do
		tmux -L "$sock" send-keys -t "$target" "${keys[$i]}"
		capture_state "$sock" "$target" "$output" "$((i + 1))" "${markers[$((i + 1))]}"
	done
	tmux -L "$sock" send-keys -t "$target" q
	printf 'F10, Down, Down, Escape, q\n' > "$output/input.txt"
}

drive_button_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local marker0='BUTTON s=0 target=Action state=normal sel=Other run=0 dis=0'
	local marker1='BUTTON s=1 target=Action state=focused sel=Action run=0 dis=0'
	local marker2='BUTTON s=2 target=Action state=activated sel=Action run=1 dis=0'
	local marker3='BUTTON s=3 target=Action state=disabled sel=Other run=1 dis=1'
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "$marker0"
	tmux -L "$sock" send-keys -t "$target" Tab
	capture_state "$sock" "$target" "$output" 1 "$marker1"
	tmux -L "$sock" send-keys -t "$target" Enter
	capture_state "$sock" "$target" "$output" 2 "$marker2"
	tmux -L "$sock" send-keys -t "$target" d
	capture_state "$sock" "$target" "$output" 3 "$marker3"
	tmux -L "$sock" send-keys -t "$target" q
	printf 'Tab, Enter, d, q\n' > "$output/input.txt"
}

drive_label_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local marker0='LABEL s=0 focus=anchor key=hidden box=Details'
	local marker1='LABEL s=1 focus=Name key=visible box=Details'
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "$marker0"
	tmux -L "$sock" send-keys -t "$target" M-n
	capture_state "$sock" "$target" "$output" 1 "$marker1"
	tmux -L "$sock" send-keys -t "$target" q
	printf 'M-n, q\n' > "$output/input.txt"
}

drive_forms_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local markers=(
		'FORM s=0 focus=anchor name=- count=- option=0'
		'FORM s=1 focus=Name name=- count=- option=0'
		'FORM s=2 focus=Name name=Ada count=- option=0'
		'FORM s=3 focus=Name name=Ada count=- option=0'
		'FORM s=4 focus=Count name=Ada count=- option=0'
		'FORM s=5 focus=Count name=Ada count=42 option=0'
		'FORM s=6 focus=Option name=Ada count=42 option=0'
		'FORM s=7 focus=Option name=Ada count=42 option=1'
		'FORM s=8 focus=Option name=Ada count=42 option=0'
	)
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "${markers[0]}"
	tmux -L "$sock" send-keys -t "$target" Tab
	capture_state "$sock" "$target" "$output" 1 "${markers[1]}"
	tmux -L "$sock" send-keys -l -t "$target" Ada
	capture_state "$sock" "$target" "$output" 2 "${markers[2]}"
	tmux -L "$sock" send-keys -t "$target" Left
	capture_state "$sock" "$target" "$output" 3 "${markers[3]}"
	tmux -L "$sock" send-keys -t "$target" Tab
	capture_state "$sock" "$target" "$output" 4 "${markers[4]}"
	tmux -L "$sock" send-keys -l -t "$target" 42
	capture_state "$sock" "$target" "$output" 5 "${markers[5]}"
	tmux -L "$sock" send-keys -t "$target" Tab
	capture_state "$sock" "$target" "$output" 6 "${markers[6]}"
	tmux -L "$sock" send-keys -t "$target" Space
	capture_state "$sock" "$target" "$output" 7 "${markers[7]}"
	tmux -L "$sock" send-keys -t "$target" Space
	capture_state "$sock" "$target" "$output" 8 "${markers[8]}"
	tmux -L "$sock" send-keys -t "$target" q
	printf 'Tab, Ada, Left, Tab, 42, Tab, Space, Space, q\n' > "$output/input.txt"
}

drive_frame_side() {
 local sock=$1 target=$2 output=$3 command=$4
 tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
 local geometry
 geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
 [[ "$geometry" == "${SIZE_X}x${SIZE_Y}" ]] || return 1
 capture_state "$sock" "$target" "$output" 0 'FRAME s=0'
 tmux -L "$sock" send-keys -t "$target" q
 printf 'q\n' > "$output/input.txt"
}

drive_calendar_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local markers=(
		'CAL s=0 date=2026-06-15 month=2026-06 selected=15'
		'CAL s=1 date=2026-07-15 month=2026-07 selected=15'
		'CAL s=2 date=2026-07-18 month=2026-07 selected=18'
	)
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "${markers[0]}"
	tmux -L "$sock" send-keys -t "$target" PageDown
	capture_state "$sock" "$target" "$output" 1 "${markers[1]}"
	tmux -L "$sock" send-keys -t "$target" Right
	capture_state "$sock" "$target" "$output" 2 "${markers[2]}"
	tmux -L "$sock" send-keys -t "$target" q
	printf 'PageDown, Right, q\n' > "$output/input.txt"
}

drive_docedit_side() {
	local sock=$1 target=$2 output=$3 command=$4
	local markers=('DOC s=0' 'DOC s=1' 'DOC s=2' 'DOC s=3' 'DOC s=4')
	tmux -L "$sock" new-session -d -s "$target" -x "$SIZE_X" -y "$SIZE_Y" "$command"
	local geometry
	geometry=$(tmux -L "$sock" display-message -p -t "$target" '#{pane_width}x#{pane_height}')
	if [[ "$geometry" != "${SIZE_X}x${SIZE_Y}" ]]; then
		echo "$target pane geometry is $geometry, expected ${SIZE_X}x${SIZE_Y}" >&2
		return 1
	fi
	capture_state "$sock" "$target" "$output" 0 "${markers[0]}"
	for i in {1..5}; do
		tmux -L "$sock" send-keys -t "$target" Right
		wait_stable_marker "$sock" "$target" "$output" "DOC s=0 pos=$i "
	done
	tmux -L "$sock" send-keys -t "$target" Right
	wait_stable_marker "$sock" "$target" "$output" 'DOC s=1 pos=6 '
	capture_state "$sock" "$target" "$output" 1 "${markers[1]}"
	tmux -L "$sock" send-keys -t "$target" '!'
	capture_state "$sock" "$target" "$output" 2 "${markers[2]}"
	tmux -L "$sock" send-keys -t "$target" Down
	capture_state "$sock" "$target" "$output" 3 "${markers[3]}"
	tmux -L "$sock" send-keys -t "$target" PageDown
	wait_stable_marker "$sock" "$target" "$output" 'DOC s=4 '
	tmux -L "$sock" send-keys -t "$target" PageDown
	capture_state "$sock" "$target" "$output" 4 "${markers[4]}"
	tmux -L "$sock" send-keys -t "$target" q
	printf 'Right x6, !, Down, PageDown x2, q\n' > "$output/input.txt"
}

run_replay() {
	local replay=$1 index=$2
	local sock="tui-gallery-$$-$index"
	local nc_out="$replay/ncurses" cc_out="$replay/ctrlcore"
	mkdir -p "$nc_out" "$cc_out"
	SOCKS+=("$sock")
	tmux -L "$sock" new-session -d -s keeper -x "$SIZE_X" -y "$SIZE_Y" "sleep 300"
	tmux -L "$sock" set-option -g status off
	tmux -L "$sock" set-option -g window-size manual
	if [[ "$CASE" == splitter ]]; then tmux -L "$sock" set-option -g mouse on; fi
	for i in "${!PALETTE[@]}"; do tmux -L "$sock" set-option -gw "pane-colours[$i]" "#${PALETTE[$i]}"; done
	write_palette "$replay" "$sock"
	if [[ "$CASE" == menubar ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "$CASE",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
  "input": ["F10", "Down", "Down", "Escape", "q"],
  "states": [
    {"ncurses_marker": "MENUBAR step=0 state=closed selected=none", "ctrlcore_marker": "MENUBAR step=0 state=closed selected=none", "ncurses_selected": "none", "ctrlcore_selected": "none"},
    {"ncurses_marker": "MENUBAR step=1 state=menubar-focused selected=none", "ctrlcore_marker": "MENUBAR step=1 state=menubar-focused selected=none", "ncurses_selected": "none", "ctrlcore_selected": "none"},
    {"ncurses_marker": "MENUBAR step=2 state=open selected=Open", "ctrlcore_marker": "MENUBAR step=2 state=open selected=none", "ncurses_selected": "Open", "ctrlcore_selected": "none"},
    {"ncurses_marker": "MENUBAR step=3 state=open selected=Save", "ctrlcore_marker": "MENUBAR step=3 state=open selected=Open", "ncurses_selected": "Save", "ctrlcore_selected": "Open"},
    {"ncurses_marker": "MENUBAR step=4 state=dismissed selected=none", "ctrlcore_marker": "MENUBAR step=4 state=dismissed selected=none", "ncurses_selected": "none", "ctrlcore_selected": "none"}
  ],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 20, "height": 6},
  "sample_texts": ["File", "Edit", "Open", "Save", "Exit", "Undo", "Redo"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=menubar LC_ALL=C $BUILD/ncurses-menu-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=menubar UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == button ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "button",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
  "input": ["Tab", "Enter", "d", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 20, "height": 11},
  "states": [
    {"ncurses_marker":"BUTTON s=0 target=Action state=normal sel=Other run=0 dis=0","ctrlcore_marker":"BUTTON s=0 target=Action state=normal sel=Other run=0 dis=0","selected":"Other","target_state":"normal","activated":false,"disabled":false},
    {"ncurses_marker":"BUTTON s=1 target=Action state=focused sel=Action run=0 dis=0","ctrlcore_marker":"BUTTON s=1 target=Action state=focused sel=Action run=0 dis=0","selected":"Action","target_state":"focused","activated":false,"disabled":false},
    {"ncurses_marker":"BUTTON s=2 target=Action state=activated sel=Action run=1 dis=0","ctrlcore_marker":"BUTTON s=2 target=Action state=activated sel=Action run=1 dis=0","selected":"Action","target_state":"activated","activated":true,"disabled":false},
    {"ncurses_marker":"BUTTON s=3 target=Action state=disabled sel=Other run=1 dis=1","ctrlcore_marker":"BUTTON s=3 target=Action state=disabled sel=Other run=1 dis=1","selected":"Other","target_state":"disabled","activated":true,"disabled":true}
  ],
  "sample_texts": ["Other", "Action"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=button LC_ALL=C $BUILD/ncurses-button-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=button UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_button_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_button_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == label ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "label",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
  "input": ["M-n", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 54, "height": 16},
  "states": [
    {"ncurses_marker":"LABEL s=0 focus=anchor key=hidden box=Details","ctrlcore_marker":"LABEL s=0 focus=anchor key=hidden box=Details","focus":"anchor","key_visible":false},
    {"ncurses_marker":"LABEL s=1 focus=Name key=visible box=Details","ctrlcore_marker":"LABEL s=1 focus=Name key=visible box=Details","focus":"Name","key_visible":true}
  ],
  "sample_texts": ["Name:", "Ada", "Centered", "Details", "inside"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=label LC_ALL=C $BUILD/ncurses-label-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=label UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_label_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_label_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == forms ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "forms",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
  "input": ["Tab", "Ada", "Left", "Tab", "42", "Tab", "Space", "Space", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 50, "height": 12},
  "states": [
    {"ncurses_marker":"FORM s=0 focus=anchor name=- count=- option=0","ctrlcore_marker":"FORM s=0 focus=anchor name=- count=- option=0","focus":"anchor","option":0},
    {"ncurses_marker":"FORM s=1 focus=Name name=- count=- option=0","ctrlcore_marker":"FORM s=1 focus=Name name=- count=- option=0","focus":"Name","option":0},
    {"ncurses_marker":"FORM s=2 focus=Name name=Ada count=- option=0","ctrlcore_marker":"FORM s=2 focus=Name name=Ada count=- option=0","focus":"Name","option":0},
    {"ncurses_marker":"FORM s=3 focus=Name name=Ada count=- option=0","ctrlcore_marker":"FORM s=3 focus=Name name=Ada count=- option=0","focus":"Name","option":0},
    {"ncurses_marker":"FORM s=4 focus=Count name=Ada count=- option=0","ctrlcore_marker":"FORM s=4 focus=Count name=Ada count=- option=0","focus":"Count","option":0},
    {"ncurses_marker":"FORM s=5 focus=Count name=Ada count=42 option=0","ctrlcore_marker":"FORM s=5 focus=Count name=Ada count=42 option=0","focus":"Count","option":0},
    {"ncurses_marker":"FORM s=6 focus=Option name=Ada count=42 option=0","ctrlcore_marker":"FORM s=6 focus=Option name=Ada count=42 option=0","focus":"Option","option":0},
    {"ncurses_marker":"FORM s=7 focus=Option name=Ada count=42 option=1","ctrlcore_marker":"FORM s=7 focus=Option name=Ada count=42 option=1","focus":"Option","option":1},
    {"ncurses_marker":"FORM s=8 focus=Option name=Ada count=42 option=0","ctrlcore_marker":"FORM s=8 focus=Option name=Ada count=42 option=0","focus":"Option","option":0}
  ],
  "sample_texts": ["Name:", "Ada", "Count:", "42", "Enable"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=forms LC_ALL=C $BUILD/ncurses-form-controls-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=forms UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_forms_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_forms_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == frame ]]; then
 cat > "$replay/case.json" <<JSON
{"case":"frame","screen":{"width":$SIZE_X,"height":$SIZE_Y},"input":["q"],"default_fg_palette_index":7,"default_bg_palette_index":0,"application":"TuiControlGallery","control_region":{"x":0,"y":0,"width":70,"height":20},"states":[{"marker":"FRAME s=0"}],"sample_texts":["NULL","INSET","OUTSET","ASYM"]}
JSON
 local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=frame LC_ALL=C $BUILD/ncurses-frame-case"
 local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=frame UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
 drive_frame_side "$sock" ncurses "$nc_out" "$nc_cmd"
 drive_frame_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == calendar ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "calendar",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
  "input": ["PageDown", "Right", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 54, "height": 18},
  "states": [
    {"ncurses_marker":"CAL s=0 date=2026-06-15 month=2026-06 selected=15","ctrlcore_marker":"CAL s=0 date=2026-06-15 month=2026-06 selected=15","selected":"15","month":"June 2026"},
    {"ncurses_marker":"CAL s=1 date=2026-07-15 month=2026-07 selected=15","ctrlcore_marker":"CAL s=1 date=2026-07-15 month=2026-07 selected=15","selected":"15","month":"July 2026"},
    {"ncurses_marker":"CAL s=2 date=2026-07-18 month=2026-07 selected=18","ctrlcore_marker":"CAL s=2 date=2026-07-18 month=2026-07 selected=18","selected":"18","month":"July 2026"}
  ],
  "sample_texts": ["June 2026", "July 2026", "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=calendar LC_ALL=C $BUILD/ncurses-calendar-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=calendar UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_calendar_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_calendar_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	elif [[ "$CASE" == docedit ]]; then
	cat > "$replay/case.json" <<JSON
{
  "case": "docedit",
  "screen": {"width": $SIZE_X, "height": $SIZE_Y},
	  "input": ["Right x6", "!", "Down", "PageDown x2", "q"],
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
  "application": "TuiControlGallery",
  "control_region": {"x": 0, "y": 0, "width": 60, "height": 18},
  "states": [
    {"marker":"DOC s=0", "description":"initial multiline document"},
    {"marker":"DOC s=1", "description":"caret moved six cells"},
    {"marker":"DOC s=2", "description":"insert !"},
    {"marker":"DOC s=3", "description":"move down to next paragraph"},
    {"marker":"DOC s=4", "description":"PageDown caret/scroll state"}
  ],
  "sample_texts": ["alpha beta", "gamma delta", "third line", "twelfth line"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=docedit LC_ALL=C $BUILD/ncurses-docedit-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=docedit UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_docedit_side "$sock" ncurses "$nc_out" "$nc_cmd"
		drive_docedit_side "$sock" ctrlcore "$cc_out" "$cc_cmd"
	else
		cat > "$replay/case.json" <<JSON
{
  "case": "splitter",
  "screen": {"initial": [80,25], "resized": [100,30]},
  "input": ["a", "mouse drag cell 40,10 to 50,10", "resize to 100x30", "q"],
  "application": "TuiControlGallery",
  "default_fg_palette_index": 7,
  "default_bg_palette_index": 0,
	  "control_regions": [{"x":0,"y":0,"width":80,"height":21},{"x":0,"y":0,"width":80,"height":21},{"x":0,"y":0,"width":80,"height":21},{"x":0,"y":0,"width":100,"height":26}],
  "states": [
    {"ncurses_marker":"SPLITTER step=0 mode=basic screen=80x25 drag=idle split=40","ctrlcore_marker":"SPLITTER step=0 mode=basic screen=80x25 drag=idle split=40"},
    {"ncurses_marker":"SPLITTER step=1 mode=advanced screen=80x25 drag=idle split=40","ctrlcore_marker":"SPLITTER step=1 mode=advanced screen=80x25 drag=idle split=40"},
    {"ncurses_marker":"SPLITTER step=2 mode=advanced screen=80x25 drag=finished split=50","ctrlcore_marker":"SPLITTER step=2 mode=advanced screen=80x25 drag=finished split=50"},
	    {"ncurses_marker":"SPLITTER step=3 mode=advanced screen=100x30 drag=finished split=63","ctrlcore_marker":"SPLITTER step=3 mode=advanced screen=100x30 drag=finished split=63"}
  ],
  "sample_texts": ["L-PLACEHOLDER", "R-PLACEHOLDER", "NEST-TOP", "WIDGET: EditString", "Button"]
}
JSON
		local nc_cmd="TERM=xterm-256color TUI_CONTROL_CASE=splitter MOUSE_REPORT=$nc_out/mouse-report.txt $BUILD/ncurses-splitter-case"
		local cc_cmd="cd $cc_out && TERM=xterm-256color TUI_CONTROL_CASE=splitter MOUSE_REPORT=$cc_out/mouse-report.txt UPP_TUI_DUMP_DIR=$cc_out UPP_TUI_DUMP_INTERVAL=50 $BUILD/TuiControlGallery"
		drive_splitter_side "$sock" ncurses "$nc_out" "$nc_cmd" "$index"
		drive_splitter_side "$sock" ctrlcore "$cc_out" "$cc_cmd" "$index"
	fi
	tmux -L "$sock" kill-server
	rm -f "$nc_out/.current.ansi" "$nc_out/.previous.ansi" "$cc_out/.current.ansi" "$cc_out/.previous.ansi"
	rm -f "$cc_out"/TuiControlGallery_frame_*.txt "$cc_out"/TuiControlGallery_frame_*.attrs
	rm -f "$cc_out"/TuiControlGallery_latest.* "$cc_out"/tuidump_TuiControlGallery_latest.*
}

rm -rf "$OUT/replay-1" "$OUT/replay-2" "$OUT/mode-traces"
run_replay "$OUT/replay-1" 1
if [[ "$CASE" == splitter && "${TUI_SPLITTER_MOTION_DIAG:-0}" == 1 ]]; then
	python3 "$OUT/mode-traces/replay-1" "$OUT/mouse-motion-diagnostic.txt" <<'PY'
from pathlib import Path
import re, sys
root=Path(sys.argv[1]); report=Path(sys.argv[2])
pattern=re.compile(rb'\x1b\[\?([0-9;]+)h')
lines=['TMUX PANE OUTPUT MODE TRACE']
for side in ('ncurses','ctrlcore'):
    path=root/f'{side}.pane-stream.raw'
    data=path.read_bytes() if path.exists() else b''
    modes=[]
    for match in pattern.finditer(data):
        value=match.group(1).decode('ascii','replace')
        if value not in modes: modes.append(value)
    lines.append(f'{side}: bytes={len(data)} DECSET_mouse_sequences={modes}')
(report).write_text('\n'.join(lines)+'\n')
print('\n'.join(lines))
PY
	echo "Bounded mouse-motion diagnostic saved under $OUT (no resize or replay comparison performed)."
	exit 0
fi
run_replay "$OUT/replay-2" 2
python3 - "$OUT/mode-traces" "$OUT/mouse-mode-trace-summary.txt" <<'PY'
from pathlib import Path
import re, sys
root=Path(sys.argv[1]); report=Path(sys.argv[2])
pattern=re.compile(rb'\x1b\[\?([0-9;]+)h')
lines=['NORMALIZED TMUX PANE MOUSE-MODE TRACE (raw streams are diagnostic-only, outside replay trees)']
for replay in ('replay-1','replay-2'):
    for side in ('ncurses','ctrlcore'):
        path=root/replay/f'{side}.pane-stream.raw'
        data=path.read_bytes() if path.exists() else b''
        modes=[]
        for match in pattern.finditer(data):
            value=match.group(1).decode('ascii','replace')
            if value not in modes: modes.append(value)
        lines.append(f'{replay} {side}: DECSET_mouse_sequences={modes}')
report.write_text('\n'.join(lines)+'\n')
print('\n'.join(lines))
PY
python3 "$ROOT/patches/tui-comparison/compare-attrs.py" "$OUT/replay-1" > "$OUT/replay-1/attribute-summary.txt"
python3 "$ROOT/patches/tui-comparison/compare-attrs.py" "$OUT/replay-2" > "$OUT/replay-2/attribute-summary.txt"
python3 - "$OUT" <<'PY'
from pathlib import Path
import difflib, json, shutil, sys

root = Path(sys.argv[1])
left = root / "replay-1"
right = root / "replay-2"
files_left = {p.relative_to(left).as_posix(): p for p in left.rglob("*") if p.is_file()}
files_right = {p.relative_to(right).as_posix(): p for p in right.rglob("*") if p.is_file()}
rows = ["REPLAY TREE COMPARISON", f"replay1_files={len(files_left)} replay2_files={len(files_right)}"]
for rel in sorted(files_left.keys() | files_right.keys()):
    if rel not in files_left or rel not in files_right:
        rows.append(f"DIFF {rel}: missing from {'replay-1' if rel not in files_left else 'replay-2'}")
    elif files_left[rel].read_bytes() != files_right[rel].read_bytes():
        rows.append(f"DIFF {rel}: byte content differs")
if len(rows) == 2:
    rows.append("BYTE_IDENTICAL: yes")
(root / "replay-tree-comparison.txt").write_text("\n".join(rows) + "\n")
print("\n".join(rows))
if len(rows) > 3 or "BYTE_IDENTICAL: yes" not in rows:
    raise SystemExit(1)
PY
if [[ "$CASE" == menubar ]]; then
	printf 'Paired MenuBar replay saved under %s (80x25; F10, Down, Down, Escape, q).\n' "$OUT"
elif [[ "$CASE" == button ]]; then
	printf 'Paired Button replay saved under %s (80x25; Tab, Enter, d, q).\n' "$OUT"
elif [[ "$CASE" == label ]]; then
	printf 'Paired Label/LabelBox replay saved under %s (80x25; M-n, q).\n' "$OUT"
elif [[ "$CASE" == forms ]]; then
	printf 'Paired EditString/EditInt/Option replay saved under %s (80x25; Tab, Ada, Left, Tab, 42, Tab, Space, Space, q).\n' "$OUT"
	elif [[ "$CASE" == calendar ]]; then
	printf 'Paired Calendar replay saved under %s (80x25; PageDown, Right, q).\n' "$OUT"
	elif [[ "$CASE" == docedit ]]; then
	printf 'Paired DocEdit replay saved under %s (80x25; Right x6, !, Down, PageDown x2, q).\n' "$OUT"
else
	printf 'Paired Splitter replay saved under %s (80x25 to 100x30; drag 40,10 to 50,10).\n' "$OUT"
fi
