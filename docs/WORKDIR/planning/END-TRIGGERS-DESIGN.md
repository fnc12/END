# END triggers: design

Status: design, no code yet. First version 30/11/2026 (`72a3b040f`), revised the same day with
the owner's answers (section 14). Owner decisions are marked **(owner)**; everything else is a
proposal to confirm. Engine line numbers are from master `ea9535a0f` / `72a3b040f` (the same
engine code).

## 1. Goal and scope

A new map trigger system for END maps in the style of the Warcraft III World Editor:
map-wide triggers made of **events, conditions and actions**, typed **variables**, and
parameters that can be **nested expressions** (function calls, variables, arithmetic). It
replaces EA's script system for our own maps; it does not remove it.

| Topic | Decision |
|---|---|
| EA scripts | **(owner)** stay as **Legacy scripts**: a separate, less prominent tab in the editor (today's read-only viewer: `Editor/macos/Scripts.swift`, `Editor/windows/EndEditor/Views/ScriptsPanel.cs`, core `Editor/core/src/map_scripts.h`, `editor_core_scripts.cpp`). They keep running in the engine unchanged. |
| Binding | **(owner)** triggers belong to the map, not to a player. Players are reached by functions: `start_player(N)` ("player at start position N"), `player(N)`. Start positions are known at map load ("compile time"). |
| Parameters | **(owner)** any parameter is an expression: literal, variable, function call, arithmetic. |
| Variables | **(owner)** typed, WC3 style; arrays later; only the types the first map needs at first. Besides the map's own variables there are **predefined variables**: references to live engine values (section 8). |
| Loops | **(owner)** none inside expressions. Trigger-level loops (WC3 "For each Integer A", "For each player") later; the format and the VM leave room (6.4, 9.6). |
| Storage | **(owner)** the AST is stored in the map; at map load it is compiled into bytecode for a small register VM like SQLite's VDBE. Bytecode may be cached only under a version hash (VM + function table) and a hash of the trigger data, in the user's cache dir, never shipped with the map. No GC language, no Python, no embedded general-purpose language. |
| Map file | **(owner)** **one map = one file**: a new single-file END map format (an SQLite database) that holds everything of the map: terrain, objects, the per-map INI layer, strings, triggers. No separate trigger file. EA `.map` maps and campaigns keep playing in a compatibility mode (section 7). |
| Map identity | **(owner)** the map CRC is the hash of the whole map file, so it covers all of the map's content. |
| Determinism | integer and fixed-point arithmetic only, a fixed place in the logic frame, no client-only state (section 9). |
| Overflow and errors | **(owner)** Swift style: `+ - *` trap on overflow, `&+ &- &*` wrap; a runtime error aborts the trigger run, marks the trigger failed, the game goes on, identically on every client (section 10). |
| Games | **(owner)** both Zero Hour and the base game; the goal is one client that plays both (Generals data on the Zero Hour engine, a "Classic Generals" option at game start). The trigger system is not Zero Hour-only in design (11.2). |
| First consumer | the "Strait of Hormuz" map (section 13). |

Not in scope now: loops, waits (WC3 `TriggerSleepAction`), user arrays, local variables, custom
script text (WC3 "Convert to custom text"), the bridge to EA counters and flags (8.4), custom
campaigns (room kept, 7.8).

## 2. How Warcraft III does it (public knowledge, the parallels)

Described from public documentation of the file formats and the modding community; no
Blizzard data is copied here.

| WC3 | What it is | END counterpart |
|---|---|---|
| `war3map.wtg` (in the map archive) | the GUI trigger tree in binary: a magic and format version, trigger categories (folders), variables (name, type, array flag and size, initial value), triggers (name, enabled, "initially on", "run on map initialization", comment, category) with their ECA lines. Each ECA line is a kind (event, condition, action), a function name, an enabled flag and its parameters; a parameter is a kind (preset, variable, function, string/literal) plus a value, and a function parameter carries its own parameters (the recursion), a variable parameter an optional array index. Later versions nest ECA blocks (If/Then/Else, loops, And/Or) as child lists. | the trigger tables inside the END map file (7.2), each trigger as canonical text (section 6). |
| the `.w3x` / `.w3m` archive | one MPQ file holding all of the map's files (terrain, objects, triggers, strings, custom object data) | the END map file (section 7): one SQLite file. |
| `war3map.wct` | custom-text (JASS) triggers and the map's header code | none: no custom text (no embedded language). |
| `UI/TriggerData.txt` | the function and type tables the World Editor reads: sections for categories, types (name, "usable as a variable", display name, base type), type defaults, presets (named constants of a type), events, conditions, actions and calls (functions returning a value, usable as parameters). Each entry: a version, its parameter types, defaults, limits and a category. | the function table (section 11), compiled into the shared library, not a text file the game parses. |
| `UI/TriggerStrings.txt` | per function a display name ("Unit - A unit Dies") and a sentence with `~` marking the parameter slots, plus a hint | each table entry's `category`, `name`, `phrase` with `{0}` slots, `hint`. |
| `war3map.j` | the World Editor compiles the whole tree to JASS on save: a `globals` block (GUI variables get the `udg_` prefix, triggers `gg_trg_`), `InitGlobals`, per trigger `Trig_<Name>_Conditions` / `_Actions` and `InitTrig_<Name>` (`CreateTrigger`, `TriggerRegister...` per event, `TriggerAddCondition`, `TriggerAddAction`), and the map-init runner. GUI functions are often wrappers ("BJ" functions in `Blizzard.j`) over natives in `common.j`. | the compiler runs **at map load** in the game (not at save), from the tree. Our table entries map straight to C++ implementations ("natives"); no wrapper language layer. |
| JASS VM | the game compiles JASS to bytecode at map load and interprets it. Integers are 32-bit and wrap silently; reals are 32-bit floats (lockstep relied on identical x86 float behaviour); integer division by zero ends the running thread silently (worse in some patches); a thread is killed after a fixed operation limit, also silently; handles are reference counted and GUI maps "leak" locations and groups. | overflow and division by zero are reported runtime errors (section 10), explicit wrapping operators, no floats, a per-run instruction budget (9.5), no heap objects at run time: values are integers and IDs, nothing to leak or free. |
| Player numbering | GUI "Player 1 (Red)" is `Player(0)` in JASS: a classic off-by-one | one numbering, 1-based everywhere (GUI, text, function arguments), like the engine's `Player_N_Start` waypoints. |
| `GetLocalPlayer()` | allowed in JASS; using it in game state desyncs | no local-player function at all (9.4). |
| Object editor fields | a changed field is shown in purple (bold in some versions); custom units are always purple | the same convention for triggers and variables (12.1). |

What we take: the ECA model, the type and function tables with categories and sentences,
nested parameters, variables with types, comments as lines, enable/disable per trigger and per
line, "initially on", map initialization as an event, the single-file map. What we do
differently: compile at load from the tree (no generated source language), integer-only
determinism by construction, errors that are reported instead of swallowed, type checks the
World Editor does not do (event responses used without their event, 5.4).

## 3. EA's script system and what it teaches

- Each player of the SidesList has its own ScriptList; `ScriptEngine::update`
  (`GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptEngine.cpp:5570`) walks the
  sides in order and runs each one's scripts and active non-subroutine groups (5644–5661) with
  `m_currentPlayer` set, then `ThePlayerList->updateTeamStates()` (5665), clears UI
  interactions (5668) and runs the sequential scripts (5671).
- **Program and process are mixed.** `class Script` (`GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h:608`)
  holds the file's data (name, flags, conditions, actions) next to runtime state
  (`m_frameToEvaluateAt` 634, the `// Runtime fields` block 636–641: profiling times, the
  condition team name); `Condition` (863) carries `m_customData` / `m_customFrame` caches
  (1003–1004); `m_isActive` is both the file's flag and the live state (a one-shot script
  clears it). The same objects are saved by `Script::xfer` (`Scripts.cpp:967`). **(owner)** We
  separate them: a passive *program* (what the file says) and a *process* (the state of the
  running triggers), see 5.1.
- Script parameters are constants of a fixed type (`Parameter`, `Scripts.h:717`, int, real,
  string); counters and flags are the only variables. Our expressions remove both limits.
- `ScriptEngine::crc` is empty (`ScriptEngine.cpp:8628`): script state is not in the logic CRC;
  a desync shows only later through its effects on objects.

## 4. Architecture

```
            editor (Swift / WPF clients)                game (z_generals, g_generals)
                     | text commands                      |
   Editor/core  ---- uses ----+                +---- uses ---- GameLogic glue
                              v                v
     Core/Libraries/Source/EndMap        the END map file: schema, open/read/write (sqlite_orm)
     Core/Libraries/Source/EndTriggers   (proposed locations, no engine deps)
          model (AST) | text form: parse + print | checker | function table (descriptions)
          compiler -> Program (bytecode)          | VM + Process (runtime state)
                                                  ^ engine implementations of the functions
                                                    (Core/GameEngine/.../EndTriggers/, per game data 11.2)
```

