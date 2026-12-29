#!/usr/bin/env bash
# Play the games with the scripts in their tests/. Its options go to each game: `--watch` shows them in a window.
set -uo pipefail
cd "$(dirname "$0")/.."
failed=0
for test in games/glow/tests/*.telos; do out/town --test "$test" "$@" games/glow || failed=1; done
for test in games/swarm/tests/*.telos; do out/play --test "$test" "$@" games/swarm || failed=1; done
exit $failed
