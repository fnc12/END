#!/usr/bin/env bash
# Headless tests (macOS): the map "Corridors" (END-CORRIDORS, the Dota-like map of three corridors) plays as its plan
# says.
#
# Usage:
#   ./scripts/qa/maps/run-corridors-map-tests-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is built at run time from nothing by corridors/build_corridors_map.py (the END Editor's agent server only),
# with test copies of it: "probe" adds corridors/probe.etg (it counts the seconds, the seconds Burton is on the map
# and the seconds he is stealthed; it only reads), "levels" corridors/levels-probe.etg (eight enemy hackers next to
# Burton, who kills them), "damage" corridors/damage-probe.etg (Burton with a damage bonus of 50%, one dozer),
# "plain" the same with a bonus of 0, "hospital" adds
# corridors/hospital-probe.etg and
# hospital-probe.ini (units at half health next to the hospital and away from it, and Jarmen Kell for a control of
# the stealth check), "eapath" the probe's triggers with the map's "Waves go on ahead" turned off, "climb" adds
# corridors/climb-probe.etg and its waypoints. The human plays slot 1 (Colonel Burton only), the map's triggers drive the two computer players
# (-testMapAI 2, starts 1 and 2, teams 1 and 2).
#
#   1. Waves (probe, America on hard against the GLA on easy, 6000 frames): the map starts with its triggers and the
#      bases' garrisons, Burton enters at the hospital of his team, the towers need no power, every 30 s a wave leaves
#      each base into each corridor (America 3 Rangers + 1 Missile Defender, the GLA 4 Rebels + 1 RPG Trooper; hard one
#      infantry more, easy one less; every 3rd wave a Humvee / a Technical; the units of a wave created at one point
#      stand and walk side by side, not on each other), the waves meet and kill each other in
#      every corridor, Burton is never stealthed (map.ini removes his innate stealth). Every player starts
#      with no money (the slots' starting money 0) at level 1 without a general's point and with the radar on (the map's
#      rule radar on), the human cannot buy a general's power (the map's general's powers are off) and after the run
#      still nobody has a point or a power (the levels rise with the kills). Its replay plays back with the same CRCs, and in the
#      replay's trace no wave unit walks back along its path after a fight: the engine raises object.did_finish_fight
#      when a wave unit's fight is over and the map's trigger "Waves go on ahead" sends it on from the first waypoint
#      it is not past (object.current_waypoint, object.position, distance).
#   1a. The same waves without "Waves go on ahead" (eapath copy, 6000 frames): in the replay's trace units walk back to
#      their waypoint after a fight, EA's way, which object.attack_move_path keeps.
#   1b. Towers (the same game, 18000 frames): a tower falls (the waves walk as groups at their slowest unit's speed,
#      the first tower falls near frame 15600).
#   2. Save and load in the middle (the waves at frame 3000): the load gives the saved CRC, every later frame's CRC and
#      every object's CRC up to frame 3600 are those without the load, and the game ends with the same CRC, objects and
#      trigger variables.
#   2b. Save and load while the first waves walk along their corridors as groups (frame 1050, 1500 frames): the load
#      gives the saved CRC, every later frame's CRC and every object's CRC up to frame 1350 are those without the load,
#      the game ends the same, and the wave still walks side by side after the load.
#   3. Burton dies and is back (probe, China against the GLA, Burton with the GLA, killed at frames 300 and 1200): a new
#      Burton (a new object, so no veterancy) stands at his team's hospital 10 s (300 frames) later, and the human is
#      not defeated while Burton is dead; at the respawn the human hears the map's respawn sound (CorridorsRespawn,
#      carried in the map file) and his camera glides to the new Burton. A save at frame 450, in the 10 s wait,
#      changes nothing of it.
#   4. The hospital (hospital): Burton and the Rangers and Humvee next to it are healed to full, a Ranger away from
#      it is not; Jarmen Kell (innate stealth kept) is stealthed, Burton is not; both hospitals show their healing
#      radius on the ground (a radius decal).
#   5. Burton climbs no cliff (climb copy: climb-probe.etg and the waypoints of the owner's playtest of 28.12): the
#      two orders that took him over a cliff keep him on the corridors' ground, the one along the corridor arrives.
#   6. Victory: destroying China's Command Center (-testMapKill) ends the game for China's alliance: with the human on
#      America's team he and America win, on China's team America alone wins.
#   7. The hero's levels (levels copy, America and China, the human on America's team): Burton kills eight enemy
#      hackers (50 points each), the human's general's experience is 400 and his level rises at the map's levels
#      (map.ini: 2 at 100, 3 at 230, 4 at 390; player.did_gain_level once per level, at the kill), Burton grows with it (the map's
#      "Burton grows": health 200 + 50 per level, +10% damage per level: 350 and 30% at level 4, his veterancy's
#      health bonus on top: elite, 455); killed at frame 750, the new Burton at frame 1050 has the level's health and
#      damage and no veterancy, the level stays 4; nobody has a general's point; a save in the middle (frame 450, at
#      level 3) changes nothing; without the kill the replay plays back with its CRCs. The damage bonus (damage copy, +50%) takes a
#      dozer's health down 1.5 times as fast.
#   8. Money (the map's "Money rules", "Income" and "Structure bounty"): every player, the computer players too, gets 50
#      every 30 s, and each kill pays the killer's player 20% of the enemy's cost (EA's cash bounty), each enemy
#      structure destroyed 200 more to every player of the killer's team: in the levels game Burton's eight hackers
#      (625 each) pay the human 8 x 125, not his ally nor the hackers' player; in the waves and the towers games every
#      player's money at the end is his income plus what the deaths of the log (-testMapDeathLog: the killer's player,
#      the victim's cost, whether it was still being built) pay him, the computer players' kills theirs, a fallen tower
#      its killer's team (not a GLA rebuild hole, not a tower being rebuilt), and the GLA's at most 75 more for each
#      enemy vehicle it killed (EA's salvage crates). Every save and load above keeps every player's money (ending: the
#      players' money lines).
#   9. The shop and Burton's items (shop copy, the human on America's team, Burton at HeroSpawn1 within Shop1's radius;
#      the clicks are -testMapBuild orders: a shop's button, an inventory slot's button): a heal kit bought without
#      money is refused, with 5000 the camouflage, two heal kits (one slot, 2 charges) and two air strikes (one slot, 2
#      charges) are bought (5000 - 2400 - 2 x 150 - 2 x 500 = 1300 left), the camouflage again and the enemy's shop
#      are refused; the heal kit takes the first active slot (Z) and the air strike the second (X), the camouflage a
#      passive slot; each use of an item takes a charge, the last one empties its slot (the air strike: two strikes
#      1.5 s apart, no cooldown between them, then none; the owner's playtest of 30.12.2026); five more heal kits fill
#      the stack (5) and the sixth is refused, as is a purchase out of the shop's radius; Burton is stealthed with the
#      camouflage only; the replay plays back with its CRCs. A save and load in the middle (frame 250, the heal kit
#      used) keeps the CRCs, the items and the money. The pictures (the owner's
#      playtest of 30.12.2026): the shop's button and portrait are its own, drawn from its building's model (CBGShop),
#      not the Black Market's; the heal kit's from the game's health crate (PMHlthCrate), not the wrench; each drawn at
#      its size without warnings (map.ini's ModelCameo blocks, the TEST_MAP model_cameo lines).
#  10. The cash bounty's floating text only for the player who got the money (map.ini's GameData
#      CashBountyTextForReceiverOnly; -testMapFloatingTextLog: what the human's computer is asked to show): in the
#      levels game the human sees +$125 over Burton for each of his eight kills; in the waves game he sees exactly his
#      own bounties (the deaths of the log: his kills' count and money), none of the computer players' bounties, which
#      they get; the eatext copy (the game's way again, GameData CashBountyTextForReceiverOnly = No, 3000 frames) shows
#      him every player's bounties.
#  11. Burton's items stay his (keep copy: corridors/keep-probe.etg, the shop's orders): the camouflage, two heal kits
#      and two air strikes bought, one air strike and one heal kit used, Burton killed at frame 300; the new Burton
#      (frame 600) has the camouflage, the heal kit with its 1 charge in slot 1 (Z) and the air strike with its 1
#      charge in slot 2 (X), stealthed again; his air strike at frame 700 calls an A-10 and empties the slot, so the use
#      at frame 3850 is refused and calls none. A save and load while Burton is
#      dead (frame 450: the human keeps the items) keeps every CRC, the uses and the ending.
#  12. The start camera (the owner's playtest of 30.12.2026; -testMapCamera: the point the human's camera looks at):
#      for each start of his ally (the computer players at starts 1;2 and 2;1) and each team of the human, at frames
#      1 and 2 the human's camera looks at his Burton at his team's hospital (the map's "Burton enters" moves it there
#      at once, after the game started it at his ally's start position), and the trigger's move is his.
#  13. Burton selected at the start (the owner's playtest of 30.12.2026): the map's "Burton enters" selects him for
#      the human (object.select), so the human's first click on the ground (-testMapMove at frame 30, no selection of
#      the test's) is a move order for one selected unit, Burton, and he walks there.
#  14. The hospital and the shop are no targets (the owner's playtest of 30.12.2026: enemies shot at the hospital for
#      ever; map.ini's KindOf UNATTACKABLE; unattackable copy: corridors/unattackable-probe.etg and the run's tanks,
#      the human on team 2): two enemy tanks next to start 1's hospital and shop, ordered at 1 s to attack the
#      hospital (a right click's attack) and to attack-move to the shop, and left to find targets of their own, fire
#      no shot; a click attack (-testMapAttack) of an enemy and a Ctrl click attack of their owner's own tank on either
#      is not possible. The control copy (the same with unattackable-control.ini: the hospital's and the shop's KindOf
#      without UNATTACKABLE, as before) shows the same tanks firing and the same attacks possible.
# Logs: logs/corridors/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 900).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-900}"
HERE="${PROJECT_ROOT}/scripts/qa/maps/corridors"
LOG_DIR="${PROJECT_ROOT}/logs/corridors"
MAP=Corridors

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.rep "${LOG_DIR}"/*.sqlite

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then
        echo "PASS  $1"
    else
        echo "FAIL  $1"
        fail=$((fail + 1))
    fi
}
line() { grep -a -E -q "$2" "$1"; echo $?; }
count() { python3 -I "${HERE}/corridors_log.py" "$@"; }
variable() {  # log, trigger variable: its value at the end
    grep -a -E "^TEST_MAP trigger_variable name=$2 " "$1" | tail -1 | sed -E 's/.* value=//'
}

# The map and its test copies. The climb copy's waypoints: Burton's orders of the owner's playtest of 28.12
# (climb-probe.etg).
CLIMB_EAST_START="ClimbEastStart=1565,1190"
CLIMB_EAST_GOAL="ClimbEastGoal=2779,1021"
CLIMB_SOUTH_START="ClimbSouthStart=2293,720"
CLIMB_SOUTH_GOAL="ClimbSouthGoal=2192,581"
# The unattackable and the attackable copies' tanks (unattackable-probe.etg): two of start 2's player next to start 1's
# hospital (150,1020) and shop (250,1220), within a tank's range of them and out of every tower's and the Command
# Center's, and one of start 1's player, the hospital's and the shop's owner, away from them.
UNATTACKABLE_OBJECTS="AmericaTankCrusader,150,1120,2,EnemyAtHospital;AmericaTankCrusader,230,1330,2,EnemyAtShop"
UNATTACKABLE_OBJECTS+=";AmericaTankCrusader,150,450,1,OwnTank"
# The damage copy without its bonus: the same dozer for the same Burton (bonus 0), to compare with.
sed -E 's/object\.set_damage_bonus\(Hero, 50\)/object.set_damage_bonus(Hero, 0)/' "${HERE}/damage-probe.etg" > "${WORK}/plain-probe.etg"
python3 -I "${HERE}/build_corridors_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${WORK}/maps" \
    --copy "${WORK}/probe" "${HERE}/probe.etg" - \
    --copy "${WORK}/eapath" "${HERE}/probe.etg" - --ea-path-orders \
    --copy "${WORK}/hospital" "${HERE}/hospital-probe.etg" "${HERE}/hospital-probe.ini" \
    --copy "${WORK}/climb" "${HERE}/climb-probe.etg" - \
    --waypoints "${CLIMB_EAST_START};${CLIMB_EAST_GOAL};${CLIMB_SOUTH_START};${CLIMB_SOUTH_GOAL}" \
    --copy "${WORK}/levels" "${HERE}/levels-probe.etg" - \
    --copy "${WORK}/damage" "${HERE}/damage-probe.etg" - \
    --copy "${WORK}/plain" "${WORK}/plain-probe.etg" - \
    --copy "${WORK}/shop" "${HERE}/shop-probe.etg" - \
    --copy "${WORK}/keep" "${HERE}/keep-probe.etg" - \
    --copy "${WORK}/eatext" "${HERE}/probe.etg" "${HERE}/eatext-probe.ini" \
    --copy "${WORK}/unattackable" "${HERE}/unattackable-probe.etg" - --objects "${UNATTACKABLE_OBJECTS}" \
    --copy "${WORK}/attackable" "${HERE}/unattackable-probe.etg" "${HERE}/unattackable-control.ini" \
    --objects "${UNATTACKABLE_OBJECTS}" > "${LOG_DIR}/build.log" 2>&1
check "the map and its test copies are built by the editor's agent commands" \
    "$([[ $? == 0 && -f "${WORK}/maps/${MAP}/${MAP}.endmap" && -f "${WORK}/probe/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/hospital/${MAP}/${MAP}.endmap" && -f "${WORK}/climb/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/eapath/${MAP}/${MAP}.endmap" && -f "${WORK}/levels/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/damage/${MAP}/${MAP}.endmap" && -f "${WORK}/plain/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/shop/${MAP}/${MAP}.endmap" && -f "${WORK}/keep/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/eatext/${MAP}/${MAP}.endmap" && -f "${WORK}/unattackable/${MAP}/${MAP}.endmap" &&
        -f "${WORK}/attackable/${MAP}/${MAP}.endmap" ]]; echo $?)"
# Without the map there is nothing to play: the editor's refusal (an editor older than the map's triggers: "unknown
# function") instead of a failure for every check.
if [[ "${fail}" != 0 ]]; then
    tail -c 600 "${LOG_DIR}/build.log" | sed 's/^/  build: /'
    echo
    echo "-- the map was not built, nothing played"
    exit "${fail}"
fi

game() {  # home name, log name, game arguments
    local home="${WORK}/home-$1" log="${LOG_DIR}/$2.log"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
play() {  # log name, maps folder, frames, AI factions, human team, more game arguments
    local name="$1" maps="$2" frames="$3" factions="$4" team="$5"
    shift 5
    local home="${WORK}/home-${name}"
    mkdir -p "${home}/user/Maps" "${home}/user/Save"
    cp -R "${maps}/." "${home}/user/Maps/"
    game "${name}" "${name}" -testMap "${home}/user/Maps/${MAP}/${MAP}.endmap" -testMapFrames "${frames}" \
        -testMapSeed 1 -testMapFaction FactionAmerica -testMapTeam "${team}" -testMapAI 2 -testMapAIFaction "${factions}" \
        -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapResult -testMapDeathLog "$@"
    grep -a -E "^TEST_MAP (save_load|result|ok|error)" "${LOG_DIR}/${name}.log" | cut -c1-200 | sed "s/^/  ${name}: /"
}
started() {  # log name, frames: the map ran with its triggers, nothing refused
    local log="${LOG_DIR}/$1.log"
    check "$1: the map ran $2 frames, all its garrisons inside" \
        "$(line "${log}" "^TEST_MAP ok frames=$2 .* object_contents=[1-9][0-9]* object_contents_refused=0 ")"
    check "$1: every trigger compiled, no trigger error" \
        "$([[ "$(line "${log}" '^TEST_MAP end_triggers active=yes .* missing_functions=-$')" == 0 && \
            "$(line "${log}" 'TRIGGER_ERROR')" != 0 ]]; echo $?)"
}
DEATH='^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template='
TOWERS='AmericaFireBase|AmericaPatriotBattery|ChinaBunker|ChinaGattlingCannon|GLAStingerSite|GLATunnelNetwork'
AMERICA_WAVE='AmericaInfantryRanger|AmericaInfantryMissileDefender|AmericaVehicleHumvee'
GLA_WAVE='GLAInfantryRebel|GLAInfantryTunnelDefender|GLAVehicleTechnicalChassis(One|Two|Three)'
WAVE_LIST="AmericaInfantryRanger;AmericaInfantryMissileDefender;AmericaVehicleHumvee;GLAInfantryRebel;GLAInfantryTunnelDefender;GLAVehicleTechnicalChassisOne;GLAVehicleTechnicalChassisTwo;GLAVehicleTechnicalChassisThree;AmericaPatriotBattery;AmericaInfantryColonelBurton"
corridorY() {  # corridor: its centre line
    case "$1" in Top) echo 1250 ;; Middle) echo 750 ;; Bottom) echo 250 ;; esac
}
WEST_SPAWN_X=450
EAST_SPAWN_X=2550
WAVE_SPACING=7  # the radius of a Ranger or a Missile Defender (a Rebel's is 10): units closer stand on each other

# 1. Waves.
SCIENCE=SCIENCE_PaladinTank  # a general's power the human's America could buy at rank 1 on a map with them
PURCHASE_FRAME=60
wavesRun() {  # log name, more game arguments
    play "$1" "${WORK}/probe" 6000 'FactionAmerica;FactionGLA' 1 -testMapAIDifficulty 'hard;easy' \
        -testMapListObjects "${WAVE_LIST}" -testMapPurchaseScience "${SCIENCE},${PURCHASE_FRAME}" "${@:2}"
}
wavesRun Waves -testMapTrackObjects 30 -testMapCrcLog 3001-3600 -testMapFloatingTextLog
cp "${WORK}/home-Waves/user/Replays/00000000.rep" "${LOG_DIR}/waves.rep" 2>/dev/null
log="${LOG_DIR}/Waves.log"
started Waves 6000
check "Waves: America on team 1 (start 1), the GLA on team 2 (start 2), the human on team 1" \
    "$([[ "$(line "${log}" '^TEST_MAP slot index=0 .* controller=human .* team=1 ')" == 0 && \
        "$(line "${log}" '^TEST_MAP slot index=1 .* faction=FactionAmerica controller=computer difficulty=hard .* team=1 ')" == 0 && \
        "$(line "${log}" '^TEST_MAP slot index=2 .* faction=FactionGLA controller=computer difficulty=easy .* team=2 ')" == 0 ]]; echo $?)"
check "Waves: Burton enters at his team's hospital (HeroSpawn1, 300,1020)" \
    "$(line "${log}" '^TEST_MAP track_object frame=30 id=[0-9]+ template=AmericaInfantryColonelBurton .* x=300\.5 y=1020\.5 ')"
check "Waves: America's Patriots need no power (none underpowered)" \
    "$([[ "$(line "${log}" '^TEST_MAP list_object .* template=AmericaPatriotBattery .* underpowered=no ')" == 0 && \
        "$(line "${log}" '^TEST_MAP list_object .* template=AmericaPatriotBattery .* underpowered=yes ')" != 0 ]]; echo $?)"
check "Waves: every player starts with no money at level 1 without a general's point (the slots' starting money 0)" \
    "$([[ "$(grep -a -c -E '^TEST_MAP slot_money index=[0-2] money=0 rank=1 general_points=0$' "${log}")" == 3 ]]; echo $?)"
check "Waves: every player's radar shows from the first frame, the human's too (the map's rule radar on)" \
    "$([[ "$(grep -a -c -E '^TEST_MAP slot_radar index=[0-2] radar=yes$' "${log}")" == 3 && \
        "$(line "${log}" '^TEST_MAP slot_radar index=0 radar=yes$')" == 0 ]]; echo $?)"
check "Waves: the human cannot buy a general's power (the map's general's powers are off)" \
    "$(line "${log}" "^TEST_MAP purchase_science frame=${PURCHASE_FRAME} science=${SCIENCE} points=0 capable=no$")"
generals="$(grep -a -c -E '^TEST_MAP general index=[0-9]+ ' "${log}")"
check "Waves: after 6000 frames of fighting nobody has a general's point or a power, whatever his level (${generals} players)" \
    "$([[ "${generals}" -ge 3 && "$(grep -a -c -E '^TEST_MAP general index=[0-9]+ rank=[0-9]+ general_points=0 powers=-$' "${log}")" == "${generals}" ]]; echo $?)"
check "Waves: six waves in 200 s (WaveNumber $(variable "${log}" WaveNumber))" "$([[ "$(variable "${log}" WaveNumber)" == 6 ]]; echo $?)"
for corridor in Top Middle Bottom; do
    y="$(corridorY "${corridor}")"
    rangers="$(count near "${log}" 930 AmericaInfantryRanger "${WEST_SPAWN_X}" "${y}" 60)"
    defenders="$(count near "${log}" 930 AmericaInfantryMissileDefender "${WEST_SPAWN_X}" "${y}" 60)"
    rebels="$(count near "${log}" 930 GLAInfantryRebel "${EAST_SPAWN_X}" "${y}" 60)"
    troopers="$(count near "${log}" 930 GLAInfantryTunnelDefender "${EAST_SPAWN_X}" "${y}" 60)"
    check "Waves: the first wave into ${corridor}: America on hard 4 Rangers + 1 Missile Defender (${rangers} + ${defenders}), the GLA on easy 3 Rebels + 1 RPG Trooper (${rebels} + ${troopers})" \
        "$([[ "${rangers} ${defenders} ${rebels} ${troopers}" == "4 1 3 1" ]]; echo $?)"
    for side in America GLA; do
        if [[ "${side}" == America ]]; then
            read -r apart frame size <<<"$(count spread "${log}" "${AMERICA_WAVE}" "${WEST_SPAWN_X}" "${y}" 60 900 1200)"
        else
            read -r apart frame size <<<"$(count spread "${log}" "${GLA_WAVE}" "${EAST_SPAWN_X}" "${y}" 60 900 1200)"
        fi
        check "Waves: ${corridor}: the first ${side} wave stands and walks side by side, not on each other: its ${size:-0} units at least ${WAVE_SPACING} apart from frame 930 to 1200 (closest ${apart} at frame ${frame:-none})" \
            "$([[ "${size}" -ge 4 ]] && python3 -I -c "import sys; sys.exit(0 if float('${apart}') >= ${WAVE_SPACING} else 1)"; echo $?)"
    done
    vehicles="$(count near "${log}" 2730 AmericaVehicleHumvee "${WEST_SPAWN_X}" "${y}" 80) $(count near "${log}" 2730 'GLAVehicleTechnicalChassis.*' "${EAST_SPAWN_X}" "${y}" 80)"
    early="$(count near "${log}" 1830 AmericaVehicleHumvee "${WEST_SPAWN_X}" "${y}" 80) $(count near "${log}" 1830 'GLAVehicleTechnicalChassis.*' "${EAST_SPAWN_X}" "${y}" 80)"
    check "Waves: ${corridor}: the 3rd wave brings a Humvee and a Technical (${vehicles}), the 2nd none (${early})" \
        "$([[ "${vehicles}" == "1 1" && "${early}" == "0 0" ]]; echo $?)"
    gla="$(count deaths "${log}" player2 "${GLA_WAVE}" "${AMERICA_WAVE}" 560 2440 $((y - 130)) $((y + 130)))"
    america="$(count deaths "${log}" player1 "${AMERICA_WAVE}" "${GLA_WAVE}" 560 2440 $((y - 130)) $((y + 130)))"
    check "Waves: ${corridor}: the waves meet between the bases and kill each other (GLA units killed by America's ${gla}, America's by the GLA's ${america})" \
        "$([[ "${gla}" -gt 0 && "${america}" -gt 0 ]]; echo $?)"
done
check "Waves: Burton is on the map all the time and never stealthed (seconds $(variable "${log}" Seconds), on the map $(variable "${log}" HeroSeconds), stealthed $(variable "${log}" HeroStealthedSeconds))" \
    "$([[ "$(variable "${log}" Seconds)" -gt 0 && "$(variable "${log}" HeroSeconds)" == "$(variable "${log}" Seconds)" && \
        "$(variable "${log}" HeroStealthedSeconds)" == 0 ]]; echo $?)"
check "Waves: a draw after 6000 frames (both Command Centers stand)" "$(line "${log}" '^TEST_MAP result draw frame=6000$')"
finished="$(grep -a -c -E '^TEST_MAP object_event event=object.did_finish_fight ' "${log}")"
goOn="$(grep -a -E '^TEST_MAP trigger name="Waves go on ahead" ' "${log}" | tail -1 | cut -c1-120)"
check "Waves: the engine raises object.did_finish_fight when a wave unit's fight is over (${finished} times), the map's \"Waves go on ahead\" it runs never fails (${goOn:-no state})" \
    "$([[ "${finished}" -gt 0 && "$(line "${log}" '^TEST_MAP trigger name="Waves go on ahead" .*failed=0')" == 0 ]]; echo $?)"
if [[ -f "${LOG_DIR}/waves.rep" ]]; then
    game Waves Replay -replay "${LOG_DIR}/waves.rep"
    compares="$(grep -a -c "REPLAY_CRC_COMPARE" "${LOG_DIR}/Replay.log")"
    mismatches="$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${LOG_DIR}/Replay.log")"
    check "Waves: the replay plays back with its CRCs (compared ${compares}, mismatched ${mismatches})" \
        "$([[ "${compares}" -gt 0 && "${mismatches}" == 0 ]]; echo $?)"
    # The waves walk their paths on after a fight (the owner's playtest of 28.12: a wave that fought past a waypoint
    # walked back to it; the map's "Waves go on ahead" sends them on): in the replay's trace, no wave unit
    # between the bases walking its path with its fight over goes back along its corridor from the farthest it got
    # since the fight.
    END_APP="${APP}" MAPS_DIR="${WORK}/probe" "${PROJECT_ROOT}/scripts/qa/replays/trace-replay-macos.sh" \
        "${LOG_DIR}/waves.rep" "${LOG_DIR}/waves.trace.sqlite" -noaudio -replayTracePositions 15 > "${LOG_DIR}/Trace.log" 2>&1
    read -r behind moving first <<<"$(count backtracks "${LOG_DIR}/waves.trace.sqlite" 20 2>/dev/null)"
    check "Waves: after a fight no wave unit walks back along its path (${behind:-?} of ${moving:-?} samples more than 20 back; first: ${first:--})" \
        "$([[ "${moving}" =~ ^[0-9]+$ && "${moving}" -gt 0 && "${behind}" == 0 ]]; echo $?)"
else
    check "Waves: the game recorded a replay" 1
fi

# 1a. The path order is EA's (eapath copy: the same waves without "Waves go on ahead"): after a fight a unit walks back
# to the waypoint it was walking to, as EA's units always did; the trace of the same game shows it.
play WavesEA "${WORK}/eapath" 6000 'FactionAmerica;FactionGLA' 1 -testMapAIDifficulty 'hard;easy'
started WavesEA 6000
if cp "${WORK}/home-WavesEA/user/Replays/00000000.rep" "${LOG_DIR}/waves-ea.rep" 2>/dev/null; then
    END_APP="${APP}" MAPS_DIR="${WORK}/eapath" "${PROJECT_ROOT}/scripts/qa/replays/trace-replay-macos.sh" \
        "${LOG_DIR}/waves-ea.rep" "${LOG_DIR}/waves-ea.trace.sqlite" -noaudio -replayTracePositions 15 \
        > "${LOG_DIR}/TraceEA.log" 2>&1
    read -r behind moving first <<<"$(count backtracks "${LOG_DIR}/waves-ea.trace.sqlite" 20 2>/dev/null)"
    check "WavesEA: without the map's trigger, with object.attack_move_path alone, units still walk back to their waypoint after a fight, as EA's (${behind:-?} of ${moving:-?} samples more than 20 back; first: ${first:--})" \
        "$([[ "${moving}" =~ ^[0-9]+$ && "${behind}" =~ ^[0-9]+$ && "${behind}" -gt 0 ]]; echo $?)"
else
    check "WavesEA: the game recorded a replay" 1
fi

# 1b. A tower falls: the same game, longer. The waves walk as groups at their slowest unit's speed and keep together,
# so the first tower falls near frame 15600 (on dev, with every unit walking alone, near frame 4400): 18000 frames.
TOWER_FRAMES=18000
play Towers "${WORK}/probe" "${TOWER_FRAMES}" 'FactionAmerica;FactionGLA' 1 -testMapAIDifficulty 'hard;easy'
tower="$(grep -a -m1 -E "${DEATH}(${TOWERS}) owner=player[12] " "${LOG_DIR}/Towers.log" | cut -d' ' -f3-5)"
check "Towers: a tower falls within ${TOWER_FRAMES} frames (${tower:-none})" "$([[ -n "${tower}" ]]; echo $?)"

# crcLines <log> <frame>: after that frame, every frame's logic CRC with its parts and every object's CRC.
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log" |
        awk -v after="$2" '{ split($3, frame, "="); if (frame[2] + 0 > after) print }'
}
# ending <log>: every listed object's CRC and exact position, the trigger variables, the last frame's logic CRC.
ending() {
    grep -a -E "^TEST_MAP list_object " "${LOG_DIR}/$1.log" |
        sed -E 's/^TEST_MAP list_object (id=[0-9]+) .* (crc=[0-9A-F]+ exact=[^ ]+) .*/\1 \2/'
    grep -a -E "^TEST_MAP trigger_variable " "${LOG_DIR}/$1.log"
    grep -a -E "^TEST_MAP logic_crc " "${LOG_DIR}/$1.log" | tail -1
    grep -a -E "^TEST_MAP player " "${LOG_DIR}/$1.log"
}

