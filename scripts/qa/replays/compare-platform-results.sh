#!/usr/bin/env bash
# GeneralsX @build fnc12 11/12/2026 The cross-platform comparison of the replay and campaign tests (until 11/12/2026 the
# "Compare CRCs across platforms" job of GitHub's replay-tests-crossplatform.yml; now in END's own CI,
# .woodpecker/compare.yaml): every platform must compute the same logic CRCs for every replay, the same name key table
# when the game starts (cross-play needs both), and the same CRC for every campaign mission.
#
#   ./scripts/qa/replays/compare-platform-results.sh <folder>
#
# <folder> holds one folder per platform (collect-platform-results.sh, or a GitHub replay-results-<platform>
# artifact): <platform>/<replay>.crc, <platform>/<replay>.namekeys, <platform>/campaign/crc.txt. The first platform
# (by name) is the reference. At least two platforms are needed. Exit code 0 when everything agrees.
set -uo pipefail

ROOT="${1:?usage: compare-platform-results.sh <folder>}"
cd "${ROOT}" || exit 100
shopt -s nullglob
platforms=(*/)
platforms=("${platforms[@]%/}")
if (( ${#platforms[@]} < 2 )); then
    echo "FAIL  need results from at least two platforms, got: ${platforms[*]:-none}"
    exit 1
fi
ref="${platforms[0]}"
fail=0
# Windows (PowerShell) writes CRLF: compare the values, not the line endings.
for f in */*.crc */*.namekeys */campaign/crc.txt; do
    sed -i.bak 's/\r$//' "${f}" && rm -f "${f}.bak"
done
echo "platforms: ${platforms[*]} (reference: ${ref})"

namekeys() {  # the table's summary when the game started: count, hash and the key of player0
    grep 'stage=game' "$1" 2>/dev/null | tail -1 | sed -E 's/.*(count=[^ ]+).*(hash=[^ ]+ player0=[^ ]+).*/\1 \2/' || true
}

crcs=("${ref}"/*.crc)
if (( ${#crcs[@]} == 0 )); then
    echo "FAIL  no replay CRCs on ${ref}"
    fail=1
fi
for crc in "${crcs[@]}"; do
    name="$(basename "${crc}" .crc)"
    if [[ ! -s "${crc}" ]]; then
        echo "FAIL  ${name}: no CRC was compared on ${ref}"
        fail=1
    fi
    key_ref="$(namekeys "${ref}/${name}.namekeys")"
    for p in "${platforms[@]:1}"; do
        state="PASS"
        crc_state="equal ($(wc -l < "${crc}" | tr -d ' ') compares)"
        if [[ ! -f "${p}/${name}.crc" ]]; then
            crc_state="missing"; state="FAIL"
        elif ! diff -q "${crc}" "${p}/${name}.crc" > /dev/null; then
            crc_state="DIFFERENT (first: $(diff "${crc}" "${p}/${name}.crc" | grep -m1 '^[<>]' || true))"; state="FAIL"
        fi
        key_p="$(namekeys "${p}/${name}.namekeys")"
        if [[ -z "${key_ref}" || "${key_ref}" != "${key_p}" ]]; then
            key_state="DIFFERENT (${key_ref:-none} vs ${key_p:-none})"; state="FAIL"
        else
            key_state="equal (${key_ref})"
        fi
        [[ "${state}" == FAIL ]] && fail=1
        echo "${state}  ${name} ${p}: CRCs ${crc_state}; name keys ${key_state}"
    done
done
for p in "${platforms[@]:1}"; do
    for crc in "${p}"/*.crc; do
        [[ -f "${ref}/$(basename "${crc}")" ]] || { echo "FAIL  $(basename "${crc}" .crc) only on ${p}"; fail=1; }
    done
done

# The campaign test's logic CRC of every mission (campaign, mission, map, CRC; the same data, seed and frames on every
# platform). Added 07/12/2026 after the Training01 mission desynced the Windows build under the x86 emulation of
# Windows on Arm while every replay and the other missions agreed (Lib/FloatReturnConvention.h).
if [[ ! -s "${ref}/campaign/crc.txt" ]]; then
    echo "FAIL  no campaign mission CRCs on ${ref}"
    fail=1
else
    for p in "${platforms[@]:1}"; do
        crc="${p}/campaign/crc.txt"
        if [[ ! -s "${crc}" ]]; then
            echo "FAIL  campaign ${p}: no mission CRCs"; fail=1
        elif ! diff -q "${ref}/campaign/crc.txt" "${crc}" > /dev/null; then
            echo "FAIL  campaign ${p}: DIFFERENT: $(diff "${ref}/campaign/crc.txt" "${crc}" | grep '^[<>]' | tr '\n' ' ')"; fail=1
        else
            echo "PASS  campaign ${p}: $(wc -l < "${crc}" | tr -d ' ') missions, equal"
        fi
    done
fi
exit "${fail}"
