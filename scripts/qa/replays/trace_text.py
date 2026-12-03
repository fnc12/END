#!/usr/bin/env python3
"""Writes a replay trace database (-replayTrace, trace-replay-macos.sh) as compact text.

    trace_text.py <trace.sqlite> [out.txt] [--without TABLE,...] [--skip-kind KINDOF,...] [--brief] [--terrain]

One event per line in the order the engine saw them (the rows' "sequence"), the logic frame first, objects
as #<ObjectID> with their type, owner and position on their "new" line. A legend at the top explains every
line kind, so the file reads on its own. Made for diffs between two engine versions and for eyeballing;
the database is the source (any SQL works on it, see trace_summary.py).

--without leaves tables out (e.g. --without crcs,money,commands). --skip-kind leaves out the objects whose
type has one of these KindOf, with their new/die/del lines. --brief is --skip-kind INERT,HULK,UNATTACKABLE
--without crcs: no debris, hulks, poison fields and CRCs (about a third of the lines of a fight). --terrain
adds the terrain grid.
Writes to stdout without an output file.
"""
import argparse
import sqlite3
import sys

LEGEND = """\
// END replay trace as text (trace_text.py from the trace database, format {format_version}).
// An event line starts with the logic frame F ({frames_per_second} frames = 1 second of game time). #N is the
// object with ObjectID N: its "new" line (type, owner, position) comes before any other line that names it.
// Pn is the player with player index n (the "player" lines). @x,y is a position in world units (truncated;
// y grows to the north). Names are the engine's: INI templates, KindOf, DeathType, upgrades, sciences,
// special powers, GameMessage types without MSG_, RadarEventType.
// Spaces in area names are written as _.
// Header lines:
//   meta <key> <value>                 the trace's facts (format, engine commit, replay, map, extent, ...)
//   area <name> x,y x,y ...            a polygon trigger of the map that is not water (END areas)
//   terrain <cell> <columns> <rows>; t <row> <height> ...  ground height per cell, rows from the south, ~ water
//   player Pn '<name>' side=<side> template=<PlayerTemplate> human|computer [difficulty=<GameDifficulty>]
//          [team=<n> start=<n> color=<n>] [local] [observer]   team -1: no team
//   type <Template> cost=<build cost> <KindOf>,...   an object type, before its first object
// Events:
//   F new #N <Template> Pn @x,y [from #P] [in #C] [UNDER_CONSTRUCTION]   came into the world (#P: its
//                                      producer; #C: the object it is inside, whose position it has)
//   F die #N Pn by #K Pk @x,y [Area,...] [DeathType]   died, killed by #K of Pk ("by Pk": the killer object
//                                      is gone, "by -": no source); the areas containing @x,y; DeathType
//                                      unless NORMAL
//   F del #N                           left the world without dying (sold, removed by a script, ...)
//   F own #N Pa>Pb                     its controlling player changed (capture, defection)
//   F built #N                         its construction completed
//   F upgrade Pn <Upgrade>             a player upgrade completed;  F upgrade #N <Upgrade>: an object got one
//   F science Pn <Science>             F rank Pn <level>
//   F power #N <SpecialPower> [@x,y]   a special power fired (players and AI alike)
//   F cmd Pn <GameMessage> <args>      a command of a human player from the replay, as the logic ran it:
//                                      #N objects, @x,y locations, template/upgrade/science/power names,
//                                      numbers otherwise. Later commands act on the objects of the player's
//                                      last CREATE_SELECTED_GROUP (hotkey squads: CREATE_TEAMn/SELECT_TEAMn).
//                                      AI players send no commands: their deeds show as events.
//   F money Pn <cash> +<deposited> -<withdrawn> ...   every money_frames frames, players whose money moved
//   F var <name> <value>               an END trigger variable has a new value (all of them at the start)
//   F trigger "<name>" on|off|failed|disabled   an END trigger's state changed (all of them at the start)
//   F error <message>                  an END trigger runtime error (once per trigger and kind)
//   F radar <RadarEventType> #N @x,y   radar.create_event of an END trigger
//   F message '<text>'                 message.to_all of an END trigger
//   F crc <frame> <CRC> [MISMATCH replay=<CRC>]   the logic CRC of <frame> compared with the replay's
//   F defeat Pn;  F victory Pn;  F end   (the replay is over)
//   F pos #N @x,y ...                  objects that moved since their last position (-replayTracePositions)
// Left out by the engine: projectiles (KindOf PROJECTILE; a kill by one names its launcher) unless
// -replayTraceAll, and objects that came and went before they were placed or named. A unit a factory makes
// gets its "new" line when it is placed at the door (its frame is still the one it was created in)."""


def player(index):
    return "-" if index is None else "P%d" % index


