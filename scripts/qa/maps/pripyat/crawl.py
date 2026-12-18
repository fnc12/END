#!/usr/bin/env python3
"""Pripyat V3's crawl: the map content that lets the basic rifle and rocket infantry of every general of the three
factions lie down and crawl, made from this machine's Zero Hour data when the map is built.

    crawl.py <Zero Hour data> <Generals data> <out folder>

writes <out folder>/art/w3d/*.w3d (the prone clips of every skeleton, scripts/tooling/w3d/prone.py), and prints the
map.ini section (CrawlContent.map_ini) to standard output; build_pripyat_map.py does the same through CrawlContent.

What the section adds, all of it map content on the engine's ProneStanceUpdate (the PRONE model condition, half
speed, half damage, the toggle):
- Upgrade_EndCrawlTraining: a player upgrade for $500, researched at every barracks of the three factions (their
  command sets get its button in slot 9, free in all of them).
- SpecialAbilityEndCrawl (SPECIAL_END_PRONE_STANCE) and its button "Go Prone" (hotkey P), in slot 5 of every command
  set of the units below (free in all of them); greyed out until the upgrade is done, pressed while lying.
- The units (CrawlContent.basic_infantry: the first two infantry of every barracks): each gets a SpecialAbility module and a ProneStanceUpdate (AddModule), and its Draw module
  (ExtendModule ModuleTag_01) a prone twin of each of its condition states: lying, crawling (MOVING), aiming and
  firing (USING_WEAPON_* / FIRING_*), dying lying (DYING; the flying deaths stay the game's), and the get-down and
  get-up transitions from and to each of the unit's transition keys. A twin has PRONE added to its retail state's
  conditions, so with PRONE set it always matches one more condition than any retail state (SparseMatchFinder).
No game file goes into the map: the clips are new animations (poses made from the skeleton, prone.py), the INI names
the game's own models and skeletons.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "tooling", "w3d"))
import prone  # noqa: E402

# The barracks of the three factions and of their generals (Generals Challenge and boss units are not playable in
# skirmish). The units of the crawl are the first two infantry each of them builds (CrawlContent.basic_infantry): the
# basic rifle and rocket infantry of every general (the Infantry general's Mini-Gunner instead of a Red Guard).
BARRACKS = [
    "AmericaBarracks", "AirF_AmericaBarracks", "Lazr_AmericaBarracks", "SupW_AmericaBarracks",
    "ChinaBarracks", "Infa_ChinaBarracks", "Nuke_ChinaBarracks", "Tank_ChinaBarracks",
    "GLABarracks", "Chem_GLABarracks", "Demo_GLABarracks", "Slth_GLABarracks",
]
# Their slots in the barracks' command set.
BASIC_INFANTRY_SLOTS = (1, 2)
# Their skeletons: AIRngr (Ranger), NITHnt (Missile Defender), NICnsc (Red Guard and Mini-Gunner), NIMsst (Tank
# Hunter), UIRgrd (Rebel), UITunF (RPG Trooper); six clips each.
SKELETON_COUNT = 6
UPGRADE = "Upgrade_EndCrawlTraining"
SPECIAL_POWER = "SpecialAbilityEndCrawl"
UPGRADE_BUTTON = "Command_EndUpgradeCrawlTraining"
CRAWL_BUTTON = "Command_EndCrawl"
UNIT_SLOT = 5
BARRACKS_SLOT = 9
DRAW_TAG = "ModuleTag_01"
TRANSITION_KEY = "TRANS_EndProne"
STRINGS = {
    "UPGRADE:EndCrawlTraining": "Crawl Drill",
    "CONTROLBAR:EndUpgradeCrawlTraining": "Crawl &Drill",
    "CONTROLBAR:EndTooltipUpgradeCrawlTraining":
        "Rangers, Missile Defenders, Red Guards, Mini-Gunners, Tank Hunters, Rebels and RPG Troopers learn to lie down and "
        "crawl.",
    "CONTROLBAR:EndCrawl": "Go &Prone",
    "CONTROLBAR:EndTooltipCrawl":
        "Lie down: half speed, half the damage taken, still fires. Press again to stand up.",
}
# States of other skeletons or of things a lying unit does not do: no prone twin.
SKIPPED_CONDITIONS = {"FREEFALL", "PARACHUTING", "RAPPELLING", "UNPACKING", "PACKING", "RAISING_FLAG", "GARRISONED"}
FLYING_DEATH_CONDITIONS = {"EXPLODED_FLAILING", "EXPLODED_BOUNCING", "SPLATTED"}
FIRE_CONDITIONS = {"USING_WEAPON_A", "USING_WEAPON_B", "USING_WEAPON_C", "FIRING_A", "FIRING_B", "FIRING_C"}
# Lines of a retail state that its prone twin keeps (the weapon's bones and sub objects).
KEPT_FIELDS = ("WeaponFireFXBone", "WeaponRecoilBone", "WeaponMuzzleFlash", "WeaponLaunchBone", "WeaponHideShowBone",
               "ShowSubObject", "HideSubObject")


class BigArchive:
    """A .big archive's files by lower-case path."""

    def __init__(self, path):
        self.path = path
        self.entries = {}
        with open(path, "rb") as big:
            header = big.read(16)
            if header[:4] not in (b"BIGF", b"BIG4"):
                raise SystemExit("not a .big archive: " + path)
            count = struct.unpack(">I", header[8:12])[0]
            for _ in range(count):
                offset, size = struct.unpack(">II", big.read(8))
                name = bytearray()
                while True:
                    character = big.read(1)
                    if not character or character == b"\0":
                        break
                    name.extend(character)
                self.entries[name.decode("latin-1").replace("/", "\\").lower()] = (offset, size)

    def read(self, name):
        offset, size = self.entries[name.lower()]
        with open(self.path, "rb") as big:
            big.seek(offset)
            return big.read(size)


