#!/usr/bin/env bash
# Headless test (macOS) of what the END triggers make one computer hear and see: sound.play, sound.play_for,
# sound.play_at, music.play, music.restore and camera.move_to (EndTriggerClientEffects).
#
# Usage:
#   ./scripts/qa/maps/run-trigger-client-effects-test-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# The maps are generated (nothing of the game is written into the repository):
#   1. `end-editor-cli --serve` makes "TriggerEffects": a plain map with the waypoint Spot, its own mono sound
#      EndTestBoom and stereo track EndTestTrack (map.audio.add) and the triggers trigger-client-effects/effects.etg;
#      and "TriggerEffectsPlain": the same map with trigger-client-effects/plain.etg, the same triggers and variable
#      without the sounds, the music and the camera;
#   2. the game (-headless -noaudio, -testMapAudioLog) plays each map; the TEST_MAP trigger_sound, trigger_music,
#      trigger_music_restore and trigger_camera lines tell what each call did on this computer:
#      - the map's sound plays for everyone, for this computer's player (player(1)) and from the waypoint on the
#        ground, not for the computer player (player(2)) nor for no player; an unknown sound plays nothing; each sound
#        that plays is asked of the audio manager (-testMapAudioLog);
#      - this computer's camera moves to the waypoint in 1.5 s, easing in 0.5 s and out 0.25 s; the computer player's
#        camera is his computer's;
#      - the map's track plays instead of the background music: the skirmish music's first track (its script starts it
#        at 10 s, as the plain map shows) is not played, only remembered; music.restore 12 s (360 frames) later (a
#        time.every(12) trigger) ends the map's track and plays that background track; a second music.restore does
#        nothing;
#      - the logic CRC of both maps is the same in every frame (what one computer hears and sees is not game logic);
#      - a save at frame 100, loaded at once (-testMapSaveFrame), keeps the map's track instead of the background
#        music (CHUNK_EndTriggerMusic): it plays again after the load, music.restore plays the background track as
#        before, the frame CRCs are the same.
# Logs: logs/trigger-client-effects/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47818).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
HERE="${PROJECT_ROOT}/scripts/qa/maps/trigger-client-effects"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47818}"
FRAMES=420
LOG_DIR="${PROJECT_ROOT}/logs/trigger-client-effects"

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
write(sys.argv[2], 2)' "${PROFILE}/boom.wav" "${PROFILE}/track.wav" || exit 100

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
escaped() {  # a file as one command argument: a line break is \n, a tab \t, a backslash \\ (README, "Command format")
    python3 -I -c 'import sys; print(open(sys.argv[1], encoding="utf-8").read().replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t"), end="")' "$1"
}
ok() {  # an answer on stdin: True when the command was done
    json 'j["ok"]'
}

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tTriggerEffects\t200\t160\t30\t10\t%s\t2' "${texture}")")"
check "map.new: ready" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"
send "placement.waypoint" > /dev/null
send "$(printf 'selection.set\t')" > /dev/null
send "$(printf 'map.click_right\t500\t400\t')" > /dev/null
answer="$(send "$(printf 'selection.property\twaypointName\tstring\tSpot')")"
check "editor: the waypoint Spot" "$([[ "$(ok <<<"${answer}")" == True ]]; echo $?)"
send "$(printf 'selection.set\t')" > /dev/null
send "placement.cancel" > /dev/null
answer="$(send "$(printf 'map.audio.add\tEndTestBoom\tsound\t%s' "${PROFILE}/boom.wav")")"
check "editor: map.audio.add takes the mono sound" "$([[ "$(ok <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'map.audio.add\tEndTestTrack\tmusic\t%s' "${PROFILE}/track.wav")")"
check "editor: map.audio.add takes the stereo track" "$([[ "$(ok <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'triggers.set_all_text\t%s' "$(escaped "${HERE}/effects.etg")")")"
check "editor: the effects triggers" "$([[ "$(ok <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "map.save_as	TriggerEffects	replace")"
effects="${USER_MAPS}/TriggerEffects/TriggerEffects.endmap"
check "editor: saved as TriggerEffects" "$([[ "$(ok <<<"${answer}")" == True && -f "${effects}" ]]; echo $?)"
answer="$(send "$(printf 'triggers.set_all_text\t%s' "$(escaped "${HERE}/plain.etg")")")"
check "editor: the plain triggers" "$([[ "$(ok <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "map.save_as	TriggerEffectsPlain	replace")"
plain="${USER_MAPS}/TriggerEffectsPlain/TriggerEffectsPlain.endmap"
check "editor: saved as TriggerEffectsPlain" "$([[ "$(ok <<<"${answer}")" == True && -f "${plain}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

