#!/usr/bin/env python3
"""Answers common questions about a replay trace database (-replayTrace, trace-replay-macos.sh) with SQL.

    trace_summary.py <trace.sqlite> overview                 meta, players, row counts, the game's end
    trace_summary.py <trace.sqlite> timeline [--minutes N]   per N minutes: deaths by victim player, objects
                                                             new, commands, radar events
    trace_summary.py <trace.sqlite> deaths [--kinds K,...]   deaths per area and per victim/killer player
                                                             (default kinds INFANTRY,VEHICLE,STRUCTURE;
                                                             --kinds all for every object)
    trace_summary.py <trace.sqlite> map <out.png> [--kinds K,...] [--title T]
                                                             the map (terrain when traced with
                                                             -replayTraceTerrain), its areas, deaths by
                                                             victim player, radar events
    trace_summary.py <trace.sqlite> sql "<query>"            any query, rows as tab separated text

The tables are in Core/Libraries/Source/ReplayTraceStore/src/schema.h (and `sqlite3 <trace> .schema`).
Frames: 30 per second. Positions: world units, y to the north. Kinds are the engine's KindOf names.
"""
import argparse
import sqlite3
import sys


def connect(path):
    return sqlite3.connect("file:%s?mode=ro" % path, uri=True)


def frames_per_second(database):
    row = database.execute("select value from meta where key = 'frames_per_second'").fetchone()
    return int(row[0]) if row else 30