# 2. Save and load in the middle.
wavesRun WavesSaved -testMapCrcLog 3001-3600 -testMapSaveFrame 3000
check "WavesSaved: saved and loaded at frame 3000 with the saved CRC" \
    "$(line "${LOG_DIR}/WavesSaved.log" '^TEST_MAP save_load frame=3000 loaded_frame=3000 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
difference="$(diff <(crcLines Waves 3000) <(crcLines WavesSaved 3000) | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "WavesSaved: every frame's CRC (all parts) and every object's CRC to frame 3600 are those without the load${difference:+ (first difference: ${difference})}" \
    "$([[ -n "$(crcLines Waves 3000)" && -z "${difference}" ]]; echo $?)"
check "WavesSaved: the game ends as without the load (CRC, every unit's CRC and position, the trigger variables)" \
    "$([[ -n "$(ending Waves)" && "$(ending Waves)" == "$(ending WavesSaved)" ]]; echo $?)"

# 2b. Save and load while the first waves walk as groups (frame 1050: 5 s after they left, before they meet).
walkRun() {  # log name, more game arguments
    play "$1" "${WORK}/probe" 1500 'FactionAmerica;FactionGLA' 1 -testMapAIDifficulty 'hard;easy' \
        -testMapListObjects "${WAVE_LIST}" -testMapTrackObjects 30 -testMapCrcLog 1051-1350 "${@:2}"
}
walkRun WavesWalk
walkRun WavesWalkSaved -testMapSaveFrame 1050
check "WavesWalkSaved: saved and loaded at frame 1050, the waves walking, with the saved CRC" \
    "$(line "${LOG_DIR}/WavesWalkSaved.log" '^TEST_MAP save_load frame=1050 loaded_frame=1050 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