play() {  # log name, map, more game arguments
    local log="${LOG_DIR}/$1.log"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "$2" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAudioLog -testMapCrcLog "1-${FRAMES}" "${@:3}" ) \
        > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^TEST_MAP (trigger_sound|trigger_music|trigger_camera|audio frame=[0-9]+ event=(EndTest|Game_)|ok|error|logic_crc|end_triggers )|^exit " "${log}" \
        | sed "s/^/  $1: /"
}

# 2. The game.
play effects "${effects}"
play plain "${plain}"
play saved "${effects}" -testMapSaveFrame 100
log="${LOG_DIR}/effects.log"
has() {  # an extended regular expression a line of the effects log matches
    grep -a -q -E "$1" "${log}"
    echo $?
}
count() {  # the lines of the effects log that match
    grep -a -c -E "$1" "${log}"
}
check "effects: ran ${FRAMES} frames" "$(has "^TEST_MAP ok frames=${FRAMES} ")"
check "effects: the triggers are active, no function missing" "$(has '^TEST_MAP end_triggers active=yes ')"
check "effects: sound.play plays the map's sound for everyone" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestBoom for=everyone at=nowhere result=played$')"
check "effects: sound.play_for plays it for this computer's player" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestBoom for=player[0-9]+ at=nowhere result=played$')"
check "effects: sound.play_for the computer player: his computer's, not this one's" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestBoom for=player[0-9]+ at=nowhere result=other_player$')"
check "effects: sound.play_for no player: nothing" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestBoom for=no_player result=no_player$')"
check "effects: sound.play_at plays it from the waypoint" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestBoom for=everyone at=500,400 result=played$')"
check "effects: an unknown sound plays nothing" \
    "$(has '^TEST_MAP trigger_sound frame=[0-9]+ sound=EndTestMissing for=everyone at=nowhere result=unknown_sound$')"
check "effects: the three sounds that play are asked of the audio manager" \
    "$([[ "$(count '^TEST_MAP audio frame=[0-9]+ event=EndTestBoom ')" == 3 ]]; echo $?)"
check "effects: this computer's camera moves to the waypoint in 1.5 s, easing in 0.5 s and out 0.25 s" \
    "$(has '^TEST_MAP trigger_camera frame=[0-9]+ for=player[0-9]+ x=500 y=400 milliseconds=1500 ease_in=500 ease_out=250 result=moved$')"
check "effects: the computer player's camera is his computer's" \
    "$(has '^TEST_MAP trigger_camera frame=[0-9]+ for=player[0-9]+ x=500 y=400 milliseconds=1000 ease_in=0 ease_out=0 result=other_player$')"
music_frame="$(grep -a -E '^TEST_MAP trigger_music frame=[0-9]+ track=EndTestTrack result=played$' "${log}" | sed -E 's/.*frame=([0-9]+).*/\1/' | head -1)"
restore_frame="$(grep -a -E '^TEST_MAP trigger_music_restore frame=[0-9]+ background=[^ ]+ result=restored$' "${log}" | sed -E 's/.*frame=([0-9]+).*/\1/' | head -1)"
check "effects: music.play plays the map's track (frame ${music_frame})" "$([[ -n "${music_frame}" ]]; echo $?)"
check "effects: the track is asked of the audio manager" "$(has '^TEST_MAP audio frame=[0-9]+ event=EndTestTrack ')"
check "effects: music.restore 12 s later ends it (frame ${restore_frame})" \
    "$([[ -n "${music_frame}" && -n "${restore_frame}" && "${restore_frame}" == "$((music_frame + 360))" ]]; echo $?)"