class GameFiles:
    """Files of the game's archives, the first archive that has a file wins (Zero Hour's before Generals')."""

    def __init__(self, zero_hour_data, generals_data):
        self.archives = []
        for folder, names in ((zero_hour_data, ("INIZH.big", "W3DZH.big")), (generals_data, ("W3D.big",))):
            for name in names:
                path = os.path.join(folder, name)
                if os.path.isfile(path):
                    self.archives.append(BigArchive(path))

    def find(self, name):
        for archive in self.archives:
            if name.lower() in archive.entries:
                return archive.read(name)
        return None

    def names(self, prefix):
        found = []
        for archive in self.archives:
            found.extend(n for n in archive.entries if n.startswith(prefix.lower()) and n not in found)
        return sorted(found)


class IniBlocks:
    """The game's top-level INI blocks (Object, CommandSet, CommandButton) by kind and name: their lines."""

    OPENERS = ("ConditionState", "DefaultConditionState", "TransitionState", "Prerequisites", "ArmorSet",
               "WeaponSet", "UnitSpecificSounds", "UnitSpecificFX", "AddModule", "ReplaceModule",
               "InheritableModule", "OverrideableByLikeKind")

    def __init__(self, game_files):
        self.blocks = {}
        for name in game_files.names("data\\ini\\object\\") + ["data\\ini\\commandset.ini", "data\\ini\\commandbutton.ini"]:
            if name.endswith(".ini"):
                self.read(game_files.find(name).decode("latin-1").splitlines())

    @staticmethod
    def strip(line):
        return line.split(";")[0].split("//")[0].strip()

    def opens(self, text):
        words = text.split("=")[0].split()
        if not words:
            return False
        if words[0] in self.OPENERS:
            return True
        return words[0] in ("Draw", "Body", "Behavior", "ClientUpdate") and "=" in text

    def read(self, lines):
        i = 0
        while i < len(lines):
            match = re.match(r"^(Object|CommandSet|CommandButton)\s+(\S+)", lines[i])
            if not match:
                i += 1
                continue
            block = [lines[i]]
            depth = 0
            j = i + 1
            while j < len(lines):
                text = self.strip(lines[j])
                block.append(lines[j])
                if text.lower() == "end":
                    if depth == 0:
                        break
                    depth -= 1
                elif match.group(1) == "Object" and self.opens(text):
                    depth += 1
                j += 1
            self.blocks[(match.group(1), match.group(2))] = block
            i = j + 1

    def get(self, kind, name):
        if (kind, name) not in self.blocks:
            raise SystemExit("the game has no %s %s" % (kind, name))
        return self.blocks[(kind, name)]


