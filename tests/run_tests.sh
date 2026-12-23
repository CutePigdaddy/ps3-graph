#!/usr/bin/env bash
# Cross-platform shell entry point for Git Bash / Linux / macOS.
# Forwards all arguments (e.g. --compiler g++ --timeout 180) to run_tests.py.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Probe by actually executing Python: on Windows, "python3" in WindowsApps can be a stub (exit 49).
for PY_CAND in python3 python; do
    if command -v "$PY_CAND" >/dev/null 2>&1 && "$PY_CAND" -c "import sys" >/dev/null 2>&1; then
        exec "$PY_CAND" "$SCRIPT_DIR/run_tests.py" "$@"
    fi
done

if command -v py >/dev/null 2>&1 && py -3 -c "import sys" >/dev/null 2>&1; then
    exec py -3 "$SCRIPT_DIR/run_tests.py" "$@"
fi

echo "[ERROR] Working Python 3 interpreter not found on PATH (tried python3, python, py -3)." >&2
exit 2