- Two C++20 libraries, used by the editor core and the engine, with no engine headers:
  **EndMap** (the map file, section 7) and **EndTriggers** (model, text form, checker, function
  **descriptions**, compiler, VM). The editor core builds from `Editor/` with
  `END_EDITOR_REPOSITORY_DIR` (`Editor/core/CMakeLists.txt:191`) already pointing at the
  repository root, so it can add them by path. The engine is already C++20
  (`cmake/config-build.cmake:92`); EndMap brings SQLite into the game the way the editor core
  does (the system library on Apple platforms, the amalgamation elsewhere,
  `Editor/core/CMakeLists.txt:28–31`) and sqlite_orm (header only).
- The engine side adds the **implementations** of the functions (they touch `Object`,
  `Player`, `AutoDepositUpdate`...), indexed by the same function IDs. A unit test fails when a
  description has no implementation or the reverse.
- Pipeline at map load: open the map file → read the trigger rows → parse (text → AST, once, at
  the boundary) → check (names, types, event responses) → compile (AST → `Program`) → link
  (names → engine handles for this game: players by start position, object templates, areas,
  map strings, predefined variables) → run (`Process` each frame).

## 5. The model in C++

### 5.1 Three layers: document, program, process

| Layer | Type | Lifetime | Mutable | Saved where |
|---|---|---|---|---|
| Document (AST) | `etg::TriggerMap` | editor: while the map is open; engine: during load only | editor only | the map file's trigger tables (7.2) |
| Program | `etg::Program`: bytecode, constant pool, name table, per-trigger entry points | from load to the end of the game | never | optional bytecode cache (9.7) |
| Link table | `etg::Links`: names resolved to this game's handles | from load to the end | never | rebuilt on every load, never cached |
| Process | `etg::Process`: variable values, per-trigger on/off and failed state, next periodic frames, event queue, counters | the game | each frame | save games (7.7), logic CRC (9.8) |

The program is shared and immutable; everything that changes while the game runs is in the
process. A trigger's file flag "initially on" is program; "is on now" is process. Predefined
variables are not in the process: their value lives in the engine and is saved there (8.2).

### 5.2 The AST: `std::variant` of typed structs, `unique_ptr` only where it recurses

Following `AGENTS.md` ("END Editor C++ core style"): closed sets are variants of typed structs,
`enum class` only, no `new`/`delete`, a recursive member is a `std::unique_ptr` (or a
container) and only there.

```cpp
namespace etg {
    enum class ValueType : std::uint8_t { integer, boolean, player, unit, unitType, area, text, trigger };
    enum class BinaryOp : std::uint8_t {
        add, sub, mul,                    // trap on overflow
        wrappingAdd, wrappingSub, wrappingMul,   // &+ &- &*
        div, mod, eq, ne, lt, le, gt, ge, and_, or_ };
    enum class UnaryOp : std::uint8_t { neg, not_ };
    using FunctionId = std::uint16_t;  // index into the function table; the file stores the name

    struct Expression;

    struct IntegerLiteral { std::int32_t value = 0; };
    struct BooleanLiteral { bool value = false; };
    struct TextLiteral { std::string utf8; };                 // a map string label or plain text
    struct VariableRef { std::string name; std::vector<Expression> keys; };   // keys: predefined variables only (8.3)
    struct Call { FunctionId function; std::vector<Expression> arguments; };   // recursion via the container
    struct Unary { UnaryOp op; std::unique_ptr<Expression> operand; };
    struct Binary { BinaryOp op; std::unique_ptr<Expression> left, right; };

    struct Expression {
        std::variant<IntegerLiteral, BooleanLiteral, TextLiteral, VariableRef, Call, Unary, Binary> node;
        SourceSpan span;   // line and columns in the trigger's text, for error messages (10.3)
    };

    struct Action;
    struct ActionCall { Call call; };
    struct SetVariable { VariableRef variable; Expression value; };
    struct IfThenElse { Expression condition; std::vector<Action> then, otherwise; };
    struct Comment { std::string text; };
    // later: struct ForEachInteger { std::string counter; Expression from, to; std::vector<Action> body; };
    //        struct ForEachPlayer { std::vector<Action> body; };
    struct Action {
        std::variant<ActionCall, SetVariable, IfThenElse, Comment> node;
        bool enabled = true;
    };

    struct Event { Call call; bool enabled = true; };
    struct Condition { Expression test; bool enabled = true; };   // a boolean expression; the list is AND-ed

    struct Trigger {
        std::string name, category, comment;
        bool enabled = true;      // WC3 "Enabled": compiled at all
        bool initiallyOn = true;  // WC3 "Initially On": the process starts with it on
        std::vector<Event> events;
        std::vector<Condition> conditions;
        std::vector<Action> actions;
    };
    struct Variable { std::string name; ValueType type; Expression initial; /* later: std::optional<std::int32_t> arraySize */ };
    struct PredefinedInitial { std::string name; std::vector<Expression> keys; Expression value; };  // 8.5
    struct Category { std::string name; };
    struct TriggerMap {
        std::uint32_t formatVersion = 1;
        std::vector<Category> categories;
        std::vector<Variable> variables;
        std::vector<PredefinedInitial> predefinedInitials;
        std::vector<Trigger> triggers;
    };
}
```

Notes:
- Arithmetic and comparison are `Binary`/`Unary` nodes, not table functions (WC3 uses
  "Arithmetic" calls): the text form reads `100 + 20 * Tension`, and the GUI shows them as one
  line with three slots like WC3's.
- Conditions are boolean expressions, so `Or`, `And`, `Not` and comparisons need no special
  condition kinds.
- Names, not pointers, inside the AST (variables, triggers, areas, object types): the text
  form round-trips and renames are explicit edits. Parsing resolves function names to
  `FunctionId` once; an unknown name is a parse error at the boundary.

### 5.3 Alternative kept: one flat node vector (SQLite style)

All nodes in one `std::vector<Node>`, children as `std::int32_t` indices (a node is a
variant of structs whose children are index ranges), a trigger a root index.

| Where | Flat vector | `unique_ptr` tree |
|---|---|---|
| Engine, file side (parse, check, compile, hash) | better: one allocation, cache friendly, trivially hashed and copied, no recursion in destructors | fine: a map has hundreds of nodes, parse is microseconds |
| Bytecode (the compiled `Program`) | **used**: the program is flat (ops with register and jump indices), like VDBE | n/a |
| Editor: drag and drop of subtrees, insert, delete, undo | worse: moving a subtree means rewriting indices or leaving holes and compacting; node identity by index breaks on every edit | better: a subtree is moved by moving one `unique_ptr`; local edits stay local |
| Copy for undo snapshots | trivial | needs a deep copy (or snapshot as text, 12.3) |

Proposal: the tree for the AST (one model for editor and engine, simplest to read), flat
only for the compiled program. Switch the engine-side AST to the flat form only if profiling
ever shows parse/check time matters (it will not at these sizes); the text form stays the
interface either way, so the switch would not change the file.

### 5.4 The checker (type errors are compile errors)

Runs in the editor on every edit (errors shown on the line, 12.1) and in the engine at load,
where any error is handled like a format error (10.1):

- every name exists (variable, predefined variable, trigger, area, object type, map string label);
- types match the function table (an argument's type, a condition is boolean, `set X = e` has
  `e` of X's type, a predefined variable's keys have its key types); integer literals fit `int32`;
- **constant expressions are folded and checked**: `2147483647 + 1`, `1000000 * 1000000`,
  `x / 0` with a literal zero, `INT32_MIN / -1` are compile errors in the editor, with the same
  message the runtime would give (10.3);
- a write to a read-only predefined variable, or a constant written to a predefined variable
  outside its range (8.3), is an error;
- **event responses** (`event.unit()`, `event.killer()`, `event.player()`) are used only in a
  trigger whose every event provides them (WC3 lets "Triggering unit" be used anywhere and
  returns null);
- a trigger used by `trigger.enable()` exists; variable initial values are constants
  (literals, or functions marked `constant` in the table such as `start_player(1)`);
- every function used exists in the function table of the game data the map is for (11.2);
- no recursion is possible (there is no "run trigger" action yet; when it comes, the checker
  rejects cycles or the VM counts depth).

## 6. The text form (storage, agent server, review)

One grammar is how a trigger is stored in the map file (one row per trigger, 7.2), the agent
server's form, and what reviewers read; the whole trigger set printed as one text (the `etg`
form below) is the export and review form. It round-trips: `print(parse(text)) == text` for
canonical text, `parse(print(tree)) == tree` for any tree. The printer is canonical (fixed
indentation, one line per event/condition/action, minimal parentheses from precedence), so an
exported set diffs cleanly in git.

