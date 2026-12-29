#!/usr/bin/env bash
# Headless test (macOS) of a map's own audio: an END map carries sound and music files (map_files
# "audio/sounds/<event>.wav", "audio/music/<event>.wav", format version 6; end_map::MapAudioFileName), the game makes
# them its audio events while the map is loaded (MapAudioEvents) and not after (the audio manager deletes them when
# the game ends, the file system unmounts their files).
#
# Usage:
#   ./scripts/qa/maps/run-map-audio-test-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# The map is generated (nothing of the game is written into the repository):
#   1. `end-editor-cli --serve` makes "AudioPlain" (map.new) and saves it; the editor's own commands add a mono sound
#      (EndTestRespawn) and a stereo track (EndTestTrack), both WAVE files written here, and refuse a stereo sound;
#      the editor saves it as "AudioMap". The saved file is checked (format version 6, its two audio files);
#   2. the game (-headless -noaudio) plays AudioMap and then AudioPlain in the same process (-testMapThen: the game
#      data cleared between them as leaving a game clears it), and the other order; -testMapAudioEvents reports the
#      two events and one of the game's own (a known name stays the game's):
#      - with AudioMap: both registered and their files mounted under Data\Audio\...\EndMap, each event known with
#        its kind, level specific, its file found by the path the audio players open it by with its size, and
#        started as far as -noaudio lets a sound start (no_sound: the sound is off, the event and its file are
#        there; -testMapAudioLog sees it asked for);
#      - with AudioPlain (after AudioMap, and before it): neither known, nothing of AudioMap's mounted;
#      - the logic CRC of each map is the same in both orders, and the same for both maps (audio never reaches the
#        logic).
# The audio players themselves (Miles, MiniAudio, OpenAL) open a map's files through the game's file system like its
# own; with -noaudio none of them runs.
# Logs: logs/map-audio/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47817).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47817}"
FRAMES=60
LOG_DIR="${PROJECT_ROOT}/logs/map-audio"
GAME_EVENT="GUIClick"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
SERVER=""
cleanup() {
    [[ -n "${SERVER}" ]] && kill "${SERVER}" 2>/dev/null
    rm -rf "${PROFILE}"
}
trap cleanup EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

# The audio files: a short tone, mono (a sound) and stereo (a track), 16 bit PCM.
python3 -I -c 'import math, struct, sys, wave
def write(path, channels):
    with wave.open(path, "wb") as file:
        file.setnchannels(channels)
        file.setsampwidth(2)
        file.setframerate(22050)
        frames = b"".join(struct.pack("<h", int(8000 * math.sin(index / 10.0))) * channels for index in range(4410))
        file.writeframes(frames)
write(sys.argv[1], 1)
write(sys.argv[2], 2)' "${PROFILE}/respawn.wav" "${PROFILE}/track.wav" || exit 100
SOUND_BYTES="$(stat -f %z "${PROFILE}/respawn.wav")"
TRACK_BYTES="$(stat -f %z "${PROFILE}/track.wav")"

# 1. The maps, by the editor's agent commands.
"${CLI}" "${ZH_DATA}" --base "${GEN_DATA}" --db "${PROFILE}/store.sqlite" --serve "${PORT}" > "${LOG_DIR}/editor.log" 2>&1 &
SERVER=$!
A="http://127.0.0.1:${PORT}"
for _ in $(seq 1 120); do
    curl -s -m 2 "${A}/state" > /dev/null 2>&1 && break
    sleep 0.5
done
send() {  # one command line; prints the answer
    curl -s -m 300 -X POST "${A}/command" --data-binary "$1" | tee -a "${LOG_DIR}/agent.log"
    echo >> "${LOG_DIR}/agent.log"
}
json() {  # JSON on stdin, a Python expression of `j`
    python3 -I -c "import json, sys; j = json.load(sys.stdin); print($1)"
}

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tAudioPlain\t200\t160\t30\t10\t%s\t2' "${texture}")")"
plain="${USER_MAPS}/AudioPlain/AudioPlain.endmap"
check "map.new: ready" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${plain}" ]]; echo $?)"
send "map.save_as	AudioPlain	replace" > /dev/null

answer="$(send "$(printf 'map.audio.add\tEndTestRespawn\tsound\t%s' "${PROFILE}/respawn.wav")")"
check "editor: map.audio.add takes the mono sound" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'map.audio.add\tEndTestTrack\tmusic\t%s' "${PROFILE}/track.wav")")"
check "editor: map.audio.add takes the stereo track" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'map.audio.add\tEndTestStereo\tsound\t%s' "${PROFILE}/track.wav")")"
check "editor: map.audio.add refuses a stereo sound" \
    "$([[ "$(json 'j["state"]["editor"]["note"]' <<<"${answer}" 2>/dev/null)" == *"a sound has one channel (mono)"* || "$(grep -c 'a sound has one channel' "${LOG_DIR}/agent.log")" -ge 1 ]]; echo $?)"
target="${USER_MAPS}/AudioMap/AudioMap.endmap"
answer="$(send "map.save_as	AudioMap	replace")"
check "editor: saved as AudioMap" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True && -f "${target}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
saved="$(python3 -I -c 'import sqlite3, sys
connection = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True)
version = connection.execute("SELECT format_version FROM map_info").fetchone()[0]
files = ",".join("%s:%d" % (name, size) for name, size in connection.execute(
    "SELECT name, length(bytes) FROM map_files WHERE name LIKE '"'"'audio/%'"'"' ORDER BY name"))