difference="$(diff <(crcLines WavesWalk 1050) <(crcLines WavesWalkSaved 1050) | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "WavesWalkSaved: every frame's CRC (all parts) and every object's CRC to frame 1350 are those without the load${difference:+ (first difference: ${difference})}" \
    "$([[ -n "$(crcLines WavesWalk 1050)" && -z "${difference}" ]]; echo $?)"
check "WavesWalkSaved: the game ends as without the load (CRC, every unit's CRC and position, the trigger variables)" \
    "$([[ -n "$(ending WavesWalk)" && "$(ending WavesWalk)" == "$(ending WavesWalkSaved)" ]]; echo $?)"
read -r apart frame size <<<"$(count spread "${LOG_DIR}/WavesWalkSaved.log" "${AMERICA_WAVE}" "${WEST_SPAWN_X}" "$(corridorY Middle)" 60 900 1350)"
check "WavesWalkSaved: after the load the Middle America wave still walks side by side (${size:-0} units, closest ${apart:-none} at frame ${frame:-none})" \
    "$([[ "${size}" -ge 4 ]] && python3 -I -c "import sys; sys.exit(0 if float('${apart}') >= ${WAVE_SPACING} else 1)"; echo $?)"

# 3. Burton dies and is back.
heroRun() {  # log name, more game arguments
    play "$1" "${WORK}/probe" 1800 'FactionChina;FactionGLA' 2 \
        -testMapListObjects 'AmericaInfantryColonelBurton;ChinaGattlingCannon' -testMapTrackObjects 10 \
        -testMapKill 'AmericaInfantryColonelBurton,NORMAL,300;AmericaInfantryColonelBurton,NORMAL,1200' "${@:2}"
}
heroRun Hero
log="${LOG_DIR}/Hero.log"
started Hero 1800
check "Hero: Burton enters at the GLA's hospital (HeroSpawn2, 2700,1020)" \
    "$(line "${log}" '^TEST_MAP track_object frame=10 id=[0-9]+ template=AmericaInfantryColonelBurton .* x=2700\.5 y=1020\.5 ')"
