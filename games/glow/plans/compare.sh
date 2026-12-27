#!/bin/sh
# Let the program play in four ways, as fast as it goes. It fails unless some magic beats none, and magic everywhere loses.
set -e
cd "$(dirname "$0")/../../.."
to=$(mktemp -d)
for plan in none some greedy all; do out/town --no-window --plan "games/glow/plans/$plan.txt" games/glow > "$to/$plan" 2>&1 & done
wait
for plan in none some greedy all; do echo "$plan: $(tail -n 1 "$to/$plan")"; done
if grep -E "can't be|paused" "$to"/*; then exit 1; fi
seconds() { sed -n '$s/.* after \([0-9]*\) seconds/\1/p' "$to/$1"; }
grep -q '^won' "$to/none" && grep -q '^won' "$to/some" && grep -q '^lost' "$to/all"
[ $(($(seconds some) * 10)) -lt $(($(seconds none) * 9)) ]
# With one washhouse for all of it, it's worse than none.
grep -q '^lost' "$to/greedy" || [ "$(seconds greedy)" -gt "$(seconds none)" ]
rm -r "$to"