def clock(frame, fps):
    seconds = frame // fps
    return "%d:%02d" % (seconds // 60, seconds % 60)


def kinds_filter(kinds):
    """The SQL condition on objects alias o for --kinds, and its parameters."""
    if kinds == "all":
        return "1", ()
    names = tuple(kind.strip() for kind in kinds.split(",") if kind.strip())
    return ("o.type_id in (select type_id from object_type_kind_of where kind_of in (%s))" % ",".join("?" * len(names)), names)


def print_rows(rows, header=None):
    if header:
        print("\t".join(header))
    for row in rows:
        print("\t".join("" if value is None else str(value) for value in row))


def overview(database, options):
    fps = frames_per_second(database)
    meta = dict(database.execute("select key, value from meta"))
    for key in sorted(meta):
        print("%s: %s" % (key, meta[key]))
    if "end_frame" in meta:
        print("game time: %s" % clock(int(meta["end_frame"]), fps))
    print()
    print_rows(database.execute(
        "select 'P' || player_index, name, side, case when human then 'human' else 'computer' end, difficulty, team, "
        "start_position from players order by player_index"),
        ["player", "name", "side", "type", "difficulty", "team", "start"])
    print()
    tables = [name for (name,) in database.execute("select name from sqlite_master where type = 'table' order by name")]
    print("rows: " + ", ".join("%s %d" % (name, database.execute('select count(*) from "%s"' % name).fetchone()[0]) for name in tables))
    results = database.execute("select frame, player_index, result from game_results order by sequence").fetchall()
    for frame, player_index, result in results:
        print("%s P%d %s" % (clock(frame, fps), player_index, result))
    mismatches = database.execute("select count(*) from crcs where not matches_replay").fetchone()[0]
    print("CRC compares: %d, mismatched: %d" % (database.execute("select count(*) from crcs").fetchone()[0], mismatches))


def timeline(database, options):
    fps = frames_per_second(database)
    bucket = options.minutes * 60 * fps
    condition, parameters = kinds_filter(options.kinds)
    players = [index for (index,) in database.execute("select player_index from players order by player_index")]
    rows = {}

    def count(query, parameters_=()):
        for slot, key, number in database.execute(query, parameters_):
            rows.setdefault(slot, {})[key] = number

    count("select d.frame / %d, 'die P' || d.player_index, count(*) from deaths d join objects o using (object_id) "
          "where %s group by 1, 2" % (bucket, condition), parameters)
    count("select o.frame / %d, 'new', count(*) from objects o where %s group by 1" % (bucket, condition), parameters)
    count("select frame / %d, 'cmd P' || player_index, count(*) from commands "
          "where command_type not in ('CREATE_SELECTED_GROUP', 'CREATE_SELECTED_GROUP_NO_SOUND', 'DESTROY_SELECTED_GROUP', "
          "'REMOVE_FROM_SELECTED_GROUP') group by 1, 2" % bucket)
    count("select frame / %d, 'radar', count(*) from radar_events group by 1" % bucket)
    count("select frame / %d, 'built', count(*) from constructions group by 1" % bucket)
    count("select frame / %d, 'captured', count(*) from owner_changes group by 1" % bucket)
    print("deaths and new objects of kinds %s; commands without selection changes" % options.kinds)
    columns = ["die P%d" % index for index in players] + ["new", "built", "captured", "radar"] + ["cmd P%d" % index for index in players]
    columns = [column for column in columns if any(column in values for values in rows.values())]
    print("time\t" + "\t".join(columns))
    for slot in sorted(rows):
        print(clock(slot * bucket, fps) + "\t" + "\t".join(str(rows[slot].get(column, 0)) for column in columns))


def deaths(database, options):
    condition, parameters = kinds_filter(options.kinds)
    print("deaths of kinds %s per area (a death in two areas counts in both)" % options.kinds)
    print_rows(database.execute(
        "select coalesce(a.name, '(no area)'), count(*) from deaths d join objects o using (object_id) "
        "left join death_areas da on da.object_id = d.object_id left join areas a using (area_id) "
        "where %s group by 1 order by 2 desc" % condition, parameters), ["area", "deaths"])
    print()
    print_rows(database.execute(
        "select 'P' || d.player_index, count(*), sum(d.killer_player_index is not null and d.killer_player_index != d.player_index) "
        "from deaths d join objects o using (object_id) where %s group by 1 order by 1" % condition, parameters),
        ["victim", "deaths", "killed by another player"])
    print()
    print_rows(database.execute(
        "select 'P' || d.killer_player_index, 'P' || d.player_index, count(*) from deaths d join objects o using (object_id) "
        "where %s and d.killer_player_index is not null and d.killer_player_index != d.player_index "
        "group by 1, 2 order by 3 desc limit 20" % condition, parameters), ["killer", "victim", "kills"])
    print()
    print_rows(database.execute(
        "select t.name, count(*) from deaths d join objects o using (object_id) join object_types t using (type_id) "
        "where %s group by 1 order by 2 desc limit 15" % condition, parameters), ["type", "deaths"])


def draw_map(database, options):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import numpy as np

    meta = dict(database.execute("select key, value from meta"))
    low, high = meta.get("extent", "0,0 3500,3500").split()
    x0, y0 = (int(value) for value in low.split(","))
    x1, y1 = (int(value) for value in high.split(","))
    figure = plt.figure(figsize=(11, 11))
    axes = figure.add_axes([0.03, 0.06, 0.94, 0.9])
    cells = database.execute("select grid_row, grid_column, height, water from terrain").fetchall()
    if cells:
        rows = max(cell[0] for cell in cells) + 1
        columns = max(cell[1] for cell in cells) + 1
        image = np.zeros((rows, columns, 3))
        for row, column, height, water in cells:
            if water:
                image[row, column] = (0.16, 0.27, 0.55)
            else:
                shade = min(height / 100.0, 0.4)
                image[row, column] = (0.42 + shade, 0.45 + shade, 0.33 + shade * 0.8)
        axes.imshow(np.clip(image, 0, 1), origin="lower", extent=(x0, x1, y0, y1))
    else:
        axes.set_facecolor("#5a6248")
    for area_id, name in database.execute("select area_id, name from areas order by area_id"):
        points = database.execute("select x, y from area_points where area_id = ? order by point_index", (area_id,)).fetchall()
        if not points:
            continue
        ring = np.array(points + points[:1])
        axes.plot(ring[:, 0], ring[:, 1], color="#ffc800", lw=1.2, alpha=0.8)
        axes.text(ring[:-1, 0].mean(), ring[:-1, 1].mean(), name, color="#ffe680", fontsize=8, ha="center", alpha=0.9)
    condition, parameters = kinds_filter(options.kinds)
    palette = ["#7fd3ff", "#ff4fd8", "#9cff57", "#ff9f40", "#ffffff", "#c58cff", "#ff5050", "#40ffd0"]
    players = database.execute("select player_index, side from players order by player_index").fetchall()
    for number, (index, side) in enumerate(players):
        points = database.execute("select d.x, d.y from deaths d join objects o using (object_id) where d.player_index = ? and %s"
                                  % condition, (index,) + parameters).fetchall()
        if points:
            array = np.array(points)
            axes.scatter(array[:, 0], array[:, 1], s=8, alpha=0.7, color=palette[number % len(palette)],
                         label="P%d %s died (%d)" % (index, side or "neutral", len(points)), zorder=5)
    pings = database.execute("select x, y from radar_events").fetchall()
    if pings:
        array = np.array(pings)
        axes.scatter(array[:, 0], array[:, 1], s=160, facecolors="none", edgecolors="red", lw=1.5,
                     label="radar event (%d)" % len(pings), zorder=6)
    axes.set_xlim(x0, x1)
    axes.set_ylim(y0, y1)
    axes.set_xticks([])
    axes.set_yticks([])
    axes.legend(loc="lower center", fontsize=8, framealpha=0.85, ncol=2)
    end = int(meta.get("end_frame", "0")) // frames_per_second(database)
    axes.set_title(options.title or "%s, %d:%02d: deaths of %s by victim player, north up"
                   % (meta.get("map", "?"), end // 60, end % 60, options.kinds), fontsize=10)
    figure.savefig(options.out, dpi=90)
    print("wrote %s" % options.out)


def sql(database, options):
    cursor = database.execute(options.query)
    print_rows(cursor, [column[0] for column in cursor.description] if cursor.description else None)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("trace")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("overview").set_defaults(run=overview)
    command = commands.add_parser("timeline")
    command.add_argument("--minutes", type=int, default=1)
    command.add_argument("--kinds", default="INFANTRY,VEHICLE,STRUCTURE")
    command.set_defaults(run=timeline)
    command = commands.add_parser("deaths")
    command.add_argument("--kinds", default="INFANTRY,VEHICLE,STRUCTURE")
    command.set_defaults(run=deaths)
    command = commands.add_parser("map")
    command.add_argument("out")
    command.add_argument("--kinds", default="INFANTRY,VEHICLE,STRUCTURE")
    command.add_argument("--title")
    command.set_defaults(run=draw_map)
    command = commands.add_parser("sql")
    command.add_argument("query")
    command.set_defaults(run=sql)
    options = parser.parse_args(argv[1:])
    options.run(connect(options.trace), options)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