check "Hero: China's Gattling Cannons need no power (none underpowered)" \
    "$([[ "$(line "${log}" '^TEST_MAP list_object .* template=ChinaGattlingCannon .* underpowered=no ')" == 0 && \
        "$(line "${log}" '^TEST_MAP list_object .* template=ChinaGattlingCannon .* underpowered=yes ')" != 0 ]]; echo $?)"
check "Hero: Burton dies at frames 300 and 1200" \
    "$([[ "$(grep -a -c -E "${DEATH}AmericaInfantryColonelBurton owner=player0 " "${log}")" == 2 ]]; echo $?)"
for killed in 300 1200; do
    read -r frame x y <<<"$(count first "${log}" AmericaInfantryColonelBurton "${killed}")"
    check "Hero: killed at ${killed}, a new Burton stands at the hospital 10 s later (frame ${frame:-none} at ${x:-} ${y:-})" \
        "$([[ "${frame}" =~ ^[0-9]+$ && "${frame}" -ge $((killed + 300)) && "${frame}" -le $((killed + 310)) && \
            "${x%.*} ${y%.*}" == "2700 1020" ]]; echo $?)"
done
check "Hero: the map carries its respawn sound (CorridorsRespawn registered from the map file)" \
    "$(line "${log}" "^\\[MapAudio\\] registered sound 'CorridorsRespawn' ")"
respawnEffects() {  # log name, frame: the respawn sound and the camera move to the new Burton, for the human
    local respawnLog="${LOG_DIR}/$1.log"
    check "$1: at the respawn (frame $2) the human hears the respawn sound" \
        "$(line "${respawnLog}" "^TEST_MAP trigger_sound frame=$2 sound=CorridorsRespawn for=player[0-9]+ at=nowhere result=played$")"
    check "$1: at the respawn (frame $2) the human's camera glides to the new Burton at the hospital" \
        "$(line "${respawnLog}" "^TEST_MAP trigger_camera frame=$2 for=player[0-9]+ x=2700 y=1020 milliseconds=1000 ease_in=250 ease_out=250 result=moved$")"
}
for killed in 300 1200; do
    respawnEffects Hero $((killed + 300))
done
check "Hero: no other respawn sound or camera move (the start's camera move to Burton aside, section 12)" \
    "$([[ "$(grep -a -E '^TEST_MAP trigger_(sound|camera) ' "${log}" | grep -a -c -v ' milliseconds=0 ')" == 4 ]]; echo $?)"
check "Hero: the new Burton is no veteran" \
    "$(line "${log}" '^TEST_MAP list_object .* template=AmericaInfantryColonelBurton .* veterancy=0 ')"
check "Hero: the human is not defeated while Burton is dead (a draw at frame 1800)" "$(line "${log}" '^TEST_MAP result draw frame=1800$')"
heroRun HeroSaved -testMapSaveFrame 450
check "HeroSaved: saved and loaded at frame 450, in the 10 s wait, with the saved CRC" \
    "$(line "${LOG_DIR}/HeroSaved.log" '^TEST_MAP save_load frame=450 loaded_frame=450 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
check "HeroSaved: Burton is back at the same frames and the game ends as without the load" \
    "$([[ "$(count first "${log}" AmericaInfantryColonelBurton 300) $(count first "${log}" AmericaInfantryColonelBurton 1200)" == \
        "$(count first "${LOG_DIR}/HeroSaved.log" AmericaInfantryColonelBurton 300) $(count first "${LOG_DIR}/HeroSaved.log" AmericaInfantryColonelBurton 1200)" && \
        -n "$(ending Hero)" && "$(ending Hero)" == "$(ending HeroSaved)" ]]; echo $?)"

for killed in 300 1200; do
    respawnEffects HeroSaved $((killed + 300))
done

# 4. The hospital.
play Hospital "${WORK}/hospital" 240 'FactionAmerica;FactionChina' 1 \
    -testMapListObjects 'AmericaInfantryColonelBurton;AmericaInfantryRanger;AmericaVehicleHumvee;GLAInfantryJarmenKell;CorridorsHospital'
log="${LOG_DIR}/Hospital.log"
started Hospital 240
unit() {  # template, x digits regex, y digits regex: its "health max_health" at the end
    grep -a -m1 -E "^TEST_MAP list_object .* template=$1 .* x=$2\.[0-9] y=$3\.[0-9] .* contained=no " "${log}" |
        tr ' ' '\n' | sed -n -E 's/^(max_)?health=//p' | paste -sd' ' -
}
burton="$(unit AmericaInfantryColonelBurton '[23][0-9][0-9]' '10[0-9][0-9]')"
near="$(unit AmericaInfantryRanger '[23][0-9][0-9]' '10[0-9][0-9]')"
humvee="$(unit AmericaVehicleHumvee '[23][0-9][0-9]' '10[0-9][0-9]')"
far="$(unit AmericaInfantryRanger '4[0-9][0-9]' '7[0-9][0-9]')"
check "Hospital: next to it Burton (${burton:-none}), a Ranger (${near:-none}) and a Humvee (${humvee:-none}) are healed from half to full health" \
    "$([[ "${burton}" == "200.0 200.0" && "${near}" == "180.0 180.0" && "${humvee}" == "240.0 240.0" ]]; echo $?)"
check "Hospital: a Ranger away from it is not healed (${far:-none})" "$([[ "${far}" == "90.0 180.0" ]]; echo $?)"
decals="$(grep -a -c -E '^TEST_MAP radius_decal id=[0-9]+ template=CorridorsHospital radius=238\.0$' "${log}")"
check "Hospital: both hospitals show their healing radius on the ground (a radius decal at the ring of 200: ${decals})" \
    "$([[ "${decals}" == 2 ]]; echo $?)"