# The skirmish music's first track: the first music track the plain map asks for after the loading screen's.
background_line="$(grep -a -E '^TEST_MAP audio frame=[1-9][0-9]* event=Game_' "${LOG_DIR}/plain.log" | head -1)"
background_track="$(sed -E 's/.* event=([^ ]+) .*/\1/' <<<"${background_line}")"
background_frame="$(sed -E 's/.*frame=([0-9]+) .*/\1/' <<<"${background_line}")"
check "plain: the skirmish music starts its first track (${background_track} at frame ${background_frame})" \
    "$([[ -n "${background_track}" && -n "${restore_frame}" && "${background_frame}" -lt "${restore_frame}" ]]; echo $?)"
check "effects: while the map's track plays, the skirmish music's track is only remembered, not played" \
    "$([[ -n "${background_track}" && "$(grep -a -c -E "^TEST_MAP audio frame=${background_frame} event=${background_track} " "${log}")" == 0 ]]; echo $?)"
check "effects: music.restore plays the remembered background track" \
    "$(has "^TEST_MAP trigger_music_restore frame=${restore_frame} background=${background_track} result=restored\$")"
check "effects: the restored track is asked of the audio manager then" \
    "$(has "^TEST_MAP audio frame=${restore_frame} event=${background_track} ")"
check "effects: a second music.restore does nothing" "$(has '^TEST_MAP trigger_music_restore frame=[0-9]+ result=no_override$')"
check "plain: ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " "${LOG_DIR}/plain.log"; echo $?)"
check "plain: no sound, music or camera of the triggers" \
    "$(! grep -a -q -E '^TEST_MAP trigger_(sound|music|camera)' "${LOG_DIR}/plain.log"; echo $?)"
crcs() {  # the frame CRCs of a log
    grep -a -E '^TEST_MAP frame_crc ' "$1"
}
effects_crcs="$(crcs "${log}")"
check "the frame CRCs of both maps are the same in every frame ($(wc -l <<<"${effects_crcs}" | tr -d ' ') frames)" \
    "$([[ -n "${effects_crcs}" && "$(wc -l <<<"${effects_crcs}")" -ge "$((FRAMES - 1))" && "${effects_crcs}" == "$(crcs "${LOG_DIR}/plain.log")" ]]; echo $?)"
saved="${LOG_DIR}/saved.log"
check "saved: a save at frame 100 loads at once and the game goes on to ${FRAMES} frames" \
    "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " "${saved}"; echo $?)"
check "saved: after the load the map's track plays again (the save keeps it)" \
    "$(grep -a -q -E '^TEST_MAP audio frame=(100|101) event=EndTestTrack ' "${saved}"; echo $?)"
check "saved: the skirmish music's track is still only remembered" \
    "$([[ -n "${background_track}" && "$(grep -a -c -E "^TEST_MAP audio frame=${background_frame} event=${background_track} " "${saved}")" == 0 ]]; echo $?)"
check "saved: music.restore plays the background track as without the save" \
    "$(grep -a -q -E "^TEST_MAP trigger_music_restore frame=${restore_frame} background=${background_track} result=restored\$" "${saved}"; echo $?)"
check "saved: the frame CRCs are the ones of the game without the save" \
    "$([[ "$(crcs "${saved}")" == "${effects_crcs}" ]]; echo $?)"
for name in effects plain saved; do
    check "${name}: exit 0" "$(grep -a -q -E '^exit 0$' "${LOG_DIR}/${name}.log"; echo $?)"
done

echo "failed checks: ${fail}"
exit "${fail}"