def at(x, y):
    return "@%d,%d" % (x, y)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("trace")
    parser.add_argument("out", nargs="?")
    parser.add_argument("--without", default="", help="tables to leave out, comma separated")
    parser.add_argument("--skip-kind", default="", help="leave out objects of a type with one of these KindOf")
    parser.add_argument("--brief", action="store_true", help="--skip-kind INERT,HULK,UNATTACKABLE --without crcs")
    parser.add_argument("--terrain", action="store_true", help="add the terrain grid")
    options = parser.parse_args(argv[1:])
    without = {name.strip() for name in options.without.split(",") if name.strip()}
    skip_kinds = {name.strip() for name in options.skip_kind.split(",") if name.strip()}
    if options.brief:
        without.add("crcs")
        skip_kinds |= {"INERT", "HULK", "UNATTACKABLE"}
    database = sqlite3.connect("file:%s?mode=ro" % options.trace, uri=True)
    out = open(options.out, "w") if options.out else sys.stdout
    write = out.write

    meta = dict(database.execute("select key, value from meta"))
    write(LEGEND.format(format_version=meta.get("format_version", "?"),
                        frames_per_second=meta.get("frames_per_second", "30")) + "\n")
    if skip_kinds or without:
        write("// This export leaves out: %s\n" % ", ".join(
            ["objects of KindOf " + "/".join(sorted(skip_kinds))] * bool(skip_kinds) + ["the tables " + ",".join(sorted(without))] * bool(without)))
    for key, value in database.execute("select key, value from meta order by key"):
        write("meta %s %s\n" % (key, value))
    area_names = {}
    for area_id, name in database.execute("select area_id, name from areas order by area_id"):
        area_names[area_id] = name
        points = " ".join("%d,%d" % point for point in database.execute(
            "select x, y from area_points where area_id = ? order by point_index", (area_id,)))
        write("area %s %s\n" % (name.replace(" ", "_"), points))
    if options.terrain and "terrain_cell_size" in meta:
        cells = database.execute("select grid_row, grid_column, height, water from terrain order by grid_row, grid_column").fetchall()
        if cells:
            rows = max(cell[0] for cell in cells) + 1
            columns = max(cell[1] for cell in cells) + 1
            write("terrain %s %d %d\n" % (meta["terrain_cell_size"], columns, rows))
            for row in range(rows):
                write("t %d %s\n" % (row, " ".join("~" if cell[3] else str(cell[2]) for cell in cells[row * columns:(row + 1) * columns])))
    for row in database.execute("select player_index, name, side, player_template, human, difficulty, team, start_position, color, "
                                "local, observer from players order by player_index"):
        index, name, side, template, human, difficulty, team, start, color, local, observer = row
        text = "player P%d '%s' side=%s template=%s %s" % (index, name, side, template, "human" if human else "computer")
        if difficulty:
            text += " difficulty=" + difficulty
        if team is not None:
            text += " team=%d start=%d color=%d" % (team, start, color)
        if local:
            text += " local"
        if observer:
            text += " observer"
        write(text + "\n")

    types = {}
    for type_id, name, cost in database.execute("select type_id, name, build_cost from object_types"):
        kinds = [kind for (kind,) in database.execute(
            "select kind_of from object_type_kind_of where type_id = ? order by kind_of", (type_id,))]
        types[type_id] = (name, "type %s cost=%d %s" % (name, cost, ",".join(kinds) or "-"))
    described = set()
    skipped_types = set()
    for (type_id,) in database.execute("select distinct type_id from object_type_kind_of where kind_of in (%s)"
                                       % ",".join("?" * len(skip_kinds)), tuple(skip_kinds)):
        skipped_types.add(type_id)
    skipped_objects = set()
    if skipped_types:
        for object_id, type_id in database.execute("select object_id, type_id from objects"):
            if type_id in skipped_types:
                skipped_objects.add(object_id)
    death_areas = {}
    for object_id, area_id in database.execute("select object_id, area_id from death_areas order by object_id, area_id"):
        death_areas.setdefault(object_id, []).append(area_names.get(area_id, str(area_id)).replace(" ", "_"))

    # Every event as (frame, sequence, text); texts that need more than one row are made here.
    events = []

    def add(table, query, make, object_column=None):
        if table in without:
            return
        for row in database.execute(query):
            if object_column is not None and row[object_column] in skipped_objects:
                continue
            events.append((row[0], row[1], make(row)))

    def new_object(row):
        frame, sequence, object_id, type_id, player_index, x, y, producer, container, under_construction = row
        name, type_line = types.get(type_id, (str(type_id), None))
        text = ""
        if type_id not in described and type_line:
            described.add(type_id)
            text = type_line + "\n"
        text += "%d new #%d %s %s %s" % (frame, object_id, name, player(player_index), at(x, y))
        if producer is not None:
            text += " from #%d" % producer
        if container is not None:
            text += " in #%d" % container
        if under_construction:
            text += " UNDER_CONSTRUCTION"
        return text

    def death(row):
        frame, sequence, object_id, player_index, x, y, killer, killer_player, death_type = row
        if killer is not None:
            by = "#%d %s" % (killer, player(killer_player))
        elif killer_player is not None:
            by = player(killer_player)
        else:
            by = "-"
        text = "%d die #%d %s by %s %s" % (frame, object_id, player(player_index), by, at(x, y))
        if object_id in death_areas:
            text += " [%s]" % ",".join(death_areas[object_id])
        if death_type and death_type != "NORMAL":
            text += " " + death_type
        return text

    add("objects", "select frame, sequence, object_id, type_id, player_index, x, y, producer_id, container_id, under_construction from objects order by sequence", new_object, 2)
    add("deaths", "select frame, sequence, object_id, player_index, x, y, killer_object_id, killer_player_index, death_type from deaths", death, 2)
    add("removals", "select frame, sequence, object_id from removals", lambda r: "%d del #%d" % (r[0], r[2]), 2)
    add("owner_changes", "select frame, sequence, object_id, old_player_index, new_player_index from owner_changes",
        lambda r: "%d own #%d %s>%s" % (r[0], r[2], player(r[3]), player(r[4])))
    add("constructions", "select frame, sequence, object_id from constructions", lambda r: "%d built #%d" % (r[0], r[2]))
    add("upgrades", "select frame, sequence, player_index, object_id, upgrade from upgrades",
        lambda r: "%d upgrade %s %s" % (r[0], player(r[2]) if r[2] is not None else "#%d" % r[3], r[4]))
    add("sciences", "select frame, sequence, player_index, science from sciences", lambda r: "%d science P%d %s" % (r[0], r[2], r[3]))
    add("ranks", "select frame, sequence, player_index, rank_level from ranks", lambda r: "%d rank P%d %d" % (r[0], r[2], r[3]))
    add("special_powers", "select frame, sequence, object_id, special_power, x, y from special_powers",
        lambda r: "%d power #%d %s%s" % (r[0], r[2], r[3], "" if r[4] is None else " " + at(r[4], r[5])))
    add("commands", "select frame, sequence, player_index, command_type, arguments from commands",
        lambda r: "%d cmd P%d %s%s" % (r[0], r[2], r[3], " " + r[4] if r[4] else ""))
    add("trigger_variables", "select frame, sequence, variable, value from trigger_variables", lambda r: "%d var %s %d" % (r[0], r[2], r[3]))
    add("trigger_states", "select frame, sequence, trigger_name, state from trigger_states",
        lambda r: '%d trigger "%s" %s' % (r[0], r[2], r[3]))
    add("trigger_errors", "select frame, sequence, message from trigger_errors", lambda r: "%d error %s" % (r[0], r[2]))
    add("radar_events", "select frame, sequence, radar_event_type, object_id, x, y from radar_events",
        lambda r: "%d radar %s #%d %s" % (r[0], r[2], r[3], at(r[4], r[5])))
    add("trigger_messages", "select frame, sequence, text from trigger_messages", lambda r: "%d message '%s'" % (r[0], r[2]))
    add("crcs", "select frame, sequence, crc_frame, crc, replay_crc, matches_replay from crcs",
        lambda r: "%d crc %d %08X%s" % (r[0], r[2], r[3] & 0xFFFFFFFF, "" if r[5] else " MISMATCH replay=%08X" % (r[4] & 0xFFFFFFFF)))
    add("game_results", "select frame, sequence, player_index, result from game_results", lambda r: "%d %s P%d" % (r[0], r[3], r[2]))
    if "money" not in without:
        money = {}
        for frame, sequence, index, cash, deposited, withdrawn in database.execute(
                "select frame, sequence, player_index, cash, deposited, withdrawn from money order by sequence"):
            entry = money.setdefault(frame, [sequence, []])
            entry[1].append("P%d %d +%d -%d" % (index, cash, deposited, withdrawn))
        for frame, (sequence, parts) in money.items():
            events.append((frame, sequence, "%d money %s" % (frame, " ".join(parts))))
    if "positions" not in without:
        positions = {}
        for frame, object_id, x, y in database.execute("select frame, object_id, x, y from positions order by frame, object_id"):
            positions.setdefault(frame, []).append("#%d %s" % (object_id, at(x, y)))
        for frame, parts in positions.items():
            events.append((frame, float("inf"), "%d pos %s" % (frame, " ".join(parts))))
    events.sort(key=lambda event: (event[0], event[1]))
    for event in events:
        write(event[2] + "\n")
    if "end_frame" in meta:
        write("%s end\n" % meta["end_frame"])
    if options.out:
        out.close()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