print(f"version={version} files={files}")' "${target}")"
check "editor: the saved file is format version 6 with the two audio files (${saved})" \
    "$([[ "${saved}" == "version=6 files=audio/music/EndTestTrack.wav:${TRACK_BYTES},audio/sounds/EndTestRespawn.wav:${SOUND_BYTES}" ]]; echo $?)"

play() {  # log name, first map, then map
    local log="${LOG_DIR}/$1.log"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "$2" -testMapThen "$3" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAudioLog \
          -testMapAudioEvents "EndTestRespawn;EndTestTrack;${GAME_EVENT}" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^TEST_MAP (then|audio_event|audio frame=[0-9]+ event=EndTest|ok|error|logic_crc)|^\[MapAudio\]|^\[MapFiles\]|^exit " "${log}" \
        | sed "s/^/  $1: /"
}

# The lines of one map of a run: from its start to the next map's ("TEST_MAP then").
part() {  # log, 1 (first map) or 2 (the map after it)
    awk -v want="$2" 'BEGIN { part = 1 } /^TEST_MAP then map=/ { part = 2 } part == want' "$1"
}

with_audio() {  # log, part, order
    local lines
    lines="$(part "$1" "$2")"
    check "$3: AudioMap ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "$3: the sound registered, its file mounted under the game's Sounds folder" \
        "$(grep -a -q -F "[MapAudio] registered sound 'EndTestRespawn' (Data\\Audio\\Sounds\\EndMap\\EndTestRespawn.wav, ${SOUND_BYTES} bytes)" <<<"${lines}"; echo $?)"
    check "$3: the track registered, its file mounted under the game's Tracks folder" \
        "$(grep -a -q -F "[MapAudio] registered music 'EndTestTrack' (Data\\Audio\\Tracks\\EndMap\\EndTestTrack.wav, ${TRACK_BYTES} bytes)" <<<"${lines}"; echo $?)"
    check "$3: EndTestRespawn is a known level sound, its file found where the audio players open it" \
        "$(grep -a -q -F "TEST_MAP audio_event name=EndTestRespawn known=yes kind=sound level_specific=yes file=Data\\Audio\\Sounds\\EndMap\\EndTestRespawn.wav bytes=${SOUND_BYTES} start=no_sound" <<<"${lines}"; echo $?)"
    check "$3: EndTestTrack is a known level track, its file found where the audio players open it" \
        "$(grep -a -q -F "TEST_MAP audio_event name=EndTestTrack known=yes kind=music level_specific=yes file=Data\\Audio\\Tracks\\EndMap\\EndTestTrack.wav bytes=${TRACK_BYTES} start=no_sound" <<<"${lines}"; echo $?)"
    check "$3: starting the sound asks the audio manager for it" \
        "$(grep -a -q -E "^TEST_MAP audio frame=[0-9]+ event=EndTestRespawn " <<<"${lines}"; echo $?)"
}

without_audio() {  # log, part, order
    local lines
    lines="$(part "$1" "$2")"
    check "$3: AudioPlain ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "$3: no audio of a map registered" "$(! grep -a -q -F "[MapAudio] registered" <<<"${lines}"; echo $?)"
    check "$3: EndTestRespawn and EndTestTrack are not known" \
        "$([[ "$(grep -a -c -E "^TEST_MAP audio_event name=EndTest(Respawn|Track) known=no$" <<<"${lines}")" == 2 ]]; echo $?)"
}

game_event() {  # log, part, order
    check "$3: the game's own ${GAME_EVENT} is known and not level specific" \
        "$(part "$1" "$2" | grep -a -q -E "^TEST_MAP audio_event name=${GAME_EVENT} known=yes kind=sound level_specific=no "; echo $?)"
}

# 2. The game.
play audio-then-plain "${target}" "${plain}"
log="${LOG_DIR}/audio-then-plain.log"
with_audio "${log}" 1 "audio first"
game_event "${log}" 1 "audio first"
check "audio first: the map's files were unmounted when it was left" "$(grep -a -q -F "[MapFiles] unmounted" "${log}"; echo $?)"
without_audio "${log}" 2 "plain after"
game_event "${log}" 2 "plain after"

play plain-then-audio "${plain}" "${target}"
log="${LOG_DIR}/plain-then-audio.log"
without_audio "${log}" 1 "plain first"
with_audio "${log}" 2 "audio after"

crc() {  # log, part
    part "$1" "$2" | grep -a -E "^TEST_MAP logic_crc " | tail -1
}
audio_crc="$(crc "${LOG_DIR}/audio-then-plain.log" 1)"
plain_crc="$(crc "${LOG_DIR}/plain-then-audio.log" 1)"
check "the logic CRC of AudioMap is the same in both orders (${audio_crc})" \
    "$([[ -n "${audio_crc}" && "${audio_crc}" == "$(crc "${LOG_DIR}/plain-then-audio.log" 2)" ]]; echo $?)"
check "the logic CRC of AudioPlain is the same in both orders (${plain_crc})" \
    "$([[ -n "${plain_crc}" && "${plain_crc}" == "$(crc "${LOG_DIR}/audio-then-plain.log" 2)" ]]; echo $?)"
check "the audio does not change the logic: both maps have the same CRC" \
    "$([[ -n "${audio_crc}" && "${audio_crc}" == "${plain_crc}" ]]; echo $?)"
for log in "${LOG_DIR}"/*-then-*.log; do
    check "$(basename "${log}" .log): exit 0" "$(grep -a -q -E '^exit 0$' "${log}"; echo $?)"
done

echo "failed checks: ${fail}"
exit "${fail}"