class DrawState:
    """One state of a W3DModelDraw: its kind (default, state, transition), condition sets and fields."""

    def __init__(self, kind, conditions, key_pair=None):
        self.kind = kind
        self.conditions = [conditions]
        self.key_pair = key_pair
        self.fields = []

    def field(self, name):
        for key, value in self.fields:
            if key == name:
                return value
        return None

    def animations(self):
        return [value for key, value in self.fields if key in ("Animation", "IdleAnimation")]


class DrawModule:
    """A unit's W3DModelDraw (by its module tag) read from the unit's Object block."""

    def __init__(self, object_lines, tag):
        self.states = []
        self.ignored = set()
        inside = False
        depth = 0
        state = None
        for line in object_lines[1:]:
            text = IniBlocks.strip(line)
            if not text:
                continue
            words = text.replace("=", " = ").split()
            if not inside:
                if words[0] == "Draw" and tag in words:
                    inside = True
                continue
            if text.lower() == "end":
                if state is not None:
                    state = None
                    continue
                if depth == 0:
                    break
                depth -= 1
                continue
            key = words[0]
            value = text.split("=", 1)[1].strip() if "=" in text else " ".join(words[1:])
            if key == "DefaultConditionState":
                state = DrawState("default", frozenset())
                self.states.append(state)
            elif key == "ConditionState":
                state = DrawState("state", frozenset(value.split()))
                self.states.append(state)
            elif key == "AliasConditionState":
                self.states[-1].conditions.append(frozenset(value.split()))
            elif key == "TransitionState":
                state = DrawState("transition", None, tuple(value.split()))
                self.states.append(state)
            elif key == "IgnoreConditionStates":
                self.ignored = set(value.split())
            elif state is not None:
                state.fields.append((key, value))
        self.default = next(s for s in self.states if s.kind == "default")

    def skeleton(self):
        return self.default.animations()[0].split()[0].split(".")[0]

    def clip_of(self, state):
        animations = state.animations()
        return animations[0].split()[0].split(".")[1] if animations else None

    def fire_state(self):
        """The state that fires the primary weapon alone (USING_WEAPON_A or FIRING_A)."""
        for wanted in ("USING_WEAPON_A", "FIRING_A"):
            for state in self.states:
                if state.kind == "state" and state.conditions[0] == frozenset([wanted]):
                    return state
        raise SystemExit("no firing state")


