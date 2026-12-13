#!/usr/bin/env bash
# Puts a bot runtime (make-bot-runtime-linux.sh) on the bot machine and makes it the current one, without a restart:
# the pool sees runtime/current point to the new build and opens its rooms again with it; games in progress finish
# on the old build (docs/HOWTO/END-BOT-POOL.md, "On every release"). Also copies the pool script when it changed
# (that one needs "sudo systemctl restart end-bot-pool", printed when so).
#
#   deploy-bot-runtime.sh <end-bot-runtime-....tar.gz> [ssh host, default generals] [bot root, default /srv/end-bots]
#
# As the deploying user (fnc, in the group endbot): writes only runtime/ and pool/. Keeps the two newest older
# runtimes for a rollback (ln -sfn <old> /srv/end-bots/runtime/current).
set -euo pipefail
[[ $# -ge 1 ]] || { echo "usage: $0 <runtime .tar.gz> [ssh host] [bot root]" >&2; exit 100; }
ARCHIVE="$1"
HOST="${2:-generals}"
ROOT="${3:-/srv/end-bots}"
NAME="$(basename "${ARCHIVE}" .tar.gz)"
POOL_SCRIPT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/end_bot_pool.py"
[[ -f "${ARCHIVE}" ]] || { echo "no runtime archive ${ARCHIVE}" >&2; exit 100; }

scp -q "${ARCHIVE}" "${HOST}:${ROOT}/runtime/${NAME}.tar.gz"
scp -q "${POOL_SCRIPT}" "${HOST}:${ROOT}/pool/end_bot_pool.py.new"
ssh "${HOST}" bash -s -- "${ROOT}" "${NAME}" <<'REMOTE'
set -euo pipefail
ROOT="$1" NAME="$2"
cd "${ROOT}/runtime"
rm -rf "${NAME}"
tar -xzf "${NAME}.tar.gz" && rm -f "${NAME}.tar.gz"
grep -q "^install_path=${ROOT}/runtime/current$" "${NAME}/VERSION.txt" \
    || { echo "the runtime was made for another path: $(grep install_path "${NAME}/VERSION.txt")" >&2; exit 1; }
# Its own loader and libraries work here (before it is current: through the loader explicitly, with --library-path:
# an LD_LIBRARY_PATH would reach timeout itself, whose system loader cannot take the runtime's newer libc). The game
# prints its version first ("[END] END 0.1.0 (...)"), whatever comes after.
# GeneralsX @bugfix fnc12 13/12/2026 The game's exit code does not count: without game data in this check it exits
# with 3 (and "grep -q" could end it with SIGPIPE), which pipefail took for a runtime that does not load.
output="$(timeout 30 "${NAME}/lib/ld-linux-x86-64.so.2" --library-path "${NAME}/lib" "${NAME}/bin/END" -headless -noaudio -help 2>&1 || true)"
if ! grep -q "^\[END\] END " <<< "${output}"; then
    echo "the runtime does not load on this machine" >&2; exit 1
fi
ln -sfn "${NAME}" current.new && mv -T current.new current
echo "current runtime: $(readlink current)"; cat current/VERSION.txt
# Keep the current one and the two newest others.
ls -1dt end-bot-runtime-*/ | sed 's|/$||' | grep -v "^${NAME}$" | tail -n +3 | xargs -r rm -rf
cd "${ROOT}/pool"
if ! cmp -s end_bot_pool.py.new end_bot_pool.py 2> /dev/null; then
    mv end_bot_pool.py.new end_bot_pool.py
    echo "the pool script changed: run 'sudo systemctl restart end-bot-pool' (ends games in progress)"
else
    rm -f end_bot_pool.py.new
fi
REMOTE