check "Hospital: Jarmen Kell is stealthed (seconds $(variable "${log}" KellStealthedSeconds)), Burton never ($(variable "${log}" HeroStealthedSeconds))" \
    "$([[ "$(variable "${log}" KellStealthedSeconds)" -gt 0 && "$(variable "${log}" HeroStealthedSeconds)" == 0 ]]; echo $?)"

# 5. Burton walks the corridors and climbs no cliff (the owner's playtest of 28.12: ordered east in the top corridor
# his path went over the cliff to the south and he got stuck climbing it; ordered onto the cliff's top south of the
# middle corridor he climbed it). The map takes his cliff locomotor away (map.ini): both stay on the corridors' ground
# (10 high, the cliffs' tops 50), the first reaches his goal by the corridor.
play Climb "${WORK}/climb" 2400 'FactionAmerica;FactionChina' 2 \
    -testMapListObjects 'AmericaInfantryColonelBurton' -testMapTrackObjects 15
log="${LOG_DIR}/Climb.log"
started Climb 2400
read -r highest frame x y <<<"$(count route "${log}" AmericaInfantryColonelBurton 1565 1190)"
check "Climb: Burton ordered east in the top corridor (1565,1190 to 2779,1021) stays on the ground (highest ${highest:-none} at frame ${frame:-}) and gets there (${x:-} ${y:-})" \
    "$([[ -n "${y}" && "${highest%.*}" -le 15 && "${x%.*}" -ge 2700 && "${y%.*}" -le 1100 ]]; echo $?)"
read -r highest frame x y <<<"$(count route "${log}" AmericaInfantryColonelBurton 2293 720)"
check "Climb: Burton ordered onto the cliff south of the middle corridor (2192,581) does not climb it (highest ${highest:-none} at frame ${frame:-}, stops at ${x:-} ${y:-})" \
    "$([[ -n "${y}" && "${highest%.*}" -le 15 && "${y%.*}" -ge 620 ]]; echo $?)"

# 6. Victory.
play VictoryTeam1 "${WORK}/maps" 1500 'FactionAmerica;FactionChina' 1 -testMapKill 'ChinaCommandCenter,NORMAL,600'
check "VictoryTeam1: China's Command Center destroyed: the human and America win at once" \
    "$(line "${LOG_DIR}/VictoryTeam1.log" '^TEST_MAP result winner=player0;player1 frame=600$')"
play VictoryTeam2 "${WORK}/maps" 1500 'FactionAmerica;FactionChina' 2 -testMapKill 'ChinaCommandCenter,NORMAL,600'
check "VictoryTeam2: China's Command Center destroyed: the human on China's team loses with China, America wins" \
    "$(line "${LOG_DIR}/VictoryTeam2.log" '^TEST_MAP result winner=player1 frame=600$')"

# 7. The hero's levels.
levelsRun() {  # log name, frames, more game arguments
    play "$1" "${WORK}/levels" "$2" 'FactionAmerica;FactionChina' 1 \
        -testMapListObjects 'AmericaInfantryColonelBurton;ChinaInfantryHacker' "${@:3}"
}
humanIndex() {  # log: the human's player index
    grep -a -m1 -E '^TEST_MAP slot index=0 ' "$1" | sed -E 's/.* player_index=([0-9]+) .*/\1/'
}
burton() {  # log, field: Burton's field in his last list_object line
    grep -a -E '^TEST_MAP list_object .* template=AmericaInfantryColonelBurton ' "$1" | tail -1 | tr ' ' '\n' |
        sed -n -E "s/^$2=//p"
}
levelsRun Levels 1200 -testMapKill 'AmericaInfantryColonelBurton,NORMAL,750' -testMapTrackObjects 10 \
    -testMapFloatingTextLog
log="${LOG_DIR}/Levels.log"
started Levels 1200
human="$(humanIndex "${log}")"
kills="$(grep -a -E "${DEATH}ChinaInfantryHacker .* killer_template=AmericaInfantryColonelBurton " "${log}" |
    sed -E 's/^TEST_MAP death frame=([0-9]+) .*/\1/' | paste -sd' ' -)"
check "Levels: Burton kills the eight hackers (frames ${kills:-none})" "$([[ "$(wc -w <<<"${kills}" | tr -d ' ')" == 8 ]]; echo $?)"
read -r _ second _ _ fifth _ _ eighth <<<"${kills}"
gained="$(grep -a -E "^TEST_MAP player_event event=player.did_gain_level frame=[0-9]+ player=${human} " "${log}" |
    sed -E 's/.* frame=([0-9]+) .* level=([0-9]+)$/\1:\2/' | paste -sd' ' -)"
check "Levels: the human gains level 2 at the second kill, 3 at the fifth, 4 at the eighth, each once (${gained:-none})" \
    "$([[ -n "${eighth}" && "${gained}" == "${second}:2 ${fifth}:3 ${eighth}:4" ]]; echo $?)"
check "Levels: nobody else gains a level" \
    "$([[ "$(grep -a -c -E '^TEST_MAP player_event event=player.did_gain_level ' "${log}")" == 3 ]]; echo $?)"
check "Levels: the map's triggers see it (LevelsGained $(variable "${log}" LevelsGained), LastLevel $(variable "${log}" LastLevel))" \
    "$([[ "$(variable "${log}" LevelsGained)" == 3 && "$(variable "${log}" LastLevel)" == 4 ]]; echo $?)"
experience="$(grep -a -E "^TEST_MAP general_level index=${human} " "${log}" | tail -1 | cut -d' ' -f4-)"
check "Levels: the human's general's experience is the eight kills' 400 at level 4 of the map's ten (${experience:-none})" \
    "$([[ "${experience}" == "level=4 experience=400 level_points=390 next_level_points=580" ]]; echo $?)"
check "Levels: still no general's point or power for anybody" \
    "$([[ "$(grep -a -c -E '^TEST_MAP general index=[0-9]+ rank=[0-9]+ general_points=0 powers=-$' "${log}")" == "$(grep -a -c -E '^TEST_MAP general index=' "${log}")" ]]; echo $?)"
check "Levels: Burton dies at frame 750, a new one is back at frame 1050" \
    "$([[ "$(grep -a -c -E "${DEATH}AmericaInfantryColonelBurton owner=player0 " "${log}")" == 1 && \
        "$(count first "${log}" AmericaInfantryColonelBurton 750 | cut -d' ' -f1)" =~ ^10(5[0-9]|60)$ ]]; echo $?)"
check "Levels: the new Burton has the level's health (350 at level 4), no veterancy and the level's damage bonus (30%) (health $(burton "${log}" health)/$(burton "${log}" max_health), veterancy $(burton "${log}" veterancy))" \
    "$([[ "$(burton "${log}" max_health)" == 350.0 && "$(burton "${log}" health)" == 350.0 && "$(burton "${log}" veterancy)" == 0 && \
        "$(line "${log}" '^TEST_MAP damage_bonus id=[0-9]+ template=AmericaInfantryColonelBurton percent=30$')" == 0 ]]; echo $?)"
levelsRun LevelsAlive 900
cp "${WORK}/home-LevelsAlive/user/Replays/00000000.rep" "${LOG_DIR}/levels.rep" 2>/dev/null
log="${LOG_DIR}/LevelsAlive.log"
check "LevelsAlive: Burton alive after the eight kills is elite, his health the level's 350 with the elite's 130% (health $(burton "${log}" health)/$(burton "${log}" max_health), veterancy $(burton "${log}" veterancy)), damage bonus 30%" \
    "$([[ "$(burton "${log}" max_health)" == 455.0 && "$(burton "${log}" veterancy)" == 2 && \
        "$(line "${log}" '^TEST_MAP damage_bonus id=[0-9]+ template=AmericaInfantryColonelBurton percent=30$')" == 0 ]]; echo $?)"
levelsRun LevelsSaved 1200 -testMapKill 'AmericaInfantryColonelBurton,NORMAL,750' -testMapTrackObjects 10 -testMapSaveFrame 450
check "LevelsSaved: saved and loaded at frame 450, at level 3, with the saved CRC" \
    "$(line "${LOG_DIR}/LevelsSaved.log" '^TEST_MAP save_load frame=450 loaded_frame=450 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
check "LevelsSaved: the game ends as without the load (CRC, every unit's CRC and position, the trigger variables, the experience)" \
    "$([[ -n "$(ending Levels)" && "$(ending Levels)" == "$(ending LevelsSaved)" && \
        "$(grep -a -E '^TEST_MAP general_level ' "${LOG_DIR}/Levels.log")" == "$(grep -a -E '^TEST_MAP general_level ' "${LOG_DIR}/LevelsSaved.log")" ]]; echo $?)"
if [[ -f "${LOG_DIR}/levels.rep" ]]; then
    game LevelsAlive LevelsReplay -replay "${LOG_DIR}/levels.rep"
    compares="$(grep -a -c "REPLAY_CRC_COMPARE" "${LOG_DIR}/LevelsReplay.log")"
    mismatches="$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${LOG_DIR}/LevelsReplay.log")"
    check "LevelsAlive: the replay plays back with its CRCs (compared ${compares}, mismatched ${mismatches})" \
        "$([[ "${compares}" -gt 0 && "${mismatches}" == 0 ]]; echo $?)"
else
    check "Levels: the game recorded a replay" 1
fi
DAMAGE_FRAMES=240
dozerLoss() {  # log: the health the dozer lost by the end
    grep -a -m1 -E '^TEST_MAP list_object .* template=AmericaVehicleDozer ' "$1" | tr ' ' '\n' |
        sed -n -E 's/^(max_)?health=//p' | paste -sd' ' - | awk '{ printf "%.1f", $2 - $1 }'
}
play DamagePlain "${WORK}/plain" "${DAMAGE_FRAMES}" 'FactionAmerica;FactionChina' 1 \
    -testMapListObjects 'AmericaInfantryColonelBurton;AmericaVehicleDozer'
