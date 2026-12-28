#!/usr/bin/env python3
"""Give a copy of an END map file slot rules and map rules (map_slots, map_rules), for headless and LAN tests.

    add_slot_rules.py <in.endmap> <out.endmap> <rules.json>

rules.json: {"slots": [[position, controller, controller_locked, factions, faction_hidden, difficulty,
difficulty_locked, start_positions, teams, starting_objects(, starting_money)], ...], "rules": [[key, value], ...]}
(end_map::MapSlotRow and end_map::MapRuleRow). The tables and columns are the ones the END map writer makes for the
format version the rules need (the reader compares them with its own, column by column): 3, or 4 when a slot has a
starting money (its 11th value, "" for the lobby's money) or the rules have general_powers; the version is set in the
header and in map_info, with the minimum END version of that format.
"""
import json
import shutil
import sqlite3
import sys

SLOT_RULES_VERSION = 3
STARTING_MONEY_AND_GENERAL_POWERS_VERSION = 4
MINIMUM_END_VERSION = "0.1.7"
SLOT_COLUMNS = """"position" INTEGER PRIMARY KEY NOT NULL, "controller" TEXT NOT NULL,
    "controller_locked" INTEGER NOT NULL, "factions" TEXT NOT NULL, "faction_hidden" INTEGER NOT NULL,
    "difficulty" TEXT NOT NULL, "difficulty_locked" INTEGER NOT NULL, "start_positions" TEXT NOT NULL,
    "teams" TEXT NOT NULL, "starting_objects" TEXT NOT NULL"""


def format_version(rules):
    """The version the rules need, as end_map::FormatVersionRule chooses it."""
    if any(len(slot) == 11 and slot[10] != "" for slot in rules["slots"]):
        return STARTING_MONEY_AND_GENERAL_POWERS_VERSION
    if any(key == "general_powers" for key, _ in rules["rules"]):
        return STARTING_MONEY_AND_GENERAL_POWERS_VERSION
    return SLOT_RULES_VERSION


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    source, target, rules_file = sys.argv[1:]
    with open(rules_file, encoding="utf-8") as file:
        rules = json.load(file)
    shutil.copyfile(source, target)
    version = format_version(rules)
    connection = sqlite3.connect(target)
    if version == STARTING_MONEY_AND_GENERAL_POWERS_VERSION:
        slots = [list(slot[:10]) + [slot[10] if len(slot) == 11 else ""] for slot in rules["slots"]]
        slot_columns = SLOT_COLUMNS + ', "starting_money" TEXT NOT NULL'
    else:
        slots = [list(slot[:10]) for slot in rules["slots"]]
        slot_columns = SLOT_COLUMNS
    connection.executescript(f"""
CREATE TABLE "map_slots" ({slot_columns});
CREATE TABLE "map_rules" ("key" TEXT PRIMARY KEY NOT NULL, "value" TEXT NOT NULL);
""")
    placeholders = ", ".join("?" * len(slots[0])) if slots else "?"
    connection.executemany(f"INSERT INTO map_slots VALUES ({placeholders})", slots)
    connection.executemany("INSERT INTO map_rules VALUES (?, ?)", rules["rules"])
    columns = [row[1] for row in connection.execute("PRAGMA table_info(map_info)")]
    if "minimum_end_version" not in columns:
        connection.execute("ALTER TABLE map_info ADD COLUMN \"minimum_end_version\" TEXT NOT NULL DEFAULT ''")
    connection.execute("UPDATE map_info SET format_version = ?, minimum_end_version = ?",
                       (version, MINIMUM_END_VERSION))
    connection.commit()
    connection.execute(f"PRAGMA user_version = {version}")
    connection.execute("VACUUM")
    connection.close()


if __name__ == "__main__":
    main()
