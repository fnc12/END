#!/usr/bin/env python3
"""Writes END's SWALLOWED die modules for every infantry and vehicle of Zero Hour's data.

    make_swallowed_modules_ini.py <Zero Hour INI folder> <out.ini>

The folder is the game's INI unpacked (Data/INI/Object/*.ini and Data/INI/FXList.ini under it, for example
`build_big.py unpack <Zero Hour>/INIZH.big <folder>`: the archive in the game's top folder, whose files the game
reads, not the older Data/INI/INIZH.big); it is only read, nothing of it is copied into the output but the
names of objects and sounds. The output is assets/generalsx-big/Data/INI/EndSwallowedModules.ini (END-SANDWORM-PLAN.md
4.2): for each object whose KindOf has INFANTRY or VEHICLE (an ObjectReskin takes its source's KindOf) an `Object`
block that adds a DestroyDie (the body removed at once) and an FXListDie, both for `DeathTypes = NONE +SWALLOWED`;
for each PORTABLE_STRUCTURE (an Overlord's or a Helix's cannon, tower or bunker, swallowed with its carrier, 4.3) the
DestroyDie only: without it the dead cannon would stay on the map, its carrier's crunch is its sound.
An infantry unit's FX list holds only the sounds of the FX list its normal death plays (its own death voice), one FX
list per voice; infantry whose normal death plays no voice (the angry mob's nexus, the burning and toxic bodies the
game's deaths leave) get only the DestroyDie; a vehicle's (aircraft included) holds the shared crunch, the game's CarCrush until phase 3 brings
the map's own sound.

The game's headless content test (-testMapSwallowModules, scripts/qa/maps/run-sandworm-map-tests-macos.sh) fails for
any infantry or vehicle without them, so run this again when the game's data or END's units change.
"""
import glob
import os
import re
import sys

VEHICLE_FX_LIST = "FX_SwallowedVehicle"
VEHICLE_SOUND = "CarCrush"
MODULE_START = re.compile(r"^\s*(Behavior|Body|Draw|ClientUpdate)\s*=\s*(\S+)\s+(\S+)", re.M)


class GameData:
    """The objects and FX lists of the game's INI folder."""

    def __init__(self, folder):
        self.objects = {}  # name -> (source of a reskin or None, body text)
        self.objectOrder = []
        self.fxListSounds = {}  # FX list name -> its Sound nuggets' names, in order
        for path in sorted(glob.glob(os.path.join(folder, "**", "*.ini"), recursive=True)):
            relative = os.path.relpath(path, folder).replace(os.sep, "/")
            if "/Default/" in "/" + relative:
                continue
            text = self.withoutComments(open(path, encoding="latin-1").read())
            if "/Object/" in "/" + relative:
                self.readObjects(text)
            elif os.path.basename(relative).lower() == "fxlist.ini":
                self.readFxLists(text)

    @staticmethod
    def withoutComments(text):
        return "\n".join(re.split(r";|//", line, maxsplit=1)[0].rstrip() for line in text.splitlines())

    def readObjects(self, text):
        pattern = r"^(Object|ObjectReskin)[ \t]+(\S+)(?:[ \t]+(\S+))?[ \t]*\n(.*?)(?=^(?:Object|ObjectReskin)[ \t]|\Z)"
        for match in re.finditer(pattern, text, re.M | re.S):
            keyword, name, source, body = match.groups()
            if name not in self.objects:
                self.objectOrder.append(name)
            self.objects[name] = (source if keyword == "ObjectReskin" else None, body)

    def readFxLists(self, text):
        for match in re.finditer(r"^FXList[ \t]+(\S+)[ \t]*\n(.*?)(?=^FXList[ \t]|\Z)", text, re.M | re.S):
            name, body = match.groups()
            sounds = re.findall(r"^\s*Sound\s*\n\s*Name\s*=\s*(\S+)", body, re.M)
            self.fxListSounds[name] = sounds

    def kindOf(self, name, seen=()):
        source, body = self.objects[name]
        found = re.search(r"^\s*KindOf\s*=\s*(.*)$", body, re.M)
        if found:
            return found.group(1).split()
        if source and source in self.objects and source not in seen:
            return self.kindOf(source, seen + (name,))
        return []

    def modules(self, name, seen=()):
        """(class, body) of each module of the object, a reskin's own and then its source's."""
        source, body = self.objects[name]
        starts = list(MODULE_START.finditer(body))
        found = []
        for index, start in enumerate(starts):
            end = starts[index + 1].start() if index + 1 < len(starts) else len(body)
            found.append((start.group(2), body[start.end():end]))
        if source and source in self.objects and source not in seen:
            found += self.modules(source, seen + (name,))
        return found

    def deathVoice(self, name):
        """The sounds of the FX list the object's normal death plays: its death voice."""
        for moduleClass, body in self.modules(name):
            if not moduleClass.endswith("DeathBehavior") and moduleClass != "FXListDie":
                continue
            if not self.appliesToNormalDeath(body):
                continue
            for fxList in re.findall(r"^\s*(?:FX\s*=\s*(?:INITIAL\s+)?|DeathFX\s*=\s*)(\S+)", body, re.M):
                sounds = self.fxListSounds.get(fxList, [])
                if sounds:
                    return sounds
        return []

    @staticmethod
    def appliesToNormalDeath(moduleBody):
        found = re.search(r"^\s*DeathTypes\s*=\s*(.*)$", moduleBody, re.M)
        if not found:
            return True
        words = found.group(1).upper().split()
        if "+NORMAL" in words:
            return True
        return bool(words) and words[0] == "ALL" and "-NORMAL" not in words