play DamageBonus "${WORK}/damage" "${DAMAGE_FRAMES}" 'FactionAmerica;FactionChina' 1 \
    -testMapListObjects 'AmericaInfantryColonelBurton;AmericaVehicleDozer'
plain="$(dozerLoss "${LOG_DIR}/DamagePlain.log")"
bonus="$(dozerLoss "${LOG_DIR}/DamageBonus.log")"
check "Damage: with a damage bonus of 50% Burton takes 1.5 times the health off the dozer in the same time (${plain:-none} without, ${bonus:-none} with)" \
    "$(python3 -I -c "import sys; p, b = float('${plain:-0}'), float('${bonus:-0}'); sys.exit(0 if p > 0 and abs(b - 1.5 * p) < 0.5 else 1)"; echo $?)"

# 8. Money: the map's first values (corridors.etg, "Money rules").
KILL_BOUNTY_PERCENT=20
INCOME=50
STRUCTURE_BOUNTY=200
money() {  # log, player name: his money at the end
    grep -a -E "^TEST_MAP player index=[0-9]+ name='$2' " "$1" | tail -1 | sed -E 's/.* money=([0-9]+) .*/\1/'
}
earned() {  # log, player name: the money the score counts as earned (supplies, bounties; not the triggers' money)
    grep -a -E "^TEST_MAP player index=[0-9]+ name='$2' " "$1" | tail -1 | sed -E 's/.* earned=([0-9]+)$/\1/'
}
paid() {  # log, teams, player name: what the log's deaths paid him by the map's bounties
    count bounties "$1" "${KILL_BOUNTY_PERCENT}" "${STRUCTURE_BOUNTY}" "(${TOWERS}|[A-Za-z]+CommandCenter)" "$2" |
        tr ' ' '\n' | sed -n -E "s/^$3=//p"
}
SALVAGE_MAXIMUM=75  # a GLA salvage crate's money at most (Crate.ini, SalvageCrate: MinMoney 25, MaxMoney 75)
moneyChecks() {  # log name, teams, the GLA's player or -: every player's money is the income of the waves sent plus
    # his bounties; the GLA's units also pick up the salvage crates of the enemy vehicles they kill (EA's
    # SalvageCrateData: money for an infantry, an upgrade for a vehicle), at most SALVAGE_MAXIMUM each
    local moneyLog="${LOG_DIR}/$1.log" incomes player expected actual vehicles
    incomes="$(variable "${moneyLog}" WaveNumber)"
    for player in player0 player1 player2; do
        expected=$((INCOME * ${incomes:-0} + $(paid "${moneyLog}" "$2" "${player}")))
        actual="$(money "${moneyLog}" "${player}")"
        if [[ "${player}" == "$3" ]]; then
            vehicles="$(grep -a -c -E "${DEATH}[A-Za-z]*(Vehicle|Tank)[A-Za-z]* owner=player[0-9]+ .* killer_owner=${player} " "${moneyLog}")"
            check "$1: ${player} (the GLA) has ${INCOME} x ${incomes:-none} income plus his bounties, ${expected}, and at most ${SALVAGE_MAXIMUM} more for each of the ${vehicles} enemy vehicles his units killed (${actual:-none})" \
                "$([[ "${incomes}" =~ ^[1-9][0-9]*$ && "${actual}" =~ ^[0-9]+$ && "${actual}" -ge "${expected}" && \
                    "${actual}" -le $((expected + SALVAGE_MAXIMUM * vehicles)) ]]; echo $?)"
            continue
        fi
        check "$1: ${player} has ${INCOME} x ${incomes:-none} income plus his bounties, ${expected} (${actual:-none})" \
            "$([[ "${incomes}" =~ ^[1-9][0-9]*$ && "${actual}" == "${expected}" ]]; echo $?)"
    done
}
log="${LOG_DIR}/Levels.log"
check "Money: Levels: the eight hackers (625 each) Burton kills pay the human 8 x 125 = 1000 and his ally and the hackers' player nothing ($(paid "${log}" 'player0,player1;player2' player0) $(paid "${log}" 'player0,player1;player2' player1) $(paid "${log}" 'player0,player1;player2' player2), the score's earned $(earned "${log}" player0))" \
    "$([[ "$(paid "${log}" 'player0,player1;player2' player0) $(paid "${log}" 'player0,player1;player2' player1) $(paid "${log}" 'player0,player1;player2' player2)" == "1000 0 0" && \
        "$(earned "${log}" player0)" == 1000 ]]; echo $?)"
moneyChecks Levels 'player0,player1;player2' -
moneyChecks Waves 'player0,player1;player2' player2
check "Money: Waves: both computer players' wave units and towers earned bounties ($(paid "${LOG_DIR}/Waves.log" 'player0,player1;player2' player1) and $(paid "${LOG_DIR}/Waves.log" 'player0,player1;player2' player2))" \
    "$([[ "$(paid "${LOG_DIR}/Waves.log" 'player0,player1;player2' player1)" -gt 0 && "$(paid "${LOG_DIR}/Waves.log" 'player0,player1;player2' player2)" -gt 0 ]]; echo $?)"
moneyChecks Towers 'player0,player1;player2' player2
towerKiller="$(grep -a -m1 -E "${DEATH}(${TOWERS}) owner=player[12] " "${LOG_DIR}/Towers.log" | sed -n -E 's/.* killer_owner=([^ ]+) .*/\1/p')"
check "Money: Towers: the first tower fallen was killed by an enemy's object (${towerKiller:-none}), so its team got the structure bounty" \
    "$([[ "${towerKiller}" =~ ^player[012]$ ]]; echo $?)"

# 9. The shop and Burton's items.
HERO=AmericaInfantryColonelBurton
SHOP_ORDERS="Shop1,Command_CorridorsBuyHealKit,60;Shop1,Command_CorridorsBuyCamouflage,120"
SHOP_ORDERS+=";Shop1,Command_CorridorsBuyHealKit,150;Shop1,Command_CorridorsBuyHealKit,165"
SHOP_ORDERS+=";Shop1,Command_CorridorsBuyAirStrike,180;Shop1,Command_CorridorsBuyAirStrike,185"
SHOP_ORDERS+=";Shop1,Command_CorridorsBuyCamouflage,195"
SHOP_ORDERS+=";Shop2,Command_CorridorsBuyAirStrike,210"
SHOP_ORDERS+=";${HERO},Command_CorridorsInventorySlot1,240"
SHOP_ORDERS+=";${HERO},Command_CorridorsInventorySlot2,300,1000,750;${HERO},Command_CorridorsInventorySlot2,345,1000,750"
SHOP_ORDERS+=";${HERO},Command_CorridorsInventorySlot1,360;${HERO},Command_CorridorsInventorySlot2,375,1000,750"
SHOP_ORDERS+=";${HERO},Command_CorridorsInventorySlot1,390"
for frame in 420 435 450 465 480 495; do
    SHOP_ORDERS+=";Shop1,Command_CorridorsBuyHealKit,${frame}"
done
SHOP_ORDERS+=";Shop1,Command_CorridorsBuyHealKit,720"
shopRun() {  # log name, more game arguments
    play "$1" "${WORK}/shop" 800 'FactionAmerica;FactionChina' 1 -testMapListObjects "${HERO};CorridorsShop;AmericaJetA10Thunderbolt" \
        -testMapBuild "${SHOP_ORDERS}" "${@:2}"
}
shopRun Shop -testMapTrackObjects 30
log="${LOG_DIR}/Shop.log"
started Shop 800
purchases() {  # log: the purchases' "item result money" in order
    grep -a -E '^TEST_MAP purchase ' "$1" | sed -E 's/.* item=([^ ]*) hero=[0-9]+ result=([^ ]*) money=([0-9]+).*/\1 \2 \3/' |
        sed -E 's/Upgrade_Corridors//' | paste -sd',' -
}
uses() {  # log: the uses' "slot item charges ready" in order
    grep -a -E '^TEST_MAP use_item ' "$1" | sed -E 's/.* slot=([0-9]+) item=([^ ]*) charges=([0-9]+) ready=([a-z]+).*/\1 \2 \3 \4/' |
        sed -E 's/Upgrade_Corridors//' | paste -sd',' -
}
bought="$(purchases "${log}")"
EXPECTED_PURCHASES="HealKit notEnoughMoney 0,Camouflage bought 2600,HealKit bought 2450,HealKit bought 2300"
EXPECTED_PURCHASES+=",AirStrike bought 1800,AirStrike bought 1300,Camouflage noRoom 1300,AirStrike notACustomer 1300"
EXPECTED_PURCHASES+=",HealKit bought 1150,HealKit bought 1000,HealKit bought 850,HealKit bought 700,HealKit bought 550"
EXPECTED_PURCHASES+=",HealKit noRoom 550,HealKit noHeroInRange 550"
check "Shop: the purchases in order (item, result, money after): ${bought:-none}" \
    "$([[ "${bought}" == "${EXPECTED_PURCHASES}" ]]; echo $?)"
used="$(uses "${log}")"
check "Shop: the slots' uses (slot, item, charges before, ready): heal kit in slot 1 (Z) with 2, the air strike in slot 2 (X) with 2 and 1.5 s later with its last one (no cooldown), the heal kit's last charge, then both slots empty: ${used:-none}" \
    "$([[ "${used}" == "1 HealKit 2 yes,2 AirStrike 2 yes,2 AirStrike 1 yes,1 HealKit 1 yes,2  0 no,1  0 no" ]]; echo $?)"
