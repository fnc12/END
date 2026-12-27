#!/usr/bin/env python3
"""Give a copy of an END map file slot rules and map rules (map_slots, map_rules), for headless and LAN tests.

    add_slot_rules.py <in.endmap> <out.endmap> <rules.json>

rules.json: {"slots": [[position, controller, controller_locked, factions, faction_hidden, difficulty,
difficulty_locked, start_positions, teams, starting_objects], ...], "rules": [[key, value], ...]} (end_map::MapSlotRow
and end_map::MapRuleRow). The tables and columns are the ones the END map writer makes for format version 3 (the
reader compares them with its own, column by column); the version is set in the header and in map_info, with the
minimum END version of that format.
"""
import json
import shutil
import sqlite3
import sys

FORMAT_VERSION = 3
MINIMUM_END_VERSION = "0.1.7"


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    source, target, rules_file = sys.argv[1:]
    with open(rules_file, encoding="utf-8") as file:
        rules = json.load(file)
    shutil.copyfile(source, target)
    connection = sqlite3.connect(target)
    connection.executescript("""
CREATE TABLE "map_slots" ("position" INTEGER PRIMARY KEY NOT NULL, "controller" TEXT NOT NULL,
    "controller_locked" INTEGER NOT NULL, "factions" TEXT NOT NULL, "faction_hidden" INTEGER NOT NULL,
    "difficulty" TEXT NOT NULL, "difficulty_locked" INTEGER NOT NULL, "start_positions" TEXT NOT NULL,
    "teams" TEXT NOT NULL, "starting_objects" TEXT NOT NULL);
CREATE TABLE "map_rules" ("key" TEXT PRIMARY KEY NOT NULL, "value" TEXT NOT NULL);
""")
    connection.executemany("INSERT INTO map_slots VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", rules["slots"])
    connection.executemany("INSERT INTO map_rules VALUES (?, ?)", rules["rules"])
    columns = [row[1] for row in connection.execute("PRAGMA table_info(map_info)")]
    if "minimum_end_version" not in columns:
        connection.execute("ALTER TABLE map_info ADD COLUMN \"minimum_end_version\" TEXT NOT NULL DEFAULT ''")
    connection.execute("UPDATE map_info SET format_version = ?, minimum_end_version = ?",
                       (FORMAT_VERSION, MINIMUM_END_VERSION))
    connection.commit()
    connection.execute(f"PRAGMA user_version = {FORMAT_VERSION}")
    connection.execute("VACUUM")
    connection.close()


if __name__ == "__main__":
    main()