def fxListNameForVoice(sounds):
    first = sounds[0]
    for suffix in ("VoiceDie", "Die"):
        if first.endswith(suffix) and len(first) > len(suffix):
            return "FX_Swallowed" + first[: -len(suffix)]
    return "FX_Swallowed" + first


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    gameData = GameData(sys.argv[1])
    units = []
    voiceLists = {}
    for name in gameData.objectOrder:
        kinds = gameData.kindOf(name)
        if "INFANTRY" in kinds:
            sounds = gameData.deathVoice(name)
            if not sounds:
                print(f"no death voice: {name} (only the DestroyDie)", file=sys.stderr)
                units.append((name, None))
                continue
            fxList = fxListNameForVoice(sounds)
            if voiceLists.setdefault(fxList, sounds) != sounds:
                fxList = f"{fxList}_{len(voiceLists)}"
                voiceLists[fxList] = sounds
            units.append((name, fxList))
        elif "VEHICLE" in kinds:
            units.append((name, VEHICLE_FX_LIST))
        elif "PORTABLE_STRUCTURE" in kinds:
            units.append((name, None))
    if not units:
        print("no infantry or vehicle found: is it the game's INI folder?", file=sys.stderr)
        return 1

    lines = [
        "; END's SWALLOWED die modules (END-SANDWORM-PLAN.md 4.2). Written by scripts/tooling/make_swallowed_modules_ini.py",
        "; from the game's INI: only names of the game's objects and sounds, nothing of the game is copied. Do not edit",
        "; by hand, run the script again.",
        ";",
        "; A unit swallowed (DeathType SWALLOWED) leaves nothing: the die modules that leave remains (wreck, body, pilot,",
        "; debris) do not take SWALLOWED, ALL leaves it out, so every infantry and vehicle gets its own two modules for it:",
        "; a DestroyDie (the body removed at once) and an FXListDie with its sound, the unit's own death voice for infantry,",
        "; the crunch for vehicles. A portable structure (an Overlord's cannon, swallowed with it) gets the DestroyDie only.",
        "; The game loads this file after its own data (GameEngine::init).",
        "",
        "; ---------------------------------------------------------------------------------------------------------",
        "; The sounds: each infantry voice's death line, and the vehicles' crunch (the game's CarCrush until phase 3).",
        f"FXList {VEHICLE_FX_LIST}",
        "  Sound",
        f"    Name = {VEHICLE_SOUND}",
        "  End",
        "End",
        "",
    ]
    for fxList in sorted(voiceLists):
        lines.append(f"FXList {fxList}")
        for sound in voiceLists[fxList]:
            lines += ["  Sound", f"    Name = {sound}", "  End"]
        lines += ["End", ""]
    lines += [
        "; ---------------------------------------------------------------------------------------------------------",
        f"; The units: {len(units)} infantry, vehicles and portable structures of the game's data.",
    ]
    for name, fxList in units:
        lines += [
            f"Object {name}",
            "  AddModule",
            "    Behavior = DestroyDie ModuleTag_EndSwallowedRemove",
            "      DeathTypes = NONE +SWALLOWED",
            "    End",
        ]
        if fxList:
            lines += [
                "    Behavior = FXListDie ModuleTag_EndSwallowedSound",
                "      DeathTypes = NONE +SWALLOWED",
                f"      DeathFX = {fxList}",
                "    End",
            ]
        lines += ["  End", "End", ""]
    with open(sys.argv[2], "w", encoding="ascii", newline="\n") as out:
        out.write("\n".join(lines))
    print(f"{len(units)} objects, {len(voiceLists)} voices", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
