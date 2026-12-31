#!/usr/bin/env bash
# Delete every build tree and the tooling artefacts beside them, leaving the
# checkout as a fresh clone plus whatever is uncommitted.
#
#   scripts/clean.sh                     # delete
#   scripts/clean.sh -n                  # list what would go, delete nothing
#
# Only ignored files are touched, and only those the paths below name. Never
# widen this to a bare `git clean -X`: notes/ is ignored too, and nothing can
# build it again.
#
# The f is doubled because the host trees hold doctest as a git checkout, under
# _deps/, and git clean skips a nested repository when given only one.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$SCRIPT_DIR/.." && pwd)"

if [[ "${1:-}" == "-n" ]]; then
    MODE=-nff
else
    MODE=-ff
fi

git -C "$REPO" clean "$MODE" -d -X -- 'build*' .cache compile_commands.json