check "Shop: object.item_charges at 9 s: camouflage 1 (permanent), heal kit 1, air strike 2; at 13 s the heal kit is used up (0); at 17 s 5 heal kits (the stack's limit) ($(variable "${log}" CamouflageAt9) $(variable "${log}" HealKitAt9) $(variable "${log}" AirStrikeAt9) $(variable "${log}" HealKitAt13) $(variable "${log}" HealKitAt17))" \
    "$([[ "$(variable "${log}" CamouflageAt9) $(variable "${log}" HealKitAt9) $(variable "${log}" AirStrikeAt9) $(variable "${log}" HealKitAt13) $(variable "${log}" HealKitAt17)" == "1 1 2 0 5" ]]; echo $?)"
check "Shop: object.did_buy_item for each of the 10 purchases, not for a refused one ($(variable "${log}" ItemsBought))" \
    "$([[ "$(variable "${log}" ItemsBought)" == 10 ]]; echo $?)"
check "Shop: the air strike came: an A-10 of the human's over the map after the use (frame 300)" \
    "$(line "${log}" '^TEST_MAP track_object frame=(3[3-9]|[4-7][0-9])[0-9] id=[0-9]+ template=AmericaJetA10Thunderbolt ')"
check "Shop: Burton is not stealthed before the camouflage, stealthed with it ($(variable "${log}" StealthedBeforeCamouflage) s before, $(variable "${log}" StealthedWithCamouflage) s of 22 with it)" \
    "$([[ "$(variable "${log}" StealthedBeforeCamouflage)" == 0 && "$(variable "${log}" StealthedWithCamouflage)" -ge 18 ]]; echo $?)"
pictures="$(python3 -I - "${log}" <<'PY'
import re, sys
cameos, templates = {}, {}
for line in open(sys.argv[1], encoding="latin-1"):
    if line.startswith("TEST_MAP model_cameo "):
        fields = dict(re.findall(r"(\w+)=(\S+)", line))
        cameos[fields["image"]] = fields
    elif line.startswith("TEST_MAP list_template "):
        fields = dict(re.findall(r"(\w+)=(\S+)", line))
        templates[fields["template"]] = fields
def drawn(image, model):  # a picture drawn from the model at its size, without warnings, the model on a quarter of it
    cameo = cameos.get(image)
    if cameo is None:
        return False
    width, height = (int(v) for v in cameo["size"].split("x"))
    return (cameo["models"] == model and cameo["picture"] == cameo["size"] and cameo["warnings"] == "0" and
            int(cameo["model_pixels"]) >= width * height // 4)
shop = templates.get("CorridorsShop", {})
ok = (shop.get("button_image") == "CorridorsShopButton" and shop.get("portrait") == "CorridorsShopPortrait" and
      drawn("CorridorsShopButton", "CBGShop") and drawn("CorridorsShopPortrait", "CBGShop") and
      drawn("CorridorsHealKitButton", "PMHlthCrate"))
print(("0 " if ok else "1 ") + "shop %s/%s, %s" % (shop.get("button_image"), shop.get("portrait"), ", ".join(
    "%s %s %s px %s warnings %s" % (name, c["models"], c["size"], c["model_pixels"], c["warnings"])
    for name, c in sorted(cameos.items()) if name.startswith("Corridors")) or "no map pictures"))
PY
)"
check "Shop: the pictures: the shop's own (its building, not the Black Market's), the heal kit a first aid kit (the health crate, not the wrench), drawn from the models (${pictures#* })" \
    "${pictures%% *}"
# The purchases and the uses are orders of the message stream as a network game sends them: the replay, made of the
# same messages, plays them back with the same CRCs.
if cp "${WORK}/home-Shop/user/Replays/00000000.rep" "${LOG_DIR}/shop.rep" 2>/dev/null; then
    game Shop ShopReplay -replay "${LOG_DIR}/shop.rep"
    compares="$(grep -a -c "REPLAY_CRC_COMPARE" "${LOG_DIR}/ShopReplay.log")"
    mismatches="$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${LOG_DIR}/ShopReplay.log")"
    check "Shop: the replay (the purchases' and the uses' messages) plays back with its CRCs (compared ${compares}, mismatched ${mismatches})" \
        "$([[ "${compares}" -gt 0 && "${mismatches}" == 0 ]]; echo $?)"
else
    check "Shop: the game recorded a replay" 1
fi
shopRun ShopSaved -testMapCrcLog 251-600 -testMapSaveFrame 250
shopRun ShopUnsaved -testMapCrcLog 251-600
check "ShopSaved: saved and loaded at frame 250 (items owned, the heal kit used) with the saved CRC" \
    "$(line "${LOG_DIR}/ShopSaved.log" '^TEST_MAP save_load frame=250 loaded_frame=250 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
difference="$(diff <(crcLines ShopUnsaved 250) <(crcLines ShopSaved 250) | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "ShopSaved: every frame's CRC and every object's CRC to frame 600 are those without the load${difference:+ (first difference: ${difference})}" \
    "$([[ -n "$(crcLines ShopUnsaved 250)" && -z "${difference}" ]]; echo $?)"
check "ShopSaved: the same purchases, uses and ending as without the load" \
    "$([[ "$(purchases "${LOG_DIR}/ShopSaved.log")" == "${EXPECTED_PURCHASES}" && \
        "$(uses "${LOG_DIR}/ShopSaved.log")" == "$(uses "${log}")" && \
        -n "$(ending ShopUnsaved)" && "$(ending ShopUnsaved)" == "$(ending ShopSaved)" ]]; echo $?)"

# 10. The cash bounty's floating text only for the player who got the money (map.ini's GameData).
TEAMS='player0,player1;player2'
read -r texts textMoney <<<"$(count bounty_texts "${LOG_DIR}/Levels.log" '*')"
read -r humanTexts _ <<<"$(count bounty_texts "${LOG_DIR}/Levels.log" player0)"
check "BountyText: Levels: the human is shown +\$125 for each of Burton's eight kills (${texts:-none} texts, ${textMoney:-none} in all, ${humanTexts:-none} his)" \
    "$([[ "${texts} ${textMoney} ${humanTexts}" == "8 1000 8" ]]; echo $?)"
bountyTexts() {  # log name, players whose bounties the human is shown: the check of the texts against the deaths
    local textLog="${LOG_DIR}/$1.log" player kills money expectedCount=0 expectedMoney=0 shownCount shownMoney humanCount
    for player in ${2}; do
        read -r kills money <<<"$(count kill_bounties "${textLog}" "${KILL_BOUNTY_PERCENT}" "${TEAMS}" "${player}")"
        expectedCount=$((expectedCount + kills))
        expectedMoney=$((expectedMoney + money))
    done
    read -r shownCount shownMoney <<<"$(count bounty_texts "${textLog}" '*')"
    read -r humanCount _ <<<"$(count bounty_texts "${textLog}" player0)"
    check "BountyText: $1: the human is shown the bounties of ${2// /, } by the deaths of the log (${expectedCount} kills, ${expectedMoney}): ${shownCount:-none} texts, ${shownMoney:-none}, ${humanCount:-none} on his screen" \
        "$([[ "${shownCount} ${shownMoney}" == "${expectedCount} ${expectedMoney}" && "${humanCount}" == "${shownCount}" ]]; echo $?)"
}
bountyTexts Waves player0
read -r allyKills _ <<<"$(count kill_bounties "${LOG_DIR}/Waves.log" "${KILL_BOUNTY_PERCENT}" "${TEAMS}" player1)"
read -r enemyKills _ <<<"$(count kill_bounties "${LOG_DIR}/Waves.log" "${KILL_BOUNTY_PERCENT}" "${TEAMS}" player2)"
check "BountyText: Waves: the computer players got bounties the human was not shown (${allyKills:-none} and ${enemyKills:-none} kills)" \
    "$([[ "${allyKills}" -gt 0 && "${enemyKills}" -gt 0 ]]; echo $?)"
play WavesEaText "${WORK}/eatext" 3000 'FactionAmerica;FactionGLA' 1 -testMapAIDifficulty 'hard;easy' \
    -testMapFloatingTextLog
started WavesEaText 3000
bountyTexts WavesEaText 'player0 player1 player2'
read -r eaTexts _ <<<"$(count bounty_texts "${LOG_DIR}/WavesEaText.log" '*')"
check "BountyText: WavesEaText: the game's way shows the human other players' bounties (${eaTexts:-none} texts)" \
    "$([[ "${eaTexts}" -gt 0 ]]; echo $?)"

# 11. Burton's items stay his.
KEEP_ORDERS="Shop1,Command_CorridorsBuyCamouflage,120;Shop1,Command_CorridorsBuyHealKit,150"
KEEP_ORDERS+=";Shop1,Command_CorridorsBuyHealKit,165;Shop1,Command_CorridorsBuyAirStrike,180"
KEEP_ORDERS+=";Shop1,Command_CorridorsBuyAirStrike,185"
KEEP_ORDERS+=";${HERO},Command_CorridorsInventorySlot2,210,1000,750;${HERO},Command_CorridorsInventorySlot1,240"
KEEP_ORDERS+=";${HERO},Command_CorridorsInventorySlot2,700,1000,750;${HERO},Command_CorridorsInventorySlot1,720"
KEEP_ORDERS+=";${HERO},Command_CorridorsInventorySlot2,3850,1000,750"
keepRun() {  # log name, more game arguments
    play "$1" "${WORK}/keep" 4200 'FactionAmerica;FactionChina' 1 -testMapListObjects "${HERO};AmericaJetA10Thunderbolt" \
        -testMapBuild "${KEEP_ORDERS}" -testMapKill "${HERO},NORMAL,300" "${@:2}"
}
keepRun Keep -testMapTrackObjects 30
log="${LOG_DIR}/Keep.log"
started Keep 4200
check "Keep: the purchases: the camouflage, two heal kits and two air strikes ($(purchases "${log}"))" \
    "$([[ "$(purchases "${log}")" == "Camouflage bought 2600,HealKit bought 2450,HealKit bought 2300,AirStrike bought 1800,AirStrike bought 1300" ]]; echo $?)"
