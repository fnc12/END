#!/usr/bin/env bash
# Checks scripts/ci/run-with-timeout.sh (macOS, Linux): a hung command is killed with its children and fails with the
# TIMEOUT line and exit code 124; a command that ends in time keeps its own exit code and output.
#
# Usage: ./scripts/ci/tests/test-run-with-timeout.sh   Exit code: number of failed checks.
set -uo pipefail

HELPER="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/run-with-timeout.sh"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

start=$(date +%s)
"${HELPER}" 2 bash -c 'sleep 30 & echo $! > "$0"; wait' "${WORK}/grandchild.pid" > "${WORK}/out" 2> "${WORK}/err"
code=$?
seconds=$(( $(date +%s) - start ))
check "a hung command fails with exit code 124 (got ${code})" "$(test "${code}" = 124; echo $?)"
check "... and the line 'TIMEOUT: <command> after 2 s'" "$(grep -q -E '^TIMEOUT: bash -c .* after 2 s$' "${WORK}/err"; echo $?)"
check "... after its limit, not its own 30 s (${seconds} s)" "$(test "${seconds}" -lt 15; echo $?)"
grandchild="$(cat "${WORK}/grandchild.pid" 2> /dev/null)"
check "... and the process it started is gone too" "$(test -n "${grandchild}" && ! kill -0 "${grandchild}" 2> /dev/null; echo $?)"

"${HELPER}" 30 bash -c 'echo out; echo err >&2; exit 7' > "${WORK}/out" 2> "${WORK}/err"
code=$?
check "a command that ends in time keeps its exit code (7, got ${code})" "$(test "${code}" = 7; echo $?)"
check "... and its output" "$(test "$(cat "${WORK}/out")" = out && test "$(cat "${WORK}/err")" = err; echo $?)"
"${HELPER}" 30 true
check "a command that succeeds gives 0" "$(test $? = 0; echo $?)"
"${HELPER}" 0 true 2> /dev/null
check "a limit below 1 s is refused (125)" "$(test $? = 125; echo $?)"

echo "Failed checks: ${fail}"
exit "${fail}"
