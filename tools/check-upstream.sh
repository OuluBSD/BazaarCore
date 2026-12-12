#!/usr/bin/env bash
# Check that BazaarCore's patches/ still apply to upstream U++.
#
# Usage:
#   tools/check-upstream.sh                  check upstream master
#   tools/check-upstream.sh --pinned        check the revision in upstream.lock
#   tools/check-upstream.sh --rev <ref>     check any upstream ref or sha
#   tools/check-upstream.sh --update        on success, rewrite upstream.lock
#   tools/check-upstream.sh --uppbuilder <path>   (default: uppbuilder on PATH)
#
# Exit codes: 0 all patches apply; 1 drift (a patch fails); 2 setup error.
#
# --apply-patches exits 0 even when a patch fails, so failures are detected
# from its log. Failure details are kept in ~/.cache/bazaarcore/upstream-check/last-failure.log.
set -euo pipefail

UPSTREAM_URL=https://github.com/ultimatepp/ultimatepp
ROOT=$(cd "$(dirname "$0")/.." && pwd)
LOCK="$ROOT/upstream.lock"
CACHE="${XDG_CACHE_HOME:-$HOME/.cache}/bazaarcore/upstream-check"
REV=master
UPDATE=0
UPPB=${UPPBUILDER:-uppbuilder}

while [ $# -gt 0 ]; do
	case "$1" in
		--pinned)     [ -f "$LOCK" ] || { echo "no $LOCK" >&2; exit 2; }
		              REV=$(sed -n 's/^upstream_rev=//p' "$LOCK"); shift ;;
		--rev)        REV=${2:?--rev needs a value}; shift 2 ;;
		--update)     UPDATE=1; shift ;;
		--uppbuilder) UPPB=${2:?--uppbuilder needs a path}; shift 2 ;;
		-h|--help)    sed -n '2,15p' "$0"; exit 0 ;;
		*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

command -v "$UPPB" >/dev/null 2>&1 || [ -x "$UPPB" ] || { echo "uppbuilder not found: $UPPB" >&2; exit 2; }

mkdir -p "$CACHE"
if [ ! -d "$CACHE/repo.git" ]; then
	git clone --quiet --bare --filter=blob:none "$UPSTREAM_URL" "$CACHE/repo.git"
else
	git -C "$CACHE/repo.git" fetch --quiet --filter=blob:none origin '+refs/heads/*:refs/heads/*' '+refs/tags/*:refs/tags/*'
fi
SHA=$(git -C "$CACHE/repo.git" rev-parse --verify --quiet "$REV^{commit}") || { echo "unknown upstream ref: $REV" >&2; exit 2; }
DATE=$(git -C "$CACHE/repo.git" show -s --format=%cI "$SHA")

WORK=$(mktemp -d "$CACHE/work.XXXXXX")
trap 'rm -rf "$WORK"' EXIT
git -C "$CACHE/repo.git" archive "$SHA" uppsrc | tar -x -C "$WORK"

LOG="$WORK/apply.log"
set +e
"$UPPB" --apply-patches --upstream "$WORK/uppsrc" --staged-dir "$WORK/staged/uppsrc" --patches-dir "$ROOT/patches" > "$LOG" 2>&1
RC=$?
set -e

if [ $RC -ne 0 ] || grep -q -E 'Failed to apply patch|patch does not apply' "$LOG"; then
	cp "$LOG" "$CACHE/last-failure.log"
	echo "DRIFT: patches in patches/ do not apply to upstream $SHA ($DATE)" >&2
	grep -E 'Failed to apply patch|patch failed|does not apply|hunk failed' "$LOG" | sed 's/^/  /' >&2 || true
	echo "  full log: $CACHE/last-failure.log" >&2
	exit 1
fi

echo "OK: all patches apply to upstream $SHA ($DATE)"

if [ $UPDATE -eq 1 ]; then
	cat > "$LOCK" <<EOF
# Last upstream U++ revision that the patches in patches/ were verified against.
# Written by tools/check-upstream.sh --update. Do not edit by hand.
upstream_url=$UPSTREAM_URL
upstream_rev=$SHA
upstream_date=$DATE
EOF
	echo "updated $LOCK"
fi