### 6.1 Example

```
etg 1

category "Oil"

variable integer TensionPoints = 0
variable integer TensionLevel = 0

trigger "Strait fighting" category "Oil" {
  # A ship or a unit dies in the strait: tension rises.
  events {
    unit.dies()
  }
  conditions {
    area.contains(area("Strait"), event.unit())
    not unit.is_structure(event.unit())
  }
  actions {
    set TensionPoints = min(1000, TensionPoints + 10)
  }
}

trigger "Oil income" category "Oil" {
  events {
    time.every(5)
  }
  actions {
    set TensionLevel = TensionPoints / 100
    set DepositAmount[unit_type("TechOilDerrick")] = 100 + 20 * TensionLevel
    if TensionLevel >= 8 {
      message.all(label("MAP:HormuzCrisis"))
    } else {
      # nothing
    }
  }
}
```

### 6.2 Grammar (sketch)

```
file       = "etg" INT { category | variable | initial | trigger }
category   = "category" STRING
variable   = "variable" type NAME "=" expr
initial    = "initial" varref "=" expr                   # a predefined variable's start value (8.5)
trigger    = "trigger" STRING [ "category" STRING ] { flag } "{" [comment] events [conditions] actions "}"
flag       = "disabled" | "initially_off"
events     = "events" "{" { ["-"] call } "}"            # "-" prefix: the line is disabled
conditions = "conditions" "{" { ["-"] expr } "}"
actions    = "actions" "{" { action } "}"
action     = ["-"] ( call | "set" varref "=" expr | if | comment )
if         = "if" expr "{" { action } "}" [ "else" "{" { action } "}" ]
comment    = "#" text-to-end-of-line
varref     = NAME [ "[" expr { "," expr } "]" ]         # keys: predefined variables only in version 1
expr       = or ; precedence low→high: or, and, not, comparison (== != < <= > >=),
             + - &+ &-, * / % &*, unary -
primary    = INT | "true" | "false" | STRING | varref | call | "(" expr ")"
call       = ID { "." ID } "(" [ expr { "," expr } ] ")"
```

- Function IDs are dotted lowercase (`unit.dies`, `oil.set_income`), stable forever; the
  display name and phrase are separate and may change. Predefined variables are CamelCase
  names (`DepositAmount`) from the function table's variable section (8.3).
- Reserved for later: user arrays `variable integer Kills[8] = 0` and `Kills[i]`, `for each
  integer A from 1 to 10 { ... }`, `for each player { ... }`, `wait(2)`. A version-1 parser
  rejects them.
- Text literals are UTF-8 with `\"` and `\\` escapes; `label("MAP:...")` is a string of the
  map's string table (7.2) or of the game's.
- Trigger data with a higher format version than the game knows is a format error (10.1),
  never a partial read.

### 6.3 The GUI form

The GUI shows each line as its function's phrase with the arguments put in, WC3 style:
`set DepositAmount[unit_type("TechOilDerrick")] = 100 + 20 * TensionLevel` reads "Set **Deposit
amount** of **Oil derrick** to **(100 + (20 x TensionLevel))**". The phrase form is for reading
only and is not parsed back; the text form is.

### 6.4 Room for loops and waits

- Format: loops are new `Action` alternatives with an action list body, exactly like
  `IfThenElse` already is; nothing else changes.
- VM: loops compile to the jumps the VM has from the start (`Goto`, `IfNot`) and a loop
  register; "For each Integer A" gets its counter as a hidden per-run register, not a global
  like WC3's `bj_forLoopAIndex`. The instruction budget (9.5) bounds them.
- Waits: the interpreter never recurses on the C++ stack and keeps a run's state (trigger,
  program counter, registers) in a plain struct, so a run can be suspended at a `wait`, kept
  in the process, saved and resumed later. Not built now.

## 7. The END map file: one map = one file

### 7.1 Why

