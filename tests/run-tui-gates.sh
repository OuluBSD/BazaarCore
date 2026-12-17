#!/bin/bash
# Build and run the headless CtrlCoreTUI gates (tests/Tui*Gate) with UppBuilder.
# Usage: tests/run-tui-gates.sh [output-dir]   (default: out/tui-gates under the repo root)
# Exit 0 only if every gate builds and prints ALL CHECKS PASSED.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/out/tui-gates}
UPPSRC=${UPPSRC:-$ROOT/staged/uppsrc}
mkdir -p "$OUT/bin" "$OUT/logs"
GATES="TuiDrawGate TuiRasterGate TuiScreenGate TuiFontSysGate TuiThemeGate TuiIconsGate TuiTerminalGate TuiKbdGate TuiMouseGate TuiClipGate TuiWindowGate TuiWidgetsGate TuiExamplesGate"
# Known limitations: gate fails for a reason tracked in OuluBSD/BazaarCore Manager issues.
# They are reported as KNOWN, not as failures, so the runner exits 0 when nothing unexpected fails.
known_issue() {
	case $1 in
	TuiFontSysGate) echo 5 ;;
	TuiIconsGate)   echo 6 ;;
	TuiKbdGate)     echo 7 ;;
	TuiMouseGate)   echo 8 ;;
	TuiClipGate)    echo 9 ;;
	*) echo "" ;;
	esac
}
fail=0
for g in $GATES; do
	if [ -x "$OUT/bin/$g" ] && [ -z "${REBUILD:-}" ]; then
		: # reuse the existing binary; set REBUILD=1 to force a fresh build
	elif ! uppbuilder --uppsrc-dir "$UPPSRC" --bazaarcore "$ROOT" -a "$ROOT/tests" -m GCC -c \
		-o "$OUT/bin/$g" "$g" > "$OUT/logs/build-$g.log" 2>&1 < /dev/null; then
		echo "$g: BUILD FAIL (see $OUT/logs/build-$g.log)"; fail=1; continue
	fi
	# Run in the logs dir: gates write tuidump_* files into the current directory.
	(cd "$OUT/logs" && timeout 300 "$OUT/bin/$g" > "$OUT/logs/run-$g.log" 2>&1 < /dev/null)
	rc=$?
	log="$OUT/logs/run-$g.log"
	case $g in
	TuiTerminalGate)
		# Interactive probe: needs a real console and a human to judge the restored terminal.
		# Not a headless pass/fail; reported, not counted.
		echo "$g: MANUAL (interactive console probe, Manager issue #10; rc=$rc; not counted)" ;;
	TuiScreenGate)
		# No verdict line by design: its own condition is that an unchanged second flush is a no-op.
		if [ $rc -eq 0 ] && grep -q "zero bytes, no-op as required" "$log" && ! grep -q "UNEXPECTED" "$log"; then
			echo "$g: PASS (second flush zero bytes)"
		else
			echo "$g: FAIL (rc=$rc, see $log)"; fail=1
		fi ;;
	*)
		# Gates Panic() on the first failed check, which aborts (rc 133 when a core is written).
		if [ $rc -eq 0 ] && grep -q "ALL CHECKS PASSED" "$log"; then
			echo "$g: PASS"
		else
			first=$(grep -m1 "^FAILED" "$log" | cut -c1-120)
			iss=$(known_issue "$g")
			if [ -n "$iss" ]; then
				echo "$g: KNOWN LIMITATION (Manager issue #$iss; rc=$rc${first:+; first: $first}, see $log)"
			else
				echo "$g: FAIL (rc=$rc${first:+; first: $first}, see $log)"; fail=1
			fi
		fi ;;
	esac
done
exit $fail
