#!/usr/bin/env python3
# Copyright 2026 fnc12
"""Tests of add_slot_rules.py: python3 -I scripts/qa/maps/test_add_slot_rules.py"""
import json
import os
import sqlite3
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "add_slot_rules.py")

VICTORY_TRIGGERS_LAN_RULES = os.path.join(HERE, "victory-triggers", "rules-lan.json")

SLOT = [0, "human", 0, "", 0, "", 0, "", "", "faction"]


def make_source_map(path):
    """A map as `end-editor-cli --end-map` leaves it for the tool: map_info of format version 2, no slot rules."""
    connection = sqlite3.connect(path)
    connection.execute('CREATE TABLE "map_info" ("format_version" INTEGER NOT NULL, '
                       '"minimum_end_version" TEXT NOT NULL)')
    connection.execute("INSERT INTO map_info VALUES (2, '0.1.6')")
    connection.commit()
    connection.execute("PRAGMA user_version = 2")
    connection.close()


class AddSlotRulesTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.source = os.path.join(self.directory.name, "source.endmap")
        self.target = os.path.join(self.directory.name, "target.endmap")
        make_source_map(self.source)

    def tearDown(self):
        self.directory.cleanup()

    def run_tool(self, rules):
        """Runs add_slot_rules.py as the map scripts do (python3 -I <tool> <in> <out> <rules.json>)."""
        rules_file = os.path.join(self.directory.name, "rules.json")
        with open(rules_file, "w", encoding="utf-8") as file:
            json.dump(rules, file)
        result = subprocess.run([sys.executable, "-I", TOOL, self.source, self.target, rules_file],
                                capture_output=True, text=True)
        os.remove(rules_file)
        return result

    def add_slot_rules(self, rules):
        result = self.run_tool(rules)
        self.assertEqual(result.returncode, 0, result.stderr)

    def read_target(self):
        connection = sqlite3.connect(self.target)
        try:
            return {
                "user_version": connection.execute("PRAGMA user_version").fetchone()[0],
                "map_info": connection.execute("SELECT format_version, minimum_end_version FROM map_info").fetchall(),
                "slot_columns": [row[1] for row in connection.execute("PRAGMA table_info(map_slots)")],
                "slots": connection.execute("SELECT * FROM map_slots ORDER BY position").fetchall(),
                "rules": connection.execute("SELECT key, value FROM map_rules ORDER BY key").fetchall(),
            }
        finally:
            connection.close()

    def test_rules_without_slots(self):
        # The victory-triggers LAN map (run-lan-victory-triggers-test-linux.sh): no slots, the rule victory = triggers.
        with open(VICTORY_TRIGGERS_LAN_RULES, encoding="utf-8") as file:
            rules = json.load(file)
        self.assertEqual(rules["slots"], [])
        self.add_slot_rules(rules)
        target = self.read_target()
        self.assertEqual(target["user_version"], 3)
        self.assertEqual(target["map_info"], [(3, "0.1.7")])
        self.assertEqual(len(target["slot_columns"]), 10)
        self.assertEqual(target["slots"], [])
        self.assertEqual(target["rules"], [("victory", "triggers")])

    def test_slots_of_version_3(self):
        self.add_slot_rules({"slots": [SLOT], "rules": []})
        target = self.read_target()
        self.assertEqual(target["user_version"], 3)
        self.assertNotIn("starting_money", target["slot_columns"])
        self.assertEqual(target["slots"], [tuple(SLOT)])

    def test_starting_money(self):
        self.add_slot_rules({"slots": [SLOT + ["5000"]], "rules": []})
        target = self.read_target()
        self.assertEqual(target["user_version"], 4)
        self.assertEqual(target["map_info"], [(4, "0.1.7")])
        self.assertEqual(target["slot_columns"][-1], "starting_money")
        self.assertEqual(target["slots"], [tuple(SLOT + ["5000"])])

    def test_general_powers_without_slots(self):
        self.add_slot_rules({"slots": [], "rules": [["general_powers", "off"]]})
        target = self.read_target()
        self.assertEqual(target["user_version"], 4)
        self.assertEqual(target["slot_columns"][-1], "starting_money")
        self.assertEqual(target["slots"], [])
        self.assertEqual(target["rules"], [("general_powers", "off")])

    def test_radar(self):
        self.add_slot_rules({"slots": [SLOT], "rules": [["radar", "on"]]})
        target = self.read_target()
        self.assertEqual(target["user_version"], 5)
        self.assertEqual(target["map_info"], [(5, "0.1.7")])
        self.assertEqual(target["slot_columns"][-1], "starting_money")
        self.assertEqual(target["slots"], [tuple(SLOT + [""])])
        self.assertEqual(target["rules"], [("radar", "on")])

    def test_failure_leaves_no_map(self):
        # A slot with too few values: SQLite refuses it; no half-made map is left at the target.
        result = self.run_tool({"slots": [SLOT[:9]], "rules": []})
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(sorted(os.listdir(self.directory.name)), ["source.endmap"])


if __name__ == "__main__":
    unittest.main()
