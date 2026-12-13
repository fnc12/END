#!/usr/bin/env bash
# Packs a Linux game build as an END bot runtime for the bot pool (docs/HOWTO/END-BOT-POOL.md): a folder (and a
# .tar.gz of it) that runs on any x86_64 Linux with glibc, older ones included, because it brings every library the
# game loads, the glibc and its loader too:
#   bin/END, bin/generalsx.big, bin/EndMaps.big   the game and END's archives (found next to the executable)
#   lib/                                          the libraries (ldd of the game and of its own .so files)
#   run-end-bot.sh                                the start script the pool runs
#   VERSION.txt                                   the commit, END's version, the build date
# bin/END's interpreter is set (patchelf) to <install path>/lib/ld-linux-x86-64.so.2, the path the runtime will have
# on the bot machine, usually /srv/end-bots/runtime/current (a symlink to the release being used): the runtime must
# run from there. No EA data goes in: the bots read the Zero Hour data from their own folder (CNC_GENERALS_ZH_PATH).
#
# Run it where the game was built, in the builder image (glibc and libraries of the build), e.g. on casablanca:
#   docker run --rm --memory=16g --cpus=4 -v "$PWD:/src" -w /src generalsx/linux-builder:latest \
#       nice -n 19 scripts/server/bot-pool/make-bot-runtime-linux.sh build/linux64-deploy <EndMaps.big> <out folder> \
#       /srv/end-bots/runtime/current
#
#   make-bot-runtime-linux.sh <build folder> <EndMaps.big or -> <out folder> <install path>
# EndMaps.big: the official maps of the release the players have (the release's own file, or
# scripts/release/build-end-maps.sh); "-" packs none (the bots then need the map in their Maps folder).
# Output: <out folder>/end-bot-runtime-<end version>-<commit>/ and the same name .tar.gz. Exit 0 when the runtime's
# game starts with its own loader (END -help through run-end-bot.sh's environment).
set -euo pipefail

[[ $# -eq 4 ]] || { echo "usage: $0 <build folder> <EndMaps.big or -> <out folder> <install path>" >&2; exit 100; }
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
BUILD="$(cd "$1" && pwd)"
END_MAPS="$2"
OUT="$3"
INSTALL="${4%/}"
[[ -x "${BUILD}/GeneralsMD/END" ]] || { echo "no game in ${BUILD}/GeneralsMD/END" >&2; exit 100; }
[[ "${END_MAPS}" == "-" || -f "${END_MAPS}" ]] || { echo "no EndMaps.big at ${END_MAPS}" >&2; exit 100; }
[[ "${INSTALL}" == /* ]] || { echo "the install path must be absolute: ${INSTALL}" >&2; exit 100; }
if ! command -v patchelf > /dev/null; then
    apt-get update -qq > /dev/null && apt-get install -y -qq --no-install-recommends patchelf > /dev/null
fi

COMMIT="$(git -C "${PROJECT_ROOT}" rev-parse HEAD 2> /dev/null || echo unknown)"
VERSION="$(tr -d ' \n' < "${PROJECT_ROOT}/end-version.txt" 2> /dev/null || echo 0.0.0)"
NAME="end-bot-runtime-${VERSION}-${COMMIT:0:12}"
STAGE="${OUT}/${NAME}"
rm -rf "${STAGE}" "${STAGE}.tar.gz"
mkdir -p "${STAGE}/bin" "${STAGE}/lib"

cp "${BUILD}/GeneralsMD/END" "${STAGE}/bin/END"
cp "${BUILD}/generalsx.big" "${STAGE}/bin/"
[[ "${END_MAPS}" != "-" ]] && cp "${END_MAPS}" "${STAGE}/bin/EndMaps.big"

# The game's own shared libraries (as LD_LIBRARY_PATH finds them in the build tree), then everything they and the
# game load, the glibc included.
own_libraries=("${BUILD}/libgamespy.so")
for folder in "${BUILD}/_deps/sdl3-build" "${BUILD}/_deps/sdl3_image-build" "${BUILD}/_deps/dxvk-src/lib"; do
    [[ -d "${folder}" ]] && while IFS= read -r library; do own_libraries+=("${library}"); done < <(find "${folder}" -maxdepth 1 -name "*.so*" \( -type f -o -type l \))
done
for library in "${own_libraries[@]}"; do
    cp -a "${library}" "${STAGE}/lib/"
done
build_path="${BUILD}:${BUILD}/_deps/sdl3-build:${BUILD}/_deps/sdl3_image-build:${BUILD}/_deps/dxvk-src/lib"
for _ in 1 2 3; do  # the closure: libraries of the libraries
    while IFS= read -r dependency; do
        target="${STAGE}/lib/$(basename "${dependency}")"
        [[ -e "${target}" ]] || cp -L "${dependency}" "${target}"
    # (ldd of several files heads each one's list with "<file>:", skipped)
    done < <(LD_LIBRARY_PATH="${STAGE}/lib:${build_path}" ldd "${STAGE}/bin/END" $(find "${STAGE}/lib" -name "*.so*" -type f) 2> /dev/null \
                 | awk '/:$/ { next } { for (i = 1; i <= NF; ++i) if ($i ~ /^\//) { print $i; break } }' | sort -u)
done
loader="$(find "${STAGE}/lib" -name "ld-linux-x86-64.so.2" | head -1)"
[[ -n "${loader}" ]] || { echo "the glibc loader was not found by ldd" >&2; exit 1; }
patchelf --set-interpreter "${INSTALL}/lib/ld-linux-x86-64.so.2" "${STAGE}/bin/END"

cp "${PROJECT_ROOT}/scripts/server/bot-pool/run-end-bot.sh" "${STAGE}/run-end-bot.sh"
chmod 755 "${STAGE}/run-end-bot.sh"
{
    echo "commit=${COMMIT}"
    echo "end_version=${VERSION}"
    echo "built=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "glibc=$(ldd --version | head -1)"
    echo "end_maps=$([[ "${END_MAPS}" != "-" ]] && sha256sum "${STAGE}/bin/EndMaps.big" | cut -d' ' -f1 || echo none)"
    echo "install_path=${INSTALL}"
} > "${STAGE}/VERSION.txt"

# The game starts with the runtime's own loader and libraries (the interpreter path is not there yet: run it
# through the loader explicitly).
if ! timeout 30 "${loader}" --library-path "${STAGE}/lib" "${STAGE}/bin/END" -headless -noaudio -help > "${OUT}/${NAME}-check.log" 2>&1; then
    # -help may exit non-zero (here without game data: "Zero Hour data not found"); what must not happen is a loader
    # error.
    if grep -q "error while loading shared libraries\|GLIBC_[0-9.]* not found" "${OUT}/${NAME}-check.log"; then
        cat "${OUT}/${NAME}-check.log" >&2
        exit 1
    fi
fi
tar -C "${OUT}" -czf "${STAGE}.tar.gz" "${NAME}"
echo "runtime: ${STAGE} ($(du -sh "${STAGE}" | cut -f1)), ${STAGE}.tar.gz"
cat "${STAGE}/VERSION.txt"