class CrawlContent:
    def __init__(self, zero_hour_data, generals_data):
        self.game_files = GameFiles(zero_hour_data, generals_data)
        self.ini_blocks = IniBlocks(self.game_files)
        self.units = self.basic_infantry()
        self.draw_modules = {unit: DrawModule(self.ini_blocks.get("Object", unit), DRAW_TAG) for unit in self.units}

    def basic_infantry(self):
        """The units of the crawl: the objects of the first two buttons (BASIC_INFANTRY_SLOTS) of every barracks' own
        command set, in the order of BARRACKS."""
        units = []
        for barracks in BARRACKS:
            command_set = self.command_sets(barracks, "Barracks")[0]
            for line in self.ini_blocks.get("CommandSet", command_set)[1:-1]:
                text = IniBlocks.strip(line)
                if not text:
                    continue
                number, button = [part.strip() for part in text.split("=", 1)]
                if int(number) not in BASIC_INFANTRY_SLOTS:
                    continue
                unit = self.button_field(button, "Object")
                if unit is None or unit in units:
                    raise SystemExit("slot %s of %s builds no new unit" % (number, command_set))
                units.append(unit)
        if len(units) != len(BARRACKS) * len(BASIC_INFANTRY_SLOTS):
            raise SystemExit("not two basic infantry in every barracks: %s" % units)
        return units

    def button_field(self, button, name):
        for line in self.ini_blocks.get("CommandButton", button):
            match = re.match(r"^" + name + r"\s*=\s*(\S+)", IniBlocks.strip(line))
            if match:
                return match.group(1)
        return None

    @staticmethod
    def clip_prefix(skeleton):
        return "ep" + skeleton.lower().replace("_skl", "")

    def w3d(self, name):
        data = self.game_files.find("art\\w3d\\" + name + ".w3d")
        if data is None:
            raise SystemExit("the game has no Art\\W3D\\%s.W3D" % name)
        return data

    def write_clips(self, out_folder):
        """The prone clips of every unit's skeleton into <out_folder>/art/w3d; returns their file names."""
        folder = os.path.join(out_folder, "art", "w3d")
        os.makedirs(folder, exist_ok=True)
        work = os.path.join(out_folder, ".crawl-input")
        os.makedirs(work, exist_ok=True)
        written = []
        done = set()
        for unit in self.units:
            draw = self.draw_modules[unit]
            skeleton = draw.skeleton()
            if skeleton.lower() in done:
                continue
            done.add(skeleton.lower())
            paths = []
            for name in (skeleton, draw.clip_of(draw.default), draw.clip_of(draw.fire_state())):
                path = os.path.join(work, name.lower() + ".w3d")
                with open(path, "wb") as out:
                    out.write(self.w3d(name))
                paths.append(path)
            maker = prone.ProneMaker(*paths)
            written.extend(os.path.basename(path) for path, frames in maker.write_all(folder, self.clip_prefix(skeleton)))
        for name in os.listdir(work):
            os.remove(os.path.join(work, name))
        os.rmdir(work)
        return sorted(written)

    # ---- map.ini ---------------------------------------------------------------------------------------------------
    def command_sets(self, object_name, only_containing=None):
        names = []
        for line in self.ini_blocks.get("Object", object_name):
            text = IniBlocks.strip(line)
            match = re.match(r"^(?:CommandSet|CommandSetUpgrade|CommandSetAlt)\s*=\s*(\S+)", text) or \
                re.match(r"^CommandSet\s*=\s*(\S+)", text)
            if match and (only_containing is None or only_containing in match.group(1)) and match.group(1) not in names:
                names.append(match.group(1))
        return names

    def command_set_override(self, name, slot, button):
        lines = ["CommandSet " + name]
        for line in self.ini_blocks.get("CommandSet", name)[1:-1]:
            text = IniBlocks.strip(line)
            if not text:
                continue
            number, value = [part.strip() for part in text.split("=", 1)]
            if int(number) == slot:
                raise SystemExit("slot %d of %s is taken" % (slot, name))
            lines.append("  %s = %s" % (number, value))
        lines.append("  %d = %s" % (slot, button))
        lines.append("End")
        return lines

    def prone_states(self, unit):
        """The ExtendModule lines of a unit's Draw module."""
        draw = self.draw_modules[unit]
        skeleton = draw.skeleton()
        prefix = self.clip_prefix(skeleton).upper()
        groups = {}  # (order, clip, mode, kept lines) -> condition sets
        flying = []
        keys = []
        for state in draw.states:
            if state.kind == "transition":
                continue
            key = state.field("TransitionKey")
            other_skeleton = any(not a.split()[0].upper().startswith(skeleton.upper() + ".") for a in state.animations())
            model = state.field("Model")
            for conditions in state.conditions:
                if conditions & SKIPPED_CONDITIONS or other_skeleton or (model and model != draw.default.field("Model")):
                    continue
                prone_conditions = sorted(conditions | {"PRONE"})
                if "DYING" in conditions and conditions & FLYING_DEATH_CONDITIONS:
                    flying.append((prone_conditions, state))
                    continue
                if key and key.lower() != "none" and key not in keys and "DYING" not in conditions:
                    keys.append(key)
                # A state is the default state's copy (W3DModelDrawModuleData::parseConditionState): only another
                # state's own weapon bones, sub objects and model are written again.
                kept = () if state.kind == "default" else tuple((k, v) for k, v in state.fields if k in KEPT_FIELDS)
                if state.kind != "default" and "Model" in dict(state.fields):
                    kept = (("Model", model),) + kept
                if "DYING" in conditions:
                    group = (0, "DT", "ONCE", "None", kept)
                elif conditions & FIRE_CONDITIONS:
                    mode = state.field("AnimationMode") or "LOOP"
                    group = (1, "AT", "LOOP" if mode.upper() == "LOOP" else "ONCE", TRANSITION_KEY, kept)
                elif "MOVING" in conditions:
                    group = (2, "CR", "LOOP", TRANSITION_KEY, kept)
                else:
                    group = (3, "ID", "LOOP", TRANSITION_KEY, kept)
                groups.setdefault(group, [])
                if prone_conditions not in groups[group]:
                    groups[group].append(prone_conditions)
        lines = ["  ExtendModule " + DRAW_TAG]
        # The game's flying deaths, with PRONE too, first: they win over the prone death when both match as well.
        for prone_conditions, state in flying:
            lines.append("    ConditionState = " + " ".join(prone_conditions))
            for key, value in state.fields:
                lines.append("      %s = %s" % (key, value))
            lines.append("    End")
        for (order, clip, mode, key, kept), condition_sets in sorted(groups.items(), key=lambda item: item[0][:2]):
            lines.append("    ConditionState = " + " ".join(condition_sets[0]))
            lines.append("      Animation = %s.%s_%s" % (skeleton, prefix, clip))
            lines.append("      AnimationMode = " + mode)
            lines.append("      TransitionKey = " + key)
            for field, value in kept:
                lines.append("      %s = %s" % (field, value))
            lines.append("    End")
            for conditions in condition_sets[1:]:
                lines.append("    AliasConditionState = " + " ".join(conditions))
        for key in keys:
            for first, second, clip in ((key, TRANSITION_KEY, "DN"), (TRANSITION_KEY, key, "UP")):
                lines.append("    TransitionState = %s %s" % (first, second))
                lines.append("      Animation = %s.%s_%s" % (skeleton, prefix, clip))
                lines.append("      AnimationMode = ONCE")
                lines.append("    End")
        lines.append("  End")
        return lines

    def map_ini(self):
        lines = [
            "",
            ";;;;;;;;;;;;;; END: the crawl (scripts/qa/maps/pripyat/crawl.py)",
            "",
            "Upgrade " + UPGRADE,
            "  DisplayName = UPGRADE:EndCrawlTraining",
            "  Type = PLAYER",
            "  BuildTime = 30.0",
            "  BuildCost = 500",
            "  ButtonImage = SSAdvancedTraining",
            "End",
            "",
            "CommandButton " + UPGRADE_BUTTON,
            "  Command = PLAYER_UPGRADE",
            "  Upgrade = " + UPGRADE,
            "  TextLabel = CONTROLBAR:EndUpgradeCrawlTraining",
            "  ButtonImage = SSAdvancedTraining",
            "  ButtonBorderType = UPGRADE",
            "  DescriptLabel = CONTROLBAR:EndTooltipUpgradeCrawlTraining",
            "End",
            "",
            "SpecialPower " + SPECIAL_POWER,
            "  Enum = SPECIAL_END_PRONE_STANCE",
            "  ReloadTime = 0",
            "  PublicTimer = No",
            "End",
            "",
            "CommandButton " + CRAWL_BUTTON,
            "  Command = SPECIAL_POWER",
            "  SpecialPower = " + SPECIAL_POWER,
            "  Options = OK_FOR_MULTI_SELECT NEED_UPGRADE CHECK_LIKE",
            "  Upgrade = " + UPGRADE,
            "  TextLabel = CONTROLBAR:EndCrawl",
            "  ButtonImage = SSHoldLine",
            "  ButtonBorderType = ACTION",
            "  DescriptLabel = CONTROLBAR:EndTooltipCrawl",
            "End",
            "",
        ]
        done = set()
        for barracks in BARRACKS:
            for name in self.command_sets(barracks, "Barracks"):
                if name not in done:
                    done.add(name)
                    lines += self.command_set_override(name, BARRACKS_SLOT, UPGRADE_BUTTON) + [""]
        for unit in self.units:
            for name in self.command_sets(unit):
                if name not in done:
                    done.add(name)
                    lines += self.command_set_override(name, UNIT_SLOT, CRAWL_BUTTON) + [""]
        for unit in self.units:
            lines += [
                "Object " + unit,
                "  AddModule ModuleTag_EndCrawl01",
                "    Behavior = SpecialAbility ModuleTag_EndCrawl01",
                "      SpecialPowerTemplate = " + SPECIAL_POWER,
                "      UpdateModuleStartsAttack = No",
                "    End",
                "  End",
                "  AddModule ModuleTag_EndCrawl02",
                "    Behavior = ProneStanceUpdate ModuleTag_EndCrawl02",
                "      SpecialPowerTemplate = " + SPECIAL_POWER,
                "      RequiredUpgrade = " + UPGRADE,
                "      SpeedShare = 0.5",
                "      DamageShare = 0.5",
                "    End",
                "  End",
            ] + self.prone_states(unit) + ["End", ""]
        return "\r\n".join(lines) + "\r\n"


def main(argv):
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 2
    content = CrawlContent(argv[1], argv[2])
    for name in content.write_clips(argv[3]):
        sys.stderr.write(name + "\n")
    sys.stdout.write(content.map_ini())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