Today a map is a folder of files: the `.map` (EA's DataChunk stream: terrain, objects,
polygon triggers, waypoints, sides, teams, EA scripts, world info, the MapPreview), the lobby
preview `.tga`, `map.ini` (the per-map INI layer), `map.str` (the map's strings), `solo.ini`,
`assetusage.txt`, `readme.txt`. Each is announced in a bit mask and transferred on its own, and
the map's identity (the CRC in the map cache and the lobby) covers the `.map` only: a player
with a stale `map.ini` and the same `.map` counts as having the map, gets no transfer and
desyncs. A separate trigger file would have had the same gap.

**(owner)** A new END map format holds everything that belongs to the map in one file; its
identity is the hash of that file, so it covers all of the map's content. Old EA maps keep
working in a compatibility mode (7.6).

### 7.2 The format

An **SQLite database** (**(owner)** any format would do; SQLite is what the editor core
already uses through sqlite_orm). Proposed name: `Maps/<name>/<name>.endmap` (lowercase
extension, Linux is case sensitive). The folder layout of EA maps is kept so the engine's map
name, user Maps folder and map list code stay valid; the folder holds nothing else.

- The header marks the file: `PRAGMA application_id` is a fixed END tag (bytes 68–71 of the
  SQLite header), `PRAGMA user_version` is the format version (bytes 60–63).
- The schema is defined once, in sqlite_orm, in `Core/Libraries/Source/EndMap/` and shared by
  the editor and the engine.

| Table | Holds | Replaces |
|---|---|---|
| `map_info` (one row) | format version, the editor version that wrote it, the game data it is for (Zero Hour / Generals, 11.2) | |
| `map_chunks` (one row) | the map's EA DataChunk stream as one blob: terrain, blend tiles, objects, polygon triggers, waypoints, sides, teams and EA scripts, world info, lighting, MapPreview. Format version 1 stores exactly the bytes a `.map` would have, so every engine parser and the editor's writer are reused unchanged. Later versions may move parts into their own tables, one at a time, each with a format version step. | the `.map` |
| `map_ini` | the per-map INI layer as text, one row per file (`map.ini`, `solo.ini`), parsed by the engine's INI parser as today | `map.ini`, `solo.ini` |
| `map_strings` | label, text (UTF-8): the map's localized strings | `map.str` |
| `map_files` | name, bytes: the lobby preview image, `readme.txt`, `assetusage.txt` | the `.tga`, `readme.txt`, `assetusage.txt` |
| `trigger_categories`, `trigger_variables`, `triggers` | the trigger set: categories in order; variables (name, type, initial value as text); triggers (name, category, order, flags, canonical text, section 6) | |
| `predefined_initials` | the start values of predefined variables that differ from their engine default (8.5) | |

**Identity and determinism.** The map's identity is the hash of the file's bytes as stored and
transferred. SQLite does not promise the same bytes for the same content across library
versions or edit histories (page layout, free pages), so two editors may write different bytes
for the same map. That is fine: different bytes are a different map, and the worst case is a
transfer that was not needed; a stale copy can never pass as current. The editor still writes
canonically to keep files small and stable: it saves with `VACUUM INTO` a new file (no free
pages, no WAL, `journal_mode=DELETE`, a fixed page size), then replaces the old file.

**Untrusted input.** A map file comes from other players over the network. The engine opens it
read-only from memory: the bytes are read through `TheFileSystem` (so it works for loose files
and `.big` archives alike) and handed to `sqlite3_deserialize`, never opened as a writable
path. The connection is hardened before the first query: `SQLITE_DBCONFIG_DEFENSIVE`,
`SQLITE_DBCONFIG_TRUSTED_SCHEMA` off, no extension loading, tight `sqlite3_limit`s. Then the
application id, the format version and the exact schema (tables and columns the version
defines) are checked; anything else is a format error (10.1). Only plain `SELECT`s of known
tables are run.

### 7.3 Loading in the engine

`GameLogic::startNewGame` (`GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp:1230`,
the work in `tryStartNewGame`) loads a map in this order (verified):

1. `loadMapINI(TheGlobalData->m_mapName)` (1476): for a map from a save game it takes the
   **pristine** map name (2681–2683), cuts the file name off to the folder (2690–2697), loads
   `map.ini` (2705–2710) and `solo.ini` (2715) with `INI::load(..., INI_LOAD_CREATE_OVERRIDES)`,
   `map.str` through `TheGameText->initMapStringFile` (2725–2728), and asks the display to
   preload by `AssetUsage.txt` (2731–2737).
2. `TheTerrainLogic->loadMap(m_mapName)` (1479) reads the `.map` chunks.
3. Sides and teams (1499–1668), `ThePlayerList->newGame()` (1675),
   `TheScriptEngine->newMap()` (1681), then objects and the rest.

Changes for an `.endmap`:

- **Open once, first.** At the top of the map load, before `loadMapINI`, a new `TheEndMap`
  subsystem reads the file's bytes and opens the database (7.2). It stays open until the load
  is done; the bytes stay in memory for the game (the save game needs them, 7.7).
- **INI layer and strings from the file.** `loadMapINI` takes the `map_ini` rows and the
  `map_strings` table from `TheEndMap` instead of the folder files. `INI::load` reads a file
  by name today (`Core/GameEngine/Include/Common/INI.h:193`); it gets a load from a memory
  buffer (the engine has `RAMFile`, `Core/GameEngine/Include/Common/RAMFile.h:70`), with the
  map file's name and the row name in its error messages. `GameTextManager` gets a map string
  load from rows next to `parseMapStringFile` (`Core/GameEngine/Source/GameClient/GameText.cpp:1326`).
  The asset usage preload reads its row.
- **Chunks from the file.** Every reader of the map's chunks opens a `CachedFileInputStream` on
  the map path: `TerrainLogic::loadMap` (`Core/GameEngine/Source/GameLogic/Map/TerrainLogic.cpp:1214`),
  `W3DTerrainLogic::loadMap` (`GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameLogic/W3DTerrainLogic.cpp:120`),
  `W3DTerrainVisual::load` (`Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DTerrainVisual.cpp:549`),
  the map cache's metadata read (`Core/GameEngine/Source/GameClient/MapUtil.cpp:220`) and
  `getMapPreviewImage` (`MapUtil.cpp:1130`, the MapPreview chunk at 1228).
  `CachedFileInputStream` already reads the whole file into a buffer; one change there (open an
  `.endmap` path → serve its `map_chunks` blob) covers all of them, and the DataChunk parsers do
  not change.
- **Triggers.** After the INI layer (object templates of the map exist now): read the trigger
  rows, parse, check and compile them into `TheEndTriggers` (no engine handles needed yet).
  Linking needs the players, so it runs after `TheScriptEngine->newMap()` (1681): resolve
  `start_player(N)` the way the existing helper `startPositionTeam` does (`GameLogic.cpp:876–891`:
  the occupied slot whose `getStartPos()` is N-1, player `player<slot>`), object type names to
  templates, area names to `PolygonTrigger`s (`Core/GameEngine/Include/GameLogic/PolygonTrigger.h:105`,
  `:140`), predefined variables to their engine values (8.2), and apply `predefined_initials`.
- **Name keys**: linking may call `NAMEKEY` (players, templates), which is fine here: it is after
  the game data is loaded (the `AGENTS.md` rule is about keys made during engine init). No name
  key number is ever stored in the program, the cache, a save or the CRC; the constant pool
  holds names and the link table is rebuilt every load.
- The same code serves the base game: the map cache, file transfer and terrain readers are in
  `Core/` already; `loadMapINI` and `startNewGame` have their copies in `Generals/`.

### 7.4 Map list, cache and CRC

- `MapCache` lists maps by `*.map` (`MapUtil.cpp:526`); it lists `*.endmap` too. The metadata
  (players, start and supply positions, the name label) comes from the chunks blob through the
  same parsers.
- `calcCRC` (`MapUtil.cpp:84–106`) hashes the whole file through `TheFileSystem`; called on an
  `.endmap` at `addMap` (650) it already covers terrain, objects, INI layer, strings and
  triggers. A cached entry is reused when the size matches (594); `MapCache.ini` keeps name,
  size and CRC as today. Nothing else is needed for the identity: there is no other file that
  could go stale.
- `GameInfo::setMapCRC` / `setMapSize` (`Core/GameEngine/Source/GameNetwork/GameInfo.cpp:626–700`)
  mark a player as having the map when CRC and size match: unchanged.

### 7.5 Map transfer: one file

Today the host announces the optional files in a bit mask and sends each before the `.map`
(verified):

| Step | Today | For an `.endmap` |
|---|---|---|
| Probe | `GameInfo::setMap` (`GameInfo.cpp:524–618`) sets `m_mapMask` bits: 1 map, 2 `.tga` preview, 4 `map.ini` (564–572), 8 `map.str`, 16 `solo.ini`, 32 `assetusage.txt`, 64 `readme.txt`; the mask goes into the game options as `M=%2.2x` (1004, 1007), read back with `grabHexInt` (1237) | the probe finds no side files: the mask is 1 |
| Send | `DoAnyMapTransfers` (`Core/GameEngine/Source/GameNetwork/FileTransfer.cpp:216–254`) sends each file whose bit is set, then the map | only the map file goes; no change in this function |
| Send: packing | `ConnectionManager::sendFile` (`Core/GameEngine/Source/GameNetwork/ConnectionManager.cpp:2306–2343`) sends the whole file as one file command, compressed only for `.tga` | compress `.endmap` too (SQLite pages compress well) |
| Receive: extension | `hasValidTransferFileExtension` (`ConnectionManager.cpp:58–87`: map, ini, str, wak, tga, txt) refuses others | add `endmap` |
| Receive: size and content | `TransferFileType` (89–99), `transferFileRules` (107–115: `.map` 5 MB, `.ini` 2 MB, `.str` 512 KB), `hasValidTransferFileContent` (130–) | `TransferFileType_EndMap`, a rule `{ ".endmap", 16 MB }` (proposed: the file also holds what the side files held), and a content check of the SQLite header magic `SQLite format 3\0`, the END application id and a known format version. The full schema check runs at load (7.2). |

### 7.6 Compatibility mode: EA `.map` maps and campaigns

- A map that is a `.map` is loaded exactly as today: side files from the folder, the bit mask
  transfer, the map cache CRC of the `.map` alone. So retail maps, the official campaigns
  (`Campaign.ini` and their mission `.map`s), existing user maps and the test replays keep
  playing and keep their CRCs: no re-base.
- EA scripts run on both kinds of map. END triggers exist only in an `.endmap`. Predefined
  variables exist on every map, because they are engine values (8.2): EA-format maps simply
  never reference them, and the legacy oil income actions write the same values (8.4).
- The stale side-file gap stays for `.map` maps (remaining question 3, section 14).

### 7.7 Save games and replays

- A save game embeds the pristine map file (`embedPristineMap`,
  `GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameStateMap.cpp:78`), whatever its
  format. For an `.endmap` this embeds everything, triggers included, so on load the INI layer,
  strings and triggers are read from the embedded copy, not from the original folder
  (`loadMapINI`'s pristine-name rule stays for `.map` maps). An END save is self-contained.
- The trigger process is saved in a new snapshot block next to `CHUNK_ScriptEngine`
  (`GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameState.cpp:341`) with the hash of
  the program it belongs to, checked on load as a guard. Predefined variable values are saved
  where they live (8.2).
- Replays store the map and its CRC; the CRC of an `.endmap` covers all of it, so a replay
  played against a changed map is detected as a different map.

### 7.8 Room for custom campaigns

**(owner)** Custom campaigns like the Heroes of Might and Magic III editor's will come: a
campaign is a file with maps and the transitions between them. Room kept, nothing designed:

- a campaign file would be a second SQLite format (`.endcampaign`, proposed) holding its maps
  as `.endmap` blobs, unchanged, so each map keeps its identity (its hash) inside the campaign;
- transitions (which map follows on a win or a loss) and what carries over between maps (a
  later "campaign variable" kind next to predefined variables) are campaign data; the map
  format gets no campaign fields.

### 7.9 The editor and the two formats

- The editor still reads and writes EA maps byte for byte (`--roundtrip-maps` stays 150/150).
- A map with END-only content (triggers, predefined initial values) is saved as `.endmap`;
  "Save as END map" converts any map: the `map_chunks` blob is the output of the editor's
  existing `.map` writer, `map_ini` and `map_strings` come from the map's `LayerFiles`
  (`Editor/core/src/layer_files.h`). Opening an `.endmap` reads them back into the same model.
- Play writes the test copy as `Maps/__EditorTest/__EditorTest.endmap` for an END map.

## 8. Predefined variables

### 8.1 What they are

A predefined variable is a variable the trigger system gives every map; it is **a reference to
a live engine value**, not a copy and not an override of one. Reading it reads the engine's
value; writing it writes the engine's value, which the engine uses from then on. It has a type,
optional keys (8.3), a range, a default (where the engine's value comes from at map load) and
is read-write or read-only.

There is **no "is overridden" flag** anywhere. The current code has exactly that smell:
`AutoDepositUpdate::getIncome` (`GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AutoDepositUpdate.cpp:213–218`)
does `m_scriptIncomeAmount >= 0 ? m_scriptIncomeAmount : getAutoDepositUpdateModuleData()->m_depositAmount`,
with `-1` as the sentinel for "not set" (`AutoDepositUpdate.h:142–143`, added 28/11 for the
legacy actions). That goes away: there is one value, and it is always the one used.

### 8.2 The first one: `DepositAmount`

The deposit amount of `AutoDepositUpdate` (INI `DepositAmount`: what an oil derrick pays per
payout, before upgrade boosts).

Verified facts that shape it:
- `AutoDepositUpdate` is on **11 object types** in Zero Hour: `TechOilDerrick` and ten GLA
  Black Market variants (fakes included). So the value is **per object type**.
- `m_depositAmount` is in the module data: INI data, `const`, shared by every object of the
  type, not saved and not reset per map. It cannot be the live value.

So:
1. At map load, after the INI layer (a map may add its own types with an `AutoDepositUpdate`),
   the engine builds a **live deposit table**: one entry per object template that has an
   `AutoDepositUpdate`, in the thing factory's template order (logic state, the same on every
   client), each **copied from the INI `DepositAmount`**.
2. `AutoDepositUpdate::getIncome` reads the table entry of its object's type (then the upgrade
   boost is added as today, `getUpgradedSupplyBoost`, 229). The per-object
   `m_scriptIncomeAmount` / `m_scriptIncomePercent` go away; `AutoDepositUpdate::xfer` goes to
   version 4 without them (a version 3 save's two ints are read and dropped).
3. The table is **saved in the save game** (xfer, as template name and amount pairs, never name
   keys) and in the logic CRC under the END marker (9.8).
4. The predefined variable `DepositAmount[unitType]` is a reference to the table entry; the
   legacy actions `OIL_DERRICK_SET_INCOME` / `_PERCENT` write the same entries (8.4).

Behaviour that changes from today's legacy actions (they were added on 28/11 and no shipped map
uses them, so changing them is free): a new value applies to every object of the type,
including ones built or spawned later (today only existing objects change), and a percent is
of the INI amount (8.4).

### 8.3 Keys, range, syntax

- `DepositAmount[unit_type("TechOilDerrick")]`: a predefined variable can have keys (here an
  object type). User variables have no keys in version 1 (user arrays come later with their own
  syntax, 6.2); the checker knows each predefined variable's key types.
- Range: `DepositAmount` is `0..100000` (the limit the legacy action clamps to today,
  `ScriptActions.cpp:4135–4140`, chosen so that amount × percent / 100 fits an `Int`). Writing
  a value outside the range is a runtime error (10.3) from a trigger; a constant outside it is a
  compile error. The legacy actions keep clamping, as EA-style actions do.
- `unit_type("")` ("every type with an AutoDepositUpdate") is not a key; the action
  `oil.set_income(unit_type(""), amount)` writes every entry of the table.

### 8.4 Per-player values and the legacy actions (proposal, to confirm)

The legacy actions come in two kinds: `OIL_DERRICK_SET_INCOME` / `_PERCENT` (every owner) and
`PLAYER_OIL_DERRICK_SET_INCOME` / `_PERCENT` (one player's derricks) (`Scripts.h:547–550`,
`ScriptActions::doSetOilDerrickIncome`, `ScriptActions.cpp:4125`). With one value per type, a
per-player income needs the player in the key too. Proposal:

- The live table is per **(player, object type)**: `DepositAmount[player, unitType]`, every
  player's entry copied from INI at map load. `DepositAmount[unitType]` (no player) as a
  **write** sets that type for every player (the neutral one too); as a **read** it is the value
  of the type when all players have the same, and the checker requires the player form where a
  map writes per-player values.
- A derrick pays its **current owner's** entry: a captured derrick pays the new owner's income
  (today the value sticks to the object). That is what the Hormuz Kharg bonus wants anyway.
- Legacy actions: `OIL_DERRICK_SET_INCOME` writes every player's entry of the type;
  `PLAYER_OIL_DERRICK_SET_INCOME` one player's; the `_PERCENT` forms write `INI amount ×
  percent / 100` (percent of the default, not of a value set before; today a percent and an
  amount compose).

Remaining question 1 (section 14) asks the owner to confirm this.

**Bridge to EA counters and flags (later).** **(owner)** wanted, not for Hormuz: ScriptEngine's
counters and flags (`m_counters`, `m_flags`) exposed as predefined variables that reference
ScriptEngine's values (`LegacyCounter["name"]`, `LegacyFlag["name"]`), so a map can migrate
step by step. Not in the first phases.

### 8.5 Initial values

A map can give a predefined variable a start value: the `initial` line of the text form, stored
in `predefined_initials` (7.2), applied at link time after the table is built from INI.
`initial DepositAmount[unit_type("TechOilDerrick")] = 150`. Only entries that differ from the
INI value are stored (12.1).

## 9. Determinism

Lockstep multiplayer and replays need every client to compute the same state. The
cross-platform replay CI (Windows x86, macOS arm64, Linux x86_64) checks it.

### 9.1 Where in the frame the triggers run

`GameLogic::update` (`GameLogic.cpp:3991`) runs, in order: `TheScriptEngine->UPDATE()`
(4044); the time-frozen check (4048–4051); `TheTerrainLogic->UPDATE()` (4056); the logic CRC
when due (4061–4099); the recorder; `processCommandList` (4113); then the object updates
(normal, then sleepy).

Inside `ScriptEngine::update` (`ScriptEngine.cpp:5570`): fades, the end-game timer early
return (5622), `TheScriptActions->update()` (5627), `TheScriptConditions->update()`, countdown
timers, **the per-side EA scripts (5644–5661)**, `updateTeamStates()` (5665), UI interactions
cleared (5668), sequential scripts (5671).

**Proposal: the END trigger pass runs inside `ScriptEngine::update`, right after the per-side
loop (after line 5661) and before `updateTeamStates()` (5665).**

- Same gates as EA scripts: nothing runs while the end-game timer counts down or under the
  debug time freeze (5613, 5622).
- Triggers see this frame's team entered/exited flags and UI interactions before they are
  cleared, and the results of this frame's EA scripts. If both systems write the same value
  (a deposit amount), the END trigger's write is the later one in that frame. The order is
  fixed: EA scripts → END triggers → team states → sequential scripts.
- Their effects are in this frame's logic CRC (computed at 4079, after the script engine).
- Engine events (a unit dies during frame F's object updates) are queued in the process and
  handled in frame F+1's pass, in the order they were raised. Events raised by trigger actions
  in a pass (later: a variable changes) are appended to the same queue and handled in the same
  pass, up to a fixed depth. Within one event, triggers run in file order.
- "Map initialization" triggers run in the first pass (frame 0), before any other event.
- Periodic events count logic frames (`LOGICFRAMES_PER_SECOND`, `Core/GameEngine/Include/Common/GameCommon.h:67`);
  seconds in the file are converted to frames once at compile time, in integers.

### 9.2 Arithmetic

**(owner)** Swift style: overflow traps by default; wrapping is explicit.

| Case | Rule |
|---|---|
| Integer | `int32`, two's complement. `+ - *` and unary `-` **trap** on overflow: a runtime error (10.3). `&+ &- &*` **wrap** (computed in `uint32`; C++20 defines the conversion back). The VM computes every `int32` operation in `int64` and range-checks the result, so the check is exact and the same on every platform (no compiler builtins needed). |
| Division | `/` truncates toward zero, `%` has the sign of the dividend. Division or remainder by zero is a runtime error; `INT32_MIN / -1` and `INT32_MIN % -1` are overflow errors (as in Swift). |
| Constants | constant expressions are folded by the checker; one that would fail at run time is a compile error (5.4). |
| `min`, `max`, `clamp` | cannot overflow. |
| Comparison, boolean | exact; `and` / `or` short-circuit, left to right. |
| Fixed point (later, when a map needs fractions) | type `fixed`, Q16.16 in `int32`; multiply in `int64` then arithmetic shift (defined in C++20); the same trap and wrap rules. |
| Values read from the engine that are `Real` (a distance, health) | converted by one fixed rule (scale, then truncate toward zero) inside the function implementation. The logic floats themselves are already identical across platforms (that is what the replay CI checks, under `ScopedFPUGuard`, `GameLogic.cpp:3997`); the VM never computes in float. |
| Evaluation order | arguments left to right, then the call; a condition list stops at the first false one. |

### 9.3 Iteration and randomness

- Functions that walk objects (counts in an area, later "for each unit") walk in object ID
  order (or `TheGameLogic`'s object list order, which is logic state); never a hash map's
  order or pointer order.
- A random function uses the logic random generator only (`GameLogicRandomValue`), never the
  client one.

### 9.4 No client-only state in logic

- No "local player", camera, selection, screen, options, language or real time function.
- Text is only an argument of display actions (a message, a label); it is never compared or
  computed with in logic. A display action reads logic state and changes only the client (like
  `OIL_DERRICK_INCOME_DISPLAY`, kept in `InGameUI`'s xfer).
- The compiler is deterministic too (no unordered containers, no pointer-keyed order): every
  client compiles the same file to the same bytecode. A unit test compiles the fixtures on all
  three CI platforms and compares the bytecode hashes.
- Error reporting (10.3) is client-side output only; the failed state it reports is logic
  state and the same everywhere.

### 9.5 Instruction budget

Each run of a trigger has a fixed budget of VM instructions (like JASS's operation limit, but
counted deterministically in instructions, not time). Running out is a runtime error like any
other (10.3). Without loops a run is bounded by its size anyway; the budget is for loops later.

### 9.6 The VM (VDBE style)

A register machine over a flat array of ops, like SQLite's VDBE (`opcode, p1, p2, p3`):

```cpp
enum class OpCode : std::uint8_t {
    integer, copy, loadVar, storeVar,            // r[p2] = p1; r[p2] = r[p1]; r[p2] = var[p1]; var[p1] = r[p2]
    loadRef, storeRef,                           // predefined variable p1, keys r[p2..], value r[p3]
    add, sub, mul, neg,                          // r[p3] = r[p1] op r[p2]; overflow: runtime error
    wrappingAdd, wrappingSub, wrappingMul,
    div, mod,                                    // zero, INT32_MIN / -1: runtime error
    eq, ne, lt, le, gt, ge, not_,
    jump, jumpIfNot,                             // pc = p2; if !r[p1] pc = p2
    call,                                        // function p1, args r[p2..p2+n), result r[p3] (n from the table)
    halt,
};
struct Op { OpCode code; std::int32_t p1 = 0, p2 = 0, p3 = 0; };
```

- Registers and variables are `std::int32_t` cells: the checker has proven the types, so
  booleans are 0/1, a player a player index, a unit an `ObjectID`, a unit type / area / text an
  index into the link table. No tagged values, no heap, nothing to collect or free. A unit
  that died is an ID that no longer resolves; functions treat it as "no unit".
- One `Program` per map: ops, constant pool (names, texts), per trigger the entry of its
  conditions and of its actions, per event kind the list of triggers listening to it, and per
  op the source position (trigger, line path, span) for error messages.
- A pass: take the queued events; for each event, the triggers that are on and listen to it,
  in file order: run the conditions, and if true the actions.

### 9.7 Bytecode cache

Compiling a map's triggers is expected to take well under a millisecond; the cache is the
last thing to build, and only if measuring shows it is worth it.

- Key: `SHA-256` of the trigger rows (their canonical text in order); the cache file also stores
  a magic, the VM version, the function table hash (a hash of every entry's ID, kind, parameter
  and return types, computed from the table at build time) and a checksum of its own bytes. Any
  mismatch: the file is ignored and deleted, the program is compiled from the source.
- Contents: the program (ops, constant pool by name). Never a link table, name keys or
  pointers.
- Location: the platform's user cache dir (macOS `~/Library/Caches/<app>/etg/`, Windows
  `%LOCALAPPDATA%\<app>\Cache\etg\`, Linux `$XDG_CACHE_HOME/<app>/etg/` or `~/.cache/...`, iOS
  the app's Caches dir), found by platform code in `Core/GameEngineDevice/`. Never in the map
  file, never transferred.
- In CI and debug builds the game compiles anyway and compares with the cached program.

### 9.8 Logic CRC

`GameLogic::getCRC` (`GameLogic.cpp:4447`) covers objects, the random seed and the partition
manager. The trigger process (variable values, trigger on/off and failed state) and the live
deposit table are added under their own marker **only when the map is an `.endmap` with END
triggers**, so desyncs in trigger state are seen at once, and the CRC of every other map (all
current test replays) is unchanged: no re-base.

## 10. Errors: format, type, runtime

### 10.1 Format errors behave like a malformed INI (verified)

**(owner)** Malformed trigger data behaves exactly like a malformed INI. What the engine does
with a bad `map.ini` today:

- `INI::load` (`Core/GameEngine/Source/Common/INI/INI.cpp`) applies the file block by block as
  it reads. An unknown block throws `INI_UNKNOWN_TOKEN` (473–475); a bad value throws
  (`INI_INVALID_DATA`, `ERROR_BUG`, ...); a failure inside a block is rethrown as an
  `INIException` "Error parsing INI file '<file>' (Line: '<line>')" (457–465, an inner
  `INIException` keeps its own message); the outer `catch (...)` (484–491) prints `[INI] ERROR
  in load('<file>')` to stderr and rethrows. Debug builds stop at a `DEBUG_CRASH` assert first.
- Nobody on the map load path catches it: not `loadMapINI` (`GameLogic.cpp:2705–2710`), not
  `startNewGame` (1230–1243, it catches only `QuitGameException`). It reaches the per-frame
  `try` around `update()` in `GameEngine::execute`
  (`GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp:1118–1143`): an `INIException`
  calls `RELEASE_CRASH(message)`; anything else first cleans up a multiplayer recording
  (`cleanUpReplayFile`) and calls `RELEASE_CRASH("Uncaught Exception in GameEngine::update")`.
- `ReleaseCrash` (`Core/GameEngine/Source/Common/System/Debug.cpp:215–304`) writes
  `ReleaseCrashInfo.txt` in the user data folder (the reason, the last error, a stack), shows
  the "You have encountered a serious error" message box (not when headless or when a crash
  handler is set) and ends the process with `_exit(1)`.
- So a bad `map.ini` **ends the game at map load**, on every client that loads that map, with
  a crash log naming the file and the line. Blocks before the bad line were applied, but no
  game is played on them. (The game's own INI at startup ends the same way, through the init
  `catch` at `GameEngine.cpp:883–900`; only the optional `FXListGeneralsX.ini` merely warns,
  657–672.) `map.str` is lenient: `parseMapStringFile` (`GameText.cpp:1326–`) only asserts in
  debug builds on a duplicate label or an unexpected end and keeps what it read.

For END data this means: a malformed map file (bad header, unknown format version, wrong
schema), a trigger row that does not parse, or a checker error at load (10.2) throws an
`INIException` with "Error in map '<map>', trigger '<name>' line <n>: <message>" from the map
load, and the game ends the same way. Every client has the same file, so every client stops
the same way; nothing half-runs. The editor never lets it come to that: it refuses to Play or
save-for-play a map with errors (12.3).

### 10.2 Type errors are compile errors

A type error (5.4) is shown in the editor at its line and blocks Play. If one still reaches
the game (a file written by hand or by an older editor against another function table), the
load-time checker raises it as a format error (10.1).

### 10.3 Runtime errors

**(owner)** Runtime errors (overflow, division by zero, a predefined variable written out of
range, the instruction budget) are handled the same way on every client in the same frame:

- the current run of the trigger is **aborted** at the failing instruction; the actions before
  it in this run stay done (no rollback);
- the trigger is **marked failed** in the process (with the first error: the frame, the line
  path such as `actions/2`, the operation and its operands); the mark is logic state, saved
  and in the CRC (9.8);
- the game **continues**; other triggers run normally.

Reporting is client output only:
- **Test play from the editor**: a red line on screen, `Trigger "Oil income" failed: overflow in
  action 2 (Tension * 1000000)`, and the same error as a machine-readable line in the game's
  output, which the editor already captures (`play.log`, `Editor/README.md` "Play"). The
  editor's core parses those lines in its tick into a `map_trigger_errors` table; the Triggers
  tab lists them and a click selects that trigger, line and expression (the message carries the
  trigger name, line path and span). Whether the in-game line itself becomes clickable (opening
  an editor URL) is a later nicety.
- **Normal games**: the error goes to the log, once per trigger and error kind; no on-screen
  text for players.

Comparison:

| | Overflow | Division by zero | Runaway code | What the author sees |
|---|---|---|---|---|
| WC3 / JASS | silent wrap | the thread dies silently (some patches crashed) | the thread is killed silently at the operation limit | nothing; the trigger just stops doing things |
| SC2 / Galaxy | not reported | a "Trigger Error" shown in test mode, the thread stops | "execution took too long" error | Trigger Error messages in test play, a trigger debugger with breakpoints |
| END | traps; `&+ &- &*` wrap on purpose | runtime error | runtime error (budget) | a red line in test play that leads to the place in the editor; the log in normal games; constant cases caught while editing |

A trigger debugger (breakpoints, stepping, watching variables, like SC2's) fits the VM (a run
is a plain struct, 6.4) and the editor's link to the test game; not planned now.

## 11. The function table

### 11.1 Entries

One table, compiled into the shared library, is what the WC3 `TriggerData.txt` and
`TriggerStrings.txt` are together. Per entry:

| Field | Example |
|---|---|
| `id` (stable, in files) | `oil.set_income` |
| `kind` | event, call (returns a value; used in conditions and arguments), action, predefined variable |
| `category` (GUI grouping) | "Oil derricks" |
| `name` (GUI list) | "Set the income of oil derricks" |
| `phrase` | "Set the income of {0} to {1}" |
| `hint` | one plain sentence |
| `parameters` | types and defaults: `unitType = unit_type("")`, `integer = 0` |
| `returns` | a `ValueType` (calls, predefined variables) |
| `keys`, `range`, `writable` | predefined variables: `DepositAmount`, keys `[player,] unitType`, `0..100000`, read-write |
| `provides` (events) | which event responses it gives (`event.unit`, `event.killer`) |
| `constant` | can be evaluated at link time (`start_player(N)` with constant N) |
| `games` | the game data it exists for (11.2) |

The editor reads the table from the library directly (no generated copy, unlike EA's script
templates that `end-editor-cli --script-templates` extracts from engine source); the engine
pairs each entry with its implementation. Adding an entry changes the table hash and thus
invalidates bytecode caches; removing or renaming an ID breaks files and is not allowed after
release (deprecate instead).

### 11.2 Both games

**(owner)** The trigger system serves Zero Hour and the base game; the goal is one client that
plays both (Generals data on the Zero Hour engine, a "Classic Generals" option at game start;
the balance differences are analysed separately). So nothing in the design is Zero Hour-only:

- The function table is **per game data**: an entry lists the games it exists for, and the
  map file's `map_info` says which game data the map is for. The checker refuses functions the
  map's game does not have; the table hash includes the game.
- The implementations go where the code they touch lives: in `Core/` when it is shared, with a
  Zero Hour and a base game variant where the engine differs (`AutoDepositUpdate` exists in both
  trees, `Generals/Code/GameEngine/Source/GameLogic/Object/Update/AutoDepositUpdate.cpp`).
- Until the one-client goal is reached, the base game build (`g_generals`) gets the same
  libraries and glue; the replay CI covers Zero Hour first.

## 12. Editor

### 12.1 UI (both clients: SwiftUI on macOS, WPF on Windows)

- The Maps mode switch becomes **Map | Triggers | Legacy scripts**; Legacy scripts is the
  existing read-only view, last and plain.
- Triggers, WC3 layout: on the left the tree of categories and triggers (and a Variables
  button opening the variables list: the map's variables, name, type, initial value, then the
  predefined variables with their keys, engine default and the map's initial value); on the
  right the selected trigger: name, comment, Enabled, Initially on, then **Events / Conditions
  / Actions** with one line per item as its phrase, the arguments underlined and clickable.
  Nested `if` blocks show as child lists. Disabled lines grey, lines with errors red with the
  checker's message, failed lines from the last test play marked with the runtime error (10.3).
- New / edit line: a dialog with the function list (category filter and search) and the
  phrase; clicking an argument opens the argument dialog: **Preset** (constants of the type),
  **Variable** (variables of the type, predefined ones included), **Function** (calls returning
  the type, with their own arguments, recursively), **Value** (a literal), and for integers
  **Arithmetic** (`a op b`, wrapping operators included). The same as WC3's parameter window.
- Drag and drop of lines within and between sections (only where the kind fits), copy and
  paste of lines as text form, Delete, Disable/Enable line, Ctrl/Cmd+Z.
- **Text view** per trigger: the text form, editable, applied on Apply with the checker's
  errors at their lines.
- **Purple** **(owner)**: purple means "differs from its default", like the bold values in
  Xcode's build settings and the object editor's convention (`Editor/README.md` "Purple").
  - A predefined variable is purple when the map gives it an initial value different from the
    INI value (its default); set back to the INI value, it is not purple and no
    `predefined_initials` row is stored.
  - Triggers, the map's variables and categories have no default, so they are always purple
    (like custom units in WC3's object editor).
  - Computed in the core and stored per row (`purple` columns, 12.2); the clients only draw it.

### 12.2 Core: commands, store, agent server

- Commands (tab separated, parsed once at the C ABI boundary into typed values; an expression
  argument is parsed there into an AST, malformed is refused before anything runs):
  `triggers.add <category> <name>`, `triggers.rename`, `triggers.delete`, `triggers.move
  <name> <category> <index>`, `triggers.flags <name> <enabled> <initially_on>`,
  `triggers.set_text <name> <text form>` (replace one trigger), `triggers.line.add <name>
  <path> <text>`, `triggers.line.set`, `triggers.line.move <name> <from path> <to path>`,
  `triggers.line.delete`, `triggers.line.enable`, `triggers.arg.set <name> <path> <expression>`,
  `triggers.variable.add|set|delete`, `triggers.initial.set|clear <predefined> <keys> <value>`,
  `triggers.category.add|rename|delete`. A path is `actions/2/then/0` style, from the trigger
  root.
- Store (sqlite_orm only, `core/src/storage.h`): `map_trigger_categories`, `map_triggers`
  (name, category, flags, purple, error count, failed in last test play), `map_trigger_lines`
  (trigger, path, depth, kind, phrase, text form, enabled, error), `map_trigger_parts` (a
  phrase's parts: text or an argument with its path, type and text form),
  `map_trigger_variables`, `map_predefined_variables` (name, keys, default, initial, purple),
  `map_trigger_errors` (10.3), and the function table for the pickers (`trigger_functions`: id,
  kind, category, name, phrase, types, games). The editor's store is not the map file: the map
  file is written on save (7.9).
- Agent server (`Editor/README.md` "Agent server"): `GET /map/triggers` (the tree, flags,
  errors), `GET /map/triggers/<name>` (its text form, lines with paths and phrases),
  `GET /map/triggers.etg` (the whole set as `etg` text), `GET /triggers/functions[?search=]`
  (the table); edits go through `POST /command` with the commands above. An agent can thus read
  a trigger as text, change it with `triggers.set_text`, and read the checker's answer.

### 12.3 Undo and saving

- One history with the rest of the map: `LayerFiles` (`Editor/core/src/layer_files.h`), the
  snapshot an undo step of the map's own files goes back to, gets the trigger set's canonical
  text next to `map.ini` and `map.str`; `MapDocument::recordLayer` (`map_document.h:139`)
  records it. An edit = one step; a drag = one step; the text view's Apply = one step. Undo
  restores the exact text, and the tree is parsed again from it (cheap), so no deep copy of
  trees is needed.
- Save writes the map file (7.2, 7.9) in the user data folder, never the game folder. Play
  (`map.play`) refuses when the checker has errors.

### 12.4 Localization strings viewer (separate item)

Trigger texts (messages, the oil display label) are localized strings, so the editor needs to
show them. A separate editor item, not part of the trigger phases:

- What `GameText` (`Core/GameEngine/Source/GameClient/GameText.cpp`) loads: `Generals.csf` from
  the language `.big` (the CSF format, `CSF_ID` and friends, 76–83), `data/patch.str` (the
  retail patch overlay, 449–453), and per map `map.str` (`parseMapStringFile`, 1326) or the
  `map_strings` table of an `.endmap`.
- A table of label, text and source, with search by label and by text; the map's strings are
  purple (they differ from the game: they are the map's own or replace a game string).
- The trigger editor's text arguments (`label("MAP:...")`) pick from it, and a map string can be
  added or edited there (stored in the map's strings, one undo step).

## 13. Hormuz: first map's needs

**(owner)** The draft mechanic is the right direction ("sexy"); the numbers are found by
playtesting. The numbers below are starting values for the first playtest.

**Mechanic.** A tension value rises with fighting in the strait and slowly falls when it is
quiet; oil income of every derrick follows it ("fighting makes oil expensive").

1. Integer `TensionPoints` 0..1000, `TensionLevel = TensionPoints / 100` (0..10).
2. A unit dies inside the area "Strait": +10; a structure dies inside "Strait" or "Kharg": +50.
3. Every 10 s: −5 (not below 0).
4. Every 5 s: every oil derrick pays `100 + 20 * TensionLevel` per payout:
   `set DepositAmount[unit_type("TechOilDerrick")] = ...` (8.2); `AutoDepositUpdate` uses it at
   its next payout (`update()`, `AutoDepositUpdate.cpp:148`). No per-player loop: one write sets
   the income of every derrick.
5. Kharg Island (optional): whoever owns the object named "KhargTerminal" gets 150 % on
   their own derricks (everyone else's back to the base), re-applied every 5 s, so a capture
   moves the bonus (the per-player entries of 8.4).
6. The income is shown on screen ("Oil $<income>", the existing income display) and a message
   is shown when the level reaches 8 ("Crisis in the strait"); both texts are map strings.

**Minimal set derived from it.**

| Kind | ID | Meaning | Engine hook |
|---|---|---|---|
| Event | `map.init()` | once, frame 0 | first pass |
| Event | `time.every(seconds)` | periodic | frame counter in the process |
| Event | `unit.dies()` | any object dies; provides `event.unit`, `event.killer` | `Object::onDie` (`GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Object.cpp:4726`) queues it |
| Event (optional) | `unit.owner_changes()` | capture; provides `event.unit`, `event.player` | `Object::onCapture` (`Object.cpp:4671`) |
| Condition | (expressions) | comparisons, `and`, `or`, `not` | VM |
| Predefined variable | `DepositAmount[[player,] unitType]` | the live deposit amount (8.2–8.4) | the live deposit table read by `AutoDepositUpdate::getIncome` |
| Call | `area("Name")` → area | a polygon trigger by name, linked at load | `PolygonTrigger::pointInTrigger` (`PolygonTrigger.h:141`, integer coordinates) |
| Call | `area.contains(area, unit)` → boolean | the unit's position is inside | same |
| Call | `unit.is_structure(unit)` → boolean | KindOf STRUCTURE | `Object::isKindOf` |
| Call | `unit_named("Name")` → unit | a map object by its script name | the script engine's named objects |
| Call | `unit.owner(unit)` → player | the controlling player | `Object::getControllingPlayer` |
| Call | `event.unit()`, `event.killer()`, `event.player()` | event responses | the event being handled |
| Call | `start_player(N)`, `player(N)` → player | 1-based; constant when N is | link table (7.3) |
| Call | `unit_type("Name")` → unit type | an object template; `""` = every type with an AutoDepositUpdate (only where the parameter allows it) | link table |
| Call | `min(a, b)`, `max(a, b)`, `clamp(x, lo, hi)` | integers | VM |
| Call | `label("MAP:...")` → text | a map string | link table |
| Action | `set Var = expr` | user and predefined variables | VM |
| Action | `if / else` | blocks of actions | VM jumps |
| Action | `oil.set_income(unitType, amount)` | writes `DepositAmount` of the type (or every type) for every player, as `OIL_DERRICK_SET_INCOME` | the live deposit table |
| Action | `oil.show_income(unitType, text)`, `oil.hide_income(unitType)` | as `OIL_DERRICK_INCOME_DISPLAY` / `_HIDE` | `ScriptActions.cpp:4162`, `:4174` |
| Action | `message.all(text)` | a message line for every player | `TheInGameUI` (display only) |
| Action | `trigger.enable(trigger, on)` | turn a trigger on/off | process |
| Types | integer, boolean, player, unit, unit type, area, text, trigger | variables only need **integer** for this map | |

The percent actions of the first draft (`oil.set_income_percent`,
`oil.player_set_income_percent`) are not needed: a percent is arithmetic on `DepositAmount`.

## 14. Decisions (30/11/2026) and open questions

### 14.1 Decisions

| # | Topic | Decision | Where |
|---|---|---|---|
| 1 | Hormuz mechanic | the direction is right; numbers by playtesting | 13 |
| 2 | Map file | no separate trigger file; one map = one file, a new END map format (SQLite is fine) with terrain, objects, INI layer, strings, triggers; EA maps and campaigns in a compatibility mode; custom campaigns later (a file of maps and transitions); map CRC = hash of the whole file; the editor keeps the byte-for-byte EA round trip | 7 |
| 3 | Predefined variables | the first is the deposit amount, a reference to the engine's live per-type value (copied from INI at map load, saved, read by `AutoDepositUpdate`); no "is overridden" flag; the legacy oil income actions write the same value | 8 |
| 4 | Purple | everything that differs from its default; a predefined variable when its initial value differs from INI; user triggers and variables always | 12.1 |
| 5 | Overflow, runtime errors | Swift style: trap, `&+ &- &*` wrap; a runtime error aborts the run and marks the trigger failed, the game continues, deterministically; a red line in test play that leads to the editor, the log otherwise; constant overflow caught in the editor | 9.2, 10.3 |
| 6 | Malformed data, type errors | malformed trigger data behaves like a malformed INI (the game ends at map load with a crash log); type errors are compile errors, handled like a format error at load | 10.1, 10.2 |
| 7 | EA counters and flags | a bridge later, as predefined variables referencing ScriptEngine's values; not for Hormuz, not in the first phases | 8.4 |
| 8 | Games | Zero Hour and the base game; goal: one client for both ("Classic Generals"); the function table is per game data | 11.2 |
| 9 | Localization | a strings viewer in the editor, a separate item | 12.4 |
| 10 | Kept rules | AST with `std::variant`, `unique_ptr` only where recursive, flat vector as the alternative; bytecode cache keyed by VM/function-table version and data hash in the user's cache dir; no GC languages; deterministic integer/fixed-point math; program vs process | 5, 9 |

### 14.2 Remaining questions

1. Per-player deposit amounts (8.4): is a live value per (player, object type), with a captured derrick paying its new owner's amount and the percent actions meaning "percent of the INI amount", the right fit for the `PLAYER_OIL_DERRICK_SET_INCOME*` actions?
2. A failed trigger (10.3): does it stay on and run again at its next event (proposed: yes, "failed" is a mark for reporting, like WC3 and SC2 which only stop the thread), or is it turned off after its first error?
3. EA-format `.map` maps keep the CRC of the `.map` alone, so their stale `map.ini` / `map.str` gap stays: leave it (compatibility, no CRC change) or fold the side files into their CRC too (changes the CRC of maps that have side files)?
4. Names: the extension `.endmap` and the campaign file `.endcampaign` (proposed).

## 15. Phased plan

| Phase | Content | Verified by |
|---|---|---|
| 1. Trigger model | EndTriggers library: AST, text form (parse + canonical print), checker (types, event responses, constant folding with the overflow rules), function table descriptions (the Hormuz set as data, per game), predefined variable descriptions, format version 1 | Catch2 tests in the editor core's suite (`ctest`), run by `unit-tests.yml` on Linux, macOS, Windows: round trips text→tree→text and tree→text→tree on fixtures and on generated random trees; every checker error, constant overflow and division by zero included; refused future syntax (`for each`, user arrays); the Hormuz draft as a fixture. `Editor/format.sh --check`. |
| 2. END map format | EndMap library: schema (sqlite_orm), canonical write (`VACUUM INTO`), hardened read-only open from memory with schema check; editor: Save as END map, open `.endmap`, the EA round trip unchanged; engine: open in the map load, INI layer and strings from the file (INI and GameText loads from memory), chunks through `CachedFileInputStream`, map list and CRC (7.4), transfer of one file (7.5), save game self-contained (7.7) | library tests: write → read → same content, malformed and hostile files refused (bad header, wrong version, extra tables, oversized rows); `--roundtrip-maps` still 150/150 byte for byte; every game map converted to `.endmap` and started headless gives the **same logic CRCs** as its `.map` over the first frames; Cross-platform Replay Tests unchanged (the replays use `.map`); a LAN game: a client without the map gets one file, a client with an older `.endmap` is offered the transfer, the game stays in sync; save and load mid-game from an `.endmap`. |
| 3. Editor UI | store tables, commands, undo through `LayerFiles`, purple (12.1), save/load of triggers in the map file, the Triggers tab (both clients), Legacy scripts tab, agent endpoints, test-play errors from `play.log` | core tests (each command, refusals, one undo step per edit, saved→undone→saved byte for byte, purple on/off for predefined initials); `--ui-check-triggers` on macOS (gui-sandbox VM) and Windows (VM): create a trigger, nested argument, drag a line, text view apply, undo/redo, save, reopen; the agent server driven with curl; `Editor/README.md` Test coverage table updated. |
| 4. Engine triggers | compiler and VM in the library (trap and wrap arithmetic, runtime errors, budget); engine glue (`TheEndTriggers`: compile after the INI layer, link after `newMap`, pass in `ScriptEngine::update`, events from `Object::onDie`), the live deposit table and `DepositAmount` (`AutoDepositUpdate` without the sentinel, xfer version 4, the legacy actions on the table), failed marks and error reporting, CRC marker, save-game block; bytecode cache last | VM unit tests (arithmetic table: every overflow and division case traps, wrapping operators wrap, short-circuit, budget; bytecode hash equal on the three CI platforms); **Cross-platform Replay Tests unchanged** (no `.endmap` in them: same CRC sequences, no re-base); `-headless -testMap` on a test `.endmap` built at run time from a game map plus generated triggers (like `scripts/qa/maps/run-map-scripting-tests-macos.sh`), printing variable values and deposit amounts in `TEST_MAP` lines; a trigger that overflows: failed mark, the game goes on, the error line in `play.log`; a malformed trigger row: the game ends at load with the message; save and load mid-game. |
| 5. Hormuz set | the engine implementations of the section 13 functions, the Hormuz map's triggers, then playtesting for the numbers | headless test map: kills in the area raise `TensionPoints`, players' money and the derrick income in `TEST_MAP` lines match the formula; a recorded replay on the generated test map added to `Tests/replays/` so the replay CI plays it on Windows, macOS and Linux; the owner plays it. |
| Later, separate | localization strings viewer (12.4, any time, independent of the phases); the EA counters/flags bridge (8.4); loops and waits (6.4); custom campaigns (7.8); "Classic Generals" on the Zero Hour engine (11.2) | per item |