check "Keep: Burton dies at frame 300, a new one is back at frame 600 (tracked each 30 frames)" \
    "$([[ "$(grep -a -c -E "${DEATH}${HERO} owner=player0 " "${log}")" == 1 && \
        "$(count first "${log}" "${HERO}" 300 | cut -d' ' -f1)" =~ ^6[0-3][0-9]$ ]]; echo $?)"
kept="$(variable "${log}" CamouflageAt9) $(variable "${log}" HealKitAt9) $(variable "${log}" AirStrikeAt9)"
kept+=" $(variable "${log}" CamouflageAt22) $(variable "${log}" HealKitAt22) $(variable "${log}" AirStrikeAt22)"
check "Keep: object.item_charges before the death (9 s) and of the new Burton (22 s): the camouflage, 1 heal kit, 1 air strike both times (${kept})" \
    "$([[ "${kept}" == "1 1 1 1 1 1" ]]; echo $?)"
used="$(uses "${log}")"
check "Keep: the uses (slot, item, charges before, ready): the new Burton's heal kit in slot 1 and his air strike in slot 2 with their last charges, then slot 2 empty at 3850: ${used:-none}" \
    "$([[ "${used}" == "2 AirStrike 2 yes,1 HealKit 2 yes,2 AirStrike 1 yes,1 HealKit 1 yes,2  0 no" ]]; echo $?)"
read -r strikeAfterRespawn _ <<<"$(count first "${log}" AmericaJetA10Thunderbolt 700)"
read -r strikeAfterEmpty _ <<<"$(count first "${log}" AmericaJetA10Thunderbolt 3850)"
check "Keep: the new Burton's strike at frame 700 calls an A-10 (the first new one after frame 700 at frame ${strikeAfterRespawn:-none}), the refused use at 3850 none (${strikeAfterEmpty:-none})" \
    "$([[ "${strikeAfterRespawn}" =~ ^[0-9]+$ && "${strikeAfterRespawn}" -lt 1300 && "${strikeAfterEmpty}" == none ]]; echo $?)"
check "Keep: Burton stealthed with the camouflage before his death ($(variable "${log}" StealthedBeforeDeath) s of 5), the new Burton too ($(variable "${log}" StealthedAfterRespawn) s)" \
    "$([[ "$(variable "${log}" StealthedBeforeDeath)" -ge 3 && "$(variable "${log}" StealthedAfterRespawn)" -ge 60 ]]; echo $?)"
keepRun KeepSaved -testMapCrcLog 451-1000 -testMapSaveFrame 450
keepRun KeepUnsaved -testMapCrcLog 451-1000
check "KeepSaved: saved and loaded at frame 450 (Burton dead, the human keeps his items) with the saved CRC" \
    "$(line "${LOG_DIR}/KeepSaved.log" '^TEST_MAP save_load frame=450 loaded_frame=450 crc_before=([0-9A-F]{8}) crc_after=\1 ')"
difference="$(diff <(crcLines KeepUnsaved 450) <(crcLines KeepSaved 450) | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "KeepSaved: every frame's CRC and every object's CRC to frame 1000 are those without the load${difference:+ (first difference: ${difference})}" \
    "$([[ -n "$(crcLines KeepUnsaved 450)" && -z "${difference}" ]]; echo $?)"
check "KeepSaved: the new Burton has the same items and uses, and the game ends as without the load" \
    "$([[ "$(uses "${LOG_DIR}/KeepSaved.log")" == "$(uses "${log}")" && \
        -n "$(ending KeepUnsaved)" && "$(ending KeepUnsaved)" == "$(ending KeepSaved)" ]]; echo $?)"

# 12. The start camera: on the human's Burton from the first frame, wherever his team starts.
START_CAMERA_DISTANCE=30  # world units: the camera's point and Burton's (his spawn point is half a cell off a cell)
startCamera() {  # log name, the computer players' starts, the human's team, the hospital's x
    play "$1" "${WORK}/maps" 30 'FactionAmerica;FactionGLA' "$3" -testMapAIStart "$2" -testMapCamera \
        -testMapListObjects AmericaInfantryColonelBurton -testMapTrackObjects 1
    local cameraLog="${LOG_DIR}/$1.log" frame hero camera
    started "$1" 30
    check "$1: Burton enters at his team's hospital (x $4)" \
        "$(line "${cameraLog}" "^TEST_MAP track_object frame=1 id=[0-9]+ template=AmericaInfantryColonelBurton .* x=$4\\.[05] y=1020\\.[05] ")"
    check "$1: the trigger's move to Burton at once is the human's (the start's camera move)" \
        "$(line "${cameraLog}" "^TEST_MAP trigger_camera frame=[01] for=player[0-9]+ x=$4 y=1020 milliseconds=0 ease_in=0 ease_out=0 result=moved$")"
    for frame in 1 2; do
        hero="$(grep -a -E "^TEST_MAP track_object frame=1 id=[0-9]+ template=AmericaInfantryColonelBurton " "${cameraLog}" | \
            head -1 | sed -E 's/.* x=([0-9.-]+) y=([0-9.-]+) .*/\1 \2/')"
        camera="$(grep -a -E '^TEST_MAP camera frame=[0-9]+ ' "${cameraLog}" | \
            awk -v frame="${frame}" '{ split($3, f, "="); if (f[2] + 0 <= frame) { last = $0 } } END { print last }' | \
            sed -E 's/.* x=([0-9.-]+) y=([0-9.-]+)$/\1 \2/')"
        check "$1: at frame ${frame} the human's camera looks at his Burton (camera ${camera:-none}, Burton ${hero:-none})" \
            "$(python3 -I -c "import sys; c, h = '${camera}'.split(), '${hero}'.split(); sys.exit(0 if len(c) == 2 and len(h) == 2 and ((float(c[0]) - float(h[0])) ** 2 + (float(c[1]) - float(h[1])) ** 2) ** 0.5 <= ${START_CAMERA_DISTANCE} else 1)"; echo $?)"
    done
}
startCamera StartCameraWestTeam1 '1;2' 1 300
startCamera StartCameraWestTeam2 '2;1' 2 300
startCamera StartCameraEastTeam1 '2;1' 1 2700
startCamera StartCameraEastTeam2 '1;2' 2 2700

# 13. Burton selected at the start: the human's first click on the ground moves him.
START_SELECT_X=420
START_SELECT_Y=1100
play StartSelect "${WORK}/maps" 450 'FactionAmerica;FactionGLA' 1 -testMapMove "${START_SELECT_X},${START_SELECT_Y},30" \
    -testMapListObjects AmericaInfantryColonelBurton -testMapTrackObjects 30
log="${LOG_DIR}/StartSelect.log"
started StartSelect 450
check "StartSelect: the map's \"Burton enters\" selects Burton for the human (the trigger's selection is his)" \
    "$(line "${log}" '^TEST_MAP trigger_select frame=[01] object=[0-9]+ for=player[0-9]+ result=selected$')"
check "StartSelect: the human's click at frame 30 is a move order of one selected unit" \
    "$(line "${log}" "^TEST_MAP move frame=30 x=${START_SELECT_X}\\.0 y=${START_SELECT_Y}\\.0 selected=1 messages=1$")"
heroEnd="$(grep -a -E '^TEST_MAP track_object frame=[0-9]+ id=[0-9]+ template=AmericaInfantryColonelBurton ' "${log}" | \
    tail -1 | sed -E 's/.* x=([0-9.-]+) y=([0-9.-]+) .*/\1 \2/')"
check "StartSelect: Burton walks to the click (at the end ${heroEnd:-none}, the click ${START_SELECT_X} ${START_SELECT_Y})" \
    "$(python3 -I -c "import sys; h = '${heroEnd}'.split(); sys.exit(0 if len(h) == 2 and ((float(h[0]) - ${START_SELECT_X}) ** 2 + (float(h[1]) - ${START_SELECT_Y}) ** 2) ** 0.5 <= 30 else 1)"; echo $?)"

# 14. The hospital and the shop are no targets; the control copy without UNATTACKABLE.
UNATTACKABLE_ORDERS="EnemyAtHospital,Hospital1,60;EnemyAtShop,Shop1,60;OwnTank,Hospital1,60,force;OwnTank,Shop1,60,force"
for copy in Unattackable Attackable; do
    play "${copy}" "${WORK}/$(tr '[:upper:]' '[:lower:]' <<< "${copy}")" 450 'FactionAmerica;FactionChina' 2 \
        -testMapAttack "${UNATTACKABLE_ORDERS}" -testMapShots AmericaTankCrusader
    started "${copy}" 450
done
attacks() {  # log, can_attack regex: how many of the run's four attack clicks had it
    grep -a -c -E "^TEST_MAP attack frame=60 object=[0-9]+ target=[0-9]+ forced=(yes|no) can_attack=($2)$" "$1"
}
shots() { grep -a -c -E '^TEST_MAP shot frame=[0-9]+ object=[0-9]+ template=AmericaTankCrusader ' "$1"; }
log="${LOG_DIR}/Unattackable.log"
check "Unattackable: no tank fires at the hospital or the shop, ordered or idle ($(shots "${log}") shots)" \
    "$([[ "$(shots "${log}")" == 0 ]]; echo $?)"
check "Unattackable: an enemy's click and an owner's Ctrl click attack on either is not possible ($(attacks "${log}" not_possible) of 4)" \
    "$([[ "$(attacks "${log}" not_possible)" == 4 ]]; echo $?)"
log="${LOG_DIR}/Attackable.log"
check "Attackable (control, without UNATTACKABLE): the same tanks fire ($(shots "${log}") shots)" \
    "$([[ "$(shots "${log}")" -gt 0 ]]; echo $?)"
check "Attackable (control): the same attacks are possible ($(attacks "${log}" 'possible|possible_after_moving') of 4)" \
    "$([[ "$(attacks "${log}" 'possible|possible_after_moving')" == 4 ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
