# END triggers: design

Status: design, no code yet (30/11/2026). Owner decisions are marked **(owner)**; everything
else is a proposal to confirm. Engine line numbers are from master `ea9535a0f`.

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
| Variables | **(owner)** typed, WC3 style; arrays later; only the types the first map needs at first. |
| Loops | **(owner)** none inside expressions. Trigger-level loops (WC3 "For each Integer A", "For each player") later; the format and the VM leave room (section 6.4, 8.6). |
| Storage | **(owner)** the AST is stored in the map; at map load it is compiled into bytecode for a small register VM like SQLite's VDBE. Bytecode may be cached only under a version hash (VM + function table) and a hash of the trigger data, in the user's cache dir, never shipped with the map. No GC language, no Python, no embedded general-purpose language. |
| File | **(owner, proposed)** a separate file in the map folder next to `map.ini` / `map.str`, so EA's `.map` chunks stay untouched; sent to other players like `map.ini` (section 7). |
| Determinism | integer and fixed-point arithmetic only, defined overflow and division by zero, a fixed place in the logic frame, no client-only state (section 8). |
| First consumer | the "Strait of Hormuz" map (section 11, a draft). |

Not in scope now: loops, waits (WC3 `TriggerSleepAction`), arrays, local variables, custom
script text (WC3 "Convert to custom text"), triggers in the base game `Generals/`.

## 2. How Warcraft III does it (public knowledge, the parallels)

Described from public documentation of the file formats and the modding community; no
Blizzard data is copied here.

| WC3 | What it is | END counterpart |
|---|---|---|
| `war3map.wtg` (in the map archive) | the GUI trigger tree in binary: a magic and format version, trigger categories (folders), variables (name, type, array flag and size, initial value), triggers (name, enabled, "initially on", "run on map initialization", comment, category) with their ECA lines. Each ECA line is a kind (event, condition, action), a function name, an enabled flag and its parameters; a parameter is a kind (preset, variable, function, string/literal) plus a value, and a function parameter carries its own parameters (the recursion), a variable parameter an optional array index. Later versions nest ECA blocks (If/Then/Else, loops, And/Or) as child lists. | `Maps/<map>/map.etg`: the same tree as text (section 6). |
| `war3map.wct` | custom-text (JASS) triggers and the map's header code | none: no custom text (no embedded language). |
| `UI/TriggerData.txt` | the function and type tables the World Editor reads: sections for categories, types (name, "usable as a variable", display name, base type), type defaults, presets (named constants of a type), events, conditions, actions and calls (functions returning a value, usable as parameters). Each entry: a version, its parameter types, defaults, limits and a category. | the function table (section 9), compiled into the shared library, not a text file the game parses. |
| `UI/TriggerStrings.txt` | per function a display name ("Unit - A unit Dies") and a sentence with `~` marking the parameter slots, plus a hint | each table entry's `category`, `name`, `phrase` with `{0}` slots, `hint`. |
| `war3map.j` | the World Editor compiles the whole tree to JASS on save: a `globals` block (GUI variables get the `udg_` prefix, triggers `gg_trg_`), `InitGlobals`, per trigger `Trig_<Name>_Conditions` / `_Actions` and `InitTrig_<Name>` (`CreateTrigger`, `TriggerRegister...` per event, `TriggerAddCondition`, `TriggerAddAction`), and the map-init runner. GUI functions are often wrappers ("BJ" functions in `Blizzard.j`) over natives in `common.j`. | the compiler runs **at map load** in the game (not at save), from the tree. Our table entries map straight to C++ implementations ("natives"); no wrapper language layer. |
| JASS VM | the game compiles JASS to bytecode at map load and interprets it. Integers are 32-bit and wrap; reals are 32-bit floats (lockstep relied on identical x86 float behaviour); integer division by zero ends the running thread (worse in some patches); a thread is killed after a fixed operation limit; handles are reference counted and GUI maps "leak" locations and groups. | integers wrap by definition, division by zero is defined (8.2), no floats, a per-run instruction budget (8.5), no heap objects at run time: values are integers and IDs, nothing to leak or free. |
| Player numbering | GUI "Player 1 (Red)" is `Player(0)` in JASS: a classic off-by-one | one numbering, 1-based everywhere (GUI, text, function arguments), like the engine's `Player_N_Start` waypoints. |
| `GetLocalPlayer()` | allowed in JASS; using it in game state desyncs | no local-player function at all (8.4). |

What we take: the ECA model, the type and function tables with categories and sentences,
nested parameters, variables with types, comments as lines, enable/disable per trigger and per
line, "initially on", map initialization as an event. What we do differently: compile at
load from the tree (no generated source language), integer-only determinism by construction,
type checks the World Editor does not do (event responses used without their event, 5.4).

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
            editor (Swift / WPF clients)                game (z_generals)
                     | text commands                      |
   Editor/core  ---- uses ----+                +---- uses ---- GameLogic glue
                              v                v
                 Core/Libraries/Source/EndTriggers   (proposed location, no engine deps)
          model (AST) | text form: parse + print | checker | function table (descriptions)
          compiler -> Program (bytecode)          | VM + Process (runtime state)
                                                  ^ engine implementations of the functions
                                                    (GeneralsMD/.../GameLogic/EndTriggers/)
```

- One C++20 library, used by the editor core and the engine, with no engine headers: model,
  text form, checker, function **descriptions**, compiler, VM. The editor core builds from
  `Editor/` with `END_EDITOR_REPOSITORY_DIR` (`Editor/core/CMakeLists.txt:191`) already pointing
  at the repository root, so it can add the library by path.
- The engine side adds the **implementations** of the functions (they touch `Object`,
  `Player`, `AutoDepositUpdate`...) in Zero Hour (`GeneralsMD/Code/GameEngine/Source/GameLogic/EndTriggers/`),
  indexed by the same function IDs. A unit test fails when a description has no implementation
  or the reverse.
- Pipeline at map load: read `map.etg` → parse (text → AST, once, at the boundary) → check
  (names, types, event responses) → compile (AST → `Program`) → link (names → engine handles
  for this game: players by start position, object templates, areas, map strings) → run
  (`Process` each frame).

## 5. The model in C++

### 5.1 Three layers: document, program, process

| Layer | Type | Lifetime | Mutable | Saved where |
|---|---|---|---|---|
| Document (AST) | `etg::TriggerMap` | editor: while the map is open; engine: during load only | editor only | `map.etg` (text) |
| Program | `etg::Program`: bytecode, constant pool, name table, per-trigger entry points | from load to the end of the game | never | optional bytecode cache (8.7) |
| Link table | `etg::Links`: names resolved to this game's handles | from load to the end | never | rebuilt on every load, never cached |
| Process | `etg::Process`: variable values, per-trigger on/off, next periodic frames, event queue, counters | the game | each frame | save games (7.4), logic CRC (8.8) |

The program is shared and immutable; everything that changes while the game runs is in the
process. A trigger's file flag "initially on" is program; "is on now" is process.

### 5.2 The AST: `std::variant` of typed structs, `unique_ptr` only where it recurses

Following `AGENTS.md` ("END Editor C++ core style"): closed sets are variants of typed structs,
`enum class` only, no `new`/`delete`, a recursive member is a `std::unique_ptr` (or a
container) and only there.

```cpp
namespace etg {
    enum class ValueType : std::uint8_t { integer, boolean, player, unit, unitType, area, text, trigger };
    enum class BinaryOp : std::uint8_t { add, sub, mul, div, mod, eq, ne, lt, le, gt, ge, and_, or_ };
    enum class UnaryOp : std::uint8_t { neg, not_ };
    using FunctionId = std::uint16_t;  // index into the function table; the file stores the name

    struct Expression;

    struct IntegerLiteral { std::int32_t value = 0; };
    struct BooleanLiteral { bool value = false; };
    struct TextLiteral { std::string utf8; };                 // a map.str label or plain text
    struct VariableRef { std::string name; };                 // arrays later: + std::unique_ptr<Expression> index
    struct Call { FunctionId function; std::vector<Expression> arguments; };   // recursion via the container
    struct Unary { UnaryOp op; std::unique_ptr<Expression> operand; };
    struct Binary { BinaryOp op; std::unique_ptr<Expression> left, right; };

    struct Expression {
        std::variant<IntegerLiteral, BooleanLiteral, TextLiteral, VariableRef, Call, Unary, Binary> node;
    };

    struct Action;
    struct ActionCall { Call call; };
    struct SetVariable { std::string variable; Expression value; };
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
    struct Category { std::string name; };
    struct TriggerMap {
        std::uint32_t formatVersion = 1;
        std::vector<Category> categories;
        std::vector<Variable> variables;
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
| Copy for undo snapshots | trivial | needs a deep copy (or snapshot as text, 10.3) |

Proposal: the tree for the AST (one model for editor and engine, simplest to read), flat
only for the compiled program. Switch the engine-side AST to the flat form only if profiling
ever shows parse/check time matters (it will not at these sizes); the text form stays the
interface either way, so the switch would not change the file.

### 5.4 The checker

Runs in the editor on every edit (errors shown on the line) and in the engine at load:

- every name exists (variable, trigger, area, object type, map string label);
- types match the function table (an argument's type, a condition is boolean, `set X = e` has
  `e` of X's type); integer literals fit `int32`;
- **event responses** (`event.unit()`, `event.killer()`, `event.player()`) are used only in a
  trigger whose every event provides them (WC3 lets "Triggering unit" be used anywhere and
  returns null);
- a trigger used by `trigger.enable()` exists; variable initial values are constants
  (literals, or functions marked `constant` in the table such as `start_player(1)`);
- no recursion is possible (there is no "run trigger" action yet; when it comes, the checker
  rejects cycles or the VM counts depth).

## 6. The text form (file, agent server, review)

One grammar is the file format, the agent server's form, and what reviewers read. It
round-trips: `print(parse(text)) == text` for canonical text, `parse(print(tree)) == tree` for
any tree. The printer is canonical (fixed indentation, one line per event/condition/action,
minimal parentheses from precedence), so a saved file diffs cleanly in git.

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

trigger "Oil price" category "Oil" {
  events {
    time.every(5)
  }
  actions {
    set TensionLevel = TensionPoints / 100
    oil.set_income(unit_type(""), 100 + 20 * TensionLevel)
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
file       = "etg" INT { category | variable | trigger }
category   = "category" STRING
variable   = "variable" type NAME "=" expr
trigger    = "trigger" STRING [ "category" STRING ] { flag } "{" [comment] events [conditions] actions "}"
flag       = "disabled" | "initially_off"
events     = "events" "{" { ["-"] call } "}"            # "-" prefix: the line is disabled
conditions = "conditions" "{" { ["-"] expr } "}"
actions    = "actions" "{" { action } "}"
action     = ["-"] ( call | "set" NAME "=" expr | if | comment )
if         = "if" expr "{" { action } "}" [ "else" "{" { action } "}" ]
comment    = "#" text-to-end-of-line
expr       = or ; precedence low→high: or, and, not, comparison (== != < <= > >=), + -, * / %, unary -
primary    = INT | "true" | "false" | STRING | NAME | call | "(" expr ")"
call       = ID { "." ID } "(" [ expr { "," expr } ] ")"
```

- Function IDs are dotted lowercase (`unit.dies`, `oil.set_income`), stable forever; the
  display name and phrase are separate and may change.
- Reserved for later: `variable integer Kills[8] = 0` and `Kills[i]`, `for each integer A
  from 1 to 10 { ... }`, `for each player { ... }`, `wait(2)`. A version-1 parser rejects them.
- Text literals are UTF-8 with `\"` and `\\` escapes; `label("MAP:...")` is a map.str label.
- A `.etg` file with a higher `etg` version than the game knows is a load error with that
  message, never a partial read.

### 6.3 The GUI form

The GUI shows each line as its function's phrase with the arguments put in, WC3 style:
`oil.set_income(unit_type(""), 100 + 20 * TensionLevel)` reads "Oil derricks - Set the income
of **all oil derricks** to **(100 + (20 x TensionLevel))**". The phrase form is for reading only
and is not parsed back; the text form is.

### 6.4 Room for loops and waits

- Format: loops are new `Action` alternatives with an action list body, exactly like
  `IfThenElse` already is; nothing else changes.
- VM: loops compile to the jumps the VM has from the start (`Goto`, `IfNot`) and a loop
  register; "For each Integer A" gets its counter as a hidden per-run register, not a global
  like WC3's `bj_forLoopAIndex`. The instruction budget (8.5) bounds them.
- Waits: the interpreter never recurses on the C++ stack and keeps a run's state (trigger,
  program counter, registers) in a plain struct, so a run can be suspended at a `wait`, kept
  in the process, saved and resumed later. Not built now.

## 7. The file and how it reaches the game

### 7.1 Where

`Maps/<map>/map.etg` next to `map.ini` and `map.str` **(owner, proposed)**; UTF-8 text in the
grammar above; lowercase name (Linux is case sensitive). EA's `.map` chunks are untouched,
and the editor's byte-for-byte round trip of the `.map` (`--roundtrip-maps`) stays as it is.
The editor writes it in the user data folder like the map's other files.

Alternatives considered: a new chunk inside the `.map` (changes EA's file, every map
transfer and cache path already handles it, but the editor would no longer keep the `.map`
byte for byte); a binary DataChunk file (smaller, not diffable, a second format besides the
text one the agent server needs). Text in its own file is the simplest that does everything.

### 7.2 Loading (verified)

- `GameLogic::startNewGame` calls `loadMapINI(TheGlobalData->m_mapName)` before the map loads
  (`GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp:1476`).
  `loadMapINI` (2668–2740) takes the **pristine** map name for a map from a save game (2681–2683),
  cuts the file name off to the folder (2690–2697) and reads `map.ini` (2705–2710), `solo.ini`
  (2715) and `map.str` (2725–2728) from it.
- **Change**: in the same function, after `map.str`, read `map.etg` into memory, parse, check
  and compile it (no engine handles needed yet), keeping the `Program` in a new
  `TheEndTriggers` subsystem. Linking needs the players, so it runs after
  `TheScriptEngine->newMap()` (`GameLogic.cpp:1681`, players are made by
  `ThePlayerList->newGame()` at 1675): resolve `start_player(N)` the way the existing helper
  `startPositionTeam` does (`GameLogic.cpp:876–891`: the occupied slot whose `getStartPos()` is
  N-1, player `player<slot>`), object type names to templates, area names to
  `PolygonTrigger`s (`Core/GameEngine/Include/GameLogic/PolygonTrigger.h:105`, `:140`).
- Name keys: linking may call `NAMEKEY` (players, templates), which is fine here: it is after
  the game data is loaded (the `AGENTS.md` rule is about keys made during engine init). No name
  key number is ever stored in the program, the cache, a save or the CRC; the constant pool
  holds names and the link table is rebuilt every load.
- A file that fails to parse or check: the game logs the errors and runs the map with no END
  triggers, shown as one on-screen line; every client has the same file, so every client does
  the same (open question 5).

### 7.3 Map transfer (verified; what has to change)

Today the host announces which optional files a map has in a bit mask and sends each one
before the `.map`:

| Step | Today | Change |
|---|---|---|
| Probe | `GameInfo::setMap` (`Core/GameEngine/Source/GameNetwork/GameInfo.cpp:524–618`) sets `m_mapMask` bits: 1 map, 2 `.tga` preview, 4 `map.ini` (564–572), 8 `map.str`, 16 `solo.ini`, 32 `assetusage.txt`, 64 `readme.txt` | probe `map.etg`, set **128**. The mask goes into the game options as `M=%2.2x` (1004, 1007) and is read back with `grabHexInt` (1237); 0x80 fits the two hex digits. |
| Path | `GetINIFromMap` etc. (`Core/GameEngine/Source/GameNetwork/FileTransfer.cpp:168–212`) | add `GetTriggersFromMap(path)` → `<folder>\map.etg` (declare in `FileTransfer.h`) |
| Send | `DoAnyMapTransfers` (`FileTransfer.cpp:216–254`) sends each file whose bit is set, then the `.map` | add `if (ok && mask & 128) ok = doFileTransfer(GetTriggersFromMap(...))` before the `.map` |
| Receive: extension | `hasValidTransferFileExtension` (`Core/GameEngine/Source/GameNetwork/ConnectionManager.cpp:58–87`: map, ini, str, wak, tga, txt) refuses others (checked in `processFile`, 800) | add `etg` |
| Receive: size and content | `TransferFileType` (89–99), `transferFileRules` (107–115, e.g. `.ini` 2 MB), `hasValidTransferFileContent` (130–, `.ini`: no NUL bytes) | add `TransferFileType_Etg`, a rule `{ ".etg", 1 MB }` and a content check: no NUL bytes and the first line starts with `etg `. The full parse happens at load. |
| Map identity | `MapCache` CRC is of the `.map` only: `calcCRC` (`Core/GameEngine/Source/GameClient/MapUtil.cpp:84–106`) at `addMap` (650); a cached entry is reused when the `.map` size matches (594). `GameInfo::setMapCRC` / `setMapSize` (`GameInfo.cpp:626–700`) mark a player as having the map when CRC and size match. | **Needed**: with the CRC of the `.map` alone, a player with an older `map.etg` and the same `.map` counts as having the map, gets no transfer and desyncs. Fold `map.etg` (when present) into `m_CRC` after the `.map` bytes, and include its size in the freshness check at 594 (and in `MapCache.ini`). Maps without `map.etg` keep their CRC, so lobbies and the test replays are unchanged. (`map.ini` has the same gap today; open question 7.) |

Retail compatibility is not a goal here; transfers only need to work between our builds.

### 7.4 Save games and replays

- Save games embed the `.map` only (`GameStateMap.cpp:78`) and `loadMapINI` reads the map
  folder of the pristine map (above), so `map.etg` is read from the original folder too. The
  process is saved in a new snapshot block next to `CHUNK_ScriptEngine`
  (`GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameState.cpp:341`) with the source
  hash of the program it belongs to; loading a save whose hash differs from the file now on
  disk refuses with a message instead of running other triggers on old state.
- Replays store the map and its CRC; with 7.3 the CRC covers `map.etg`, so a replay of a
  trigger map played against another `map.etg` is detected as a different map.

## 8. Determinism

Lockstep multiplayer and replays need every client to compute the same state. The
cross-platform replay CI (Windows x86, macOS arm64, Linux x86_64) checks it.

### 8.1 Where in the frame the triggers run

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
  cleared, and the results of this frame's EA scripts. If both systems write the same thing
  (a derrick's income), the END trigger wins in that frame. The order is fixed: EA scripts →
  END triggers → team states → sequential scripts.
- Their effects are in this frame's logic CRC (computed at 4079, after the script engine).
- Engine events (a unit dies during frame F's object updates) are queued in the process and
  handled in frame F+1's pass, in the order they were raised. Events raised by trigger actions
  in a pass (later: a variable changes) are appended to the same queue and handled in the same
  pass, up to a fixed depth. Within one event, triggers run in file order.
- "Map initialization" triggers run in the first pass (frame 0), before any other event.
- Periodic events count logic frames (`LOGICFRAMES_PER_SECOND`, `Core/GameEngine/Include/Common/GameCommon.h:67`);
  seconds in the file are converted to frames once at compile time, in integers.

### 8.2 Arithmetic

| Case | Rule |
|---|---|
| Integer | `int32`, two's complement, `+ - *` **wrap** (computed in `uint32`; C++20 defines the conversion back), like JASS. Open question 4: wrap or saturate. |
| Division | truncates toward zero; `x / 0 = 0`, `x % 0 = 0`; `INT32_MIN / -1 = INT32_MIN` (wraps), `INT32_MIN % -1 = 0`. |
| Comparison, boolean | exact; `and` / `or` short-circuit, left to right. |
| Fixed point (later, when a map needs fractions) | type `fixed`, Q16.16 in `int32`; multiply in `int64` then arithmetic shift (defined in C++20), divide by zero = 0, same wrap rule. |
| Values read from the engine that are `Real` (a distance, health) | converted by one fixed rule (scale, then truncate toward zero) inside the function implementation. The logic floats themselves are already identical across platforms (that is what the replay CI checks, under `ScopedFPUGuard`, `GameLogic.cpp:3997`); the VM never computes in float. |
| Evaluation order | arguments left to right, then the call; a condition list stops at the first false one. |

### 8.3 Iteration and randomness

- Functions that walk objects (counts in an area, later "for each unit") walk in object ID
  order (or `TheGameLogic`'s object list order, which is logic state); never a hash map's
  order or pointer order.
- A random function uses the logic random generator only (`GameLogicRandomValue`), never the
  client one.

### 8.4 No client-only state in logic

- No "local player", camera, selection, screen, options, language or real time function.
- Text is only an argument of display actions (a message, a label); it is never compared or
  computed with in logic. A display action reads logic state and changes only the client (like
  `OIL_DERRICK_INCOME_DISPLAY`, kept in `InGameUI`'s xfer).
- The compiler is deterministic too (no unordered containers, no pointer-keyed order): every
  client compiles the same file to the same bytecode. A unit test compiles the fixtures on all
  three CI platforms and compares the bytecode hashes.

### 8.5 Instruction budget

Each run of a trigger has a fixed budget of VM instructions (like JASS's operation limit, but
counted deterministically in instructions, not time). Running out ends that run the same way
on every client and is logged once per trigger. Without loops a run is bounded by its size
anyway; the budget is for loops later.

### 8.6 The VM (VDBE style)

A register machine over a flat array of ops, like SQLite's VDBE (`opcode, p1, p2, p3`):

```cpp
enum class OpCode : std::uint8_t {
    integer, copy, loadVar, storeVar,            // r[p2] = p1; r[p2] = r[p1]; r[p2] = var[p1]; var[p1] = r[p2]
    add, sub, mul, div, mod, neg,                // r[p3] = r[p1] op r[p2]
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
  conditions and of its actions, per event kind the list of triggers listening to it.
- A pass: take the queued events; for each event, the triggers that are on and listen to it,
  in file order: run the conditions, and if true the actions.

### 8.7 Bytecode cache

Compiling a map's triggers is expected to take well under a millisecond; the cache is the
last thing to build, and only if measuring shows it is worth it.

- Key: `SHA-256(map.etg bytes)`; the cache file also stores a magic, the VM version, the
  function table hash (a hash of every entry's ID, kind, parameter and return types, computed
  from the table at build time) and a checksum of its own bytes. Any mismatch: the file is
  ignored and deleted, the program is compiled from the source.
- Contents: the program (ops, constant pool by name). Never a link table, name keys or
  pointers.
- Location: the platform's user cache dir (macOS `~/Library/Caches/<app>/etg/`, Windows
  `%LOCALAPPDATA%\<app>\Cache\etg\`, Linux `$XDG_CACHE_HOME/<app>/etg/` or `~/.cache/...`, iOS
  the app's Caches dir), found by platform code in `Core/GameEngineDevice/`. Never in the map
  folder, never transferred.
- In CI and debug builds the game compiles anyway and compares with the cached program.

### 8.8 Logic CRC

`GameLogic::getCRC` (`GameLogic.cpp:4447`) covers objects, the random seed and the partition
manager. The process (variable values, trigger on/off) is added under its own marker
**only when the map has END triggers**, so desyncs in trigger state are seen at once, and the
CRC of maps without triggers (all current test replays) is unchanged: no re-base.

## 9. The function table

One table, compiled into the shared library, is what the WC3 `TriggerData.txt` and
`TriggerStrings.txt` are together. Per entry:

| Field | Example |
|---|---|
| `id` (stable, in files) | `oil.set_income` |
| `kind` | event, call (returns a value; used in conditions and arguments), action |
| `category` (GUI grouping) | "Oil derricks" |
| `name` (GUI list) | "Set the income of oil derricks" |
| `phrase` | "Set the income of {0} to {1}" |
| `hint` | one plain sentence |
| `parameters` | types and defaults: `unitType = unit_type("")`, `integer = 0` |
| `returns` | a `ValueType` (calls) |
| `provides` (events) | which event responses it gives (`event.unit`, `event.killer`) |
| `constant` | can be evaluated at link time (`start_player(N)` with constant N) |

The editor reads the table from the library directly (no generated copy, unlike EA's script
templates that `end-editor-cli --script-templates` extracts from engine source); the engine
pairs each entry with its implementation. Adding an entry changes the table hash and thus
invalidates bytecode caches; removing or renaming an ID breaks files and is not allowed after
release (deprecate instead).

## 10. Editor

### 10.1 UI (both clients: SwiftUI on macOS, WPF on Windows)

- The Maps mode switch becomes **Map | Triggers | Legacy scripts**; Legacy scripts is the
  existing read-only view, last and plain.
- Triggers, WC3 layout: on the left the tree of categories and triggers (and a Variables
  button opening the variables list: name, type, initial value); on the right the selected
  trigger: name, comment, Enabled, Initially on, then **Events / Conditions / Actions** with one
  line per item as its phrase, the arguments underlined and clickable. Nested `if` blocks show
  as child lists. Disabled lines grey, lines with errors red with the checker's message.
- New / edit line: a dialog with the function list (category filter and search) and the
  phrase; clicking an argument opens the argument dialog: **Preset** (constants of the type),
  **Variable** (variables of the type), **Function** (calls returning the type, with their own
  arguments, recursively), **Value** (a literal), and for integers **Arithmetic** (`a op b`). The
  same as WC3's parameter window.
- Drag and drop of lines within and between sections (only where the kind fits), copy and
  paste of lines as text form, Delete, Disable/Enable line, Ctrl/Cmd+Z.
- **Text view** per trigger: the text form, editable, applied on Apply with the checker's
  errors at their lines.
- **Purple** like the object editor's convention ("this map changes it"): a trigger, variable
  or line that differs from the last saved `map.etg` is purple; back to the saved value, not
  purple. Computed in the core per trigger by comparing its canonical text with the saved one
  (by trigger name), per line by a diff of the line texts. Open question 3.

### 10.2 Core: commands, store, agent server

- Commands (tab separated, parsed once at the C ABI boundary into typed values; an expression
  argument is parsed there into an AST, malformed is refused before anything runs):
  `triggers.add <category> <name>`, `triggers.rename`, `triggers.delete`, `triggers.move
  <name> <category> <index>`, `triggers.flags <name> <enabled> <initially_on>`,
  `triggers.set_text <name> <text form>` (replace one trigger), `triggers.line.add <name>
  <path> <text>`, `triggers.line.set`, `triggers.line.move <name> <from path> <to path>`,
  `triggers.line.delete`, `triggers.line.enable`, `triggers.arg.set <name> <path> <expression>`,
  `triggers.variable.add|set|delete`, `triggers.category.add|rename|delete`. A path is
  `actions/2/then/0` style, from the trigger root.
- Store (sqlite_orm only, `core/src/storage.h`): `map_trigger_categories`, `map_triggers`
  (name, category, flags, purple, error count), `map_trigger_lines` (trigger, path, depth, kind,
  phrase, text form, enabled, purple, error), `map_trigger_parts` (a phrase's parts: text or an
  argument with its path, type and text form), `map_trigger_variables`, and the function table
  for the pickers (`trigger_functions`: id, kind, category, name, phrase, types).
- Agent server (`Editor/README.md` "Agent server"): `GET /map/triggers` (the tree, flags,
  errors), `GET /map/triggers/<name>` (its text form, lines with paths and phrases),
  `GET /map/triggers.etg` (the whole file as it would be saved), `GET /triggers/functions[?search=]`
  (the table); edits go through `POST /command` with the commands above. An agent can thus read
  a trigger as text, change it with `triggers.set_text`, and read the checker's answer.

### 10.3 Undo and saving

- One history with the rest of the map: `LayerFiles` (`Editor/core/src/layer_files.h`), the
  snapshot an undo step of the map's own files goes back to, gets the trigger file's canonical
  text next to `map.ini` and `map.str`; `MapDocument::recordLayer` (`map_document.h:139`)
  records it. An edit = one step; a drag = one step; the text view's Apply = one step. Undo
  restores the exact text, and the tree is parsed again from it (cheap), so no deep-copy of
  trees is needed.
- Save writes `map.etg` next to `map.ini` in the map's folder (user data, never the game
  folder), only when the map has triggers; Play (`map.play`) refuses when the checker has errors.

## 11. Hormuz: first map's needs (DRAFT, to be confirmed by the owner)

> **DRAFT.** A plausible mechanic to derive the first function set from. Names and numbers
> are placeholders; the owner decides the real ones.

**Mechanic.** A tension value rises with fighting in the strait and slowly falls when it is
quiet; oil income of every derrick follows it ("fighting makes oil expensive").

1. Integer `TensionPoints` 0..1000, `TensionLevel = TensionPoints / 100` (0..10).
2. A unit dies inside the area "Strait": +10; a structure dies inside "Strait" or "Kharg": +50.
3. Every 10 s: −5 (not below 0).
4. Every 5 s: every oil derrick pays `100 + 20 * TensionLevel` per payout (the existing
   `doSetOilDerrickIncome`, `ScriptActions.cpp:4125`, sets `AutoDepositUpdate`'s scripted
   amount; `getIncome()` at `AutoDepositUpdate.cpp:213` applies it at the next payout in
   `update()`, 148). No per-player loop: one action sets the income of all derricks.
5. Kharg Island (optional): whoever owns the object named "KhargTerminal" gets 150 % on
   their own derricks (everyone else's reset to 100 %), re-applied every 5 s, so a capture
   moves the bonus.
6. The income is shown on screen ("Oil $<income>", the existing income display) and a message
   is shown when the level reaches 8 ("Crisis in the strait").

**Minimal set derived from it.**

| Kind | ID | Meaning | Engine hook |
|---|---|---|---|
| Event | `map.init()` | once, frame 0 | first pass |
| Event | `time.every(seconds)` | periodic | frame counter in the process |
| Event | `unit.dies()` | any object dies; provides `event.unit`, `event.killer` | `Object::onDie` (`GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Object.cpp:4726`) queues it |
| Event (optional) | `unit.owner_changes()` | capture; provides `event.unit`, `event.player` | `Object::onCapture` (`Object.cpp:4671`) |
| Condition | (expressions) | comparisons, `and`, `or`, `not` | VM |
| Call | `area("Name")` → area | a polygon trigger by name, linked at load | `PolygonTrigger::pointInTrigger` (`PolygonTrigger.h:141`, integer coordinates) |
| Call | `area.contains(area, unit)` → boolean | the unit's position is inside | same |
| Call | `unit.is_structure(unit)` → boolean | KindOf STRUCTURE | `Object::isKindOf` |
| Call | `unit_named("Name")` → unit | a map object by its script name | the script engine's named objects |
| Call | `unit.owner(unit)` → player | the controlling player | `Object::getControllingPlayer` |
| Call | `event.unit()`, `event.killer()`, `event.player()` | event responses | the event being handled |
| Call | `start_player(N)`, `player(N)` → player | 1-based; constant when N is | link table (7.2) |
| Call | `unit_type("Name")` → unit type | an object template; `""` = every object with an AutoDepositUpdate | link table |
| Call | `min(a, b)`, `max(a, b)`, `clamp(x, lo, hi)` | integers | VM |
| Call | `label("MAP:...")` → text | a map.str string | link table |
| Action | `set Var = expr` | | VM |
| Action | `if / else` | blocks of actions | VM jumps |
| Action | `oil.set_income(unitType, amount)` | as `OIL_DERRICK_SET_INCOME` | `ScriptActions::doSetOilDerrickIncome` with a player pointer instead of a name |
| Action | `oil.set_income_percent(unitType, percent)` | as `OIL_DERRICK_SET_INCOME_PERCENT` | same |
| Action | `oil.player_set_income_percent(player, unitType, percent)` | as `PLAYER_OIL_DERRICK_SET_INCOME_PERCENT` | same |
| Action | `oil.show_income(unitType, text)`, `oil.hide_income(unitType)` | as `OIL_DERRICK_INCOME_DISPLAY` / `_HIDE` | `ScriptActions.cpp:4162`, `:4174` |
| Action | `message.all(text)` | a message line for every player | `TheInGameUI` (display only) |
| Action | `trigger.enable(trigger, on)` | turn a trigger on/off | process |
| Types | integer, boolean, player, unit, unit type, area, text, trigger | variables only need **integer** for this map | |

## 12. Open questions for the owner

1. Is the Hormuz draft mechanic (tension from deaths in the strait, decay, income `100 + 20 x level`, optional Kharg bonus) the right direction, and what are the real numbers?
2. File: `Maps/<map>/map.etg` as canonical text (diffable, the same form as the agent server's) — OK, or do you want a binary file?
3. Purple in the trigger editor: changed since the last save, or changed since the map was opened?
4. Integer overflow: wrap like JASS, or saturate at the int32 limits?
5. A trigger file with errors at game start: run the map without END triggers and show a line (proposed), or refuse to start the game?
6. Should triggers be able to read and set legacy EA counters and flags (a bridge while maps migrate), or are the two systems fully separate?
7. Fold `map.ini` into the map CRC too (closes the same stale-file gap; changes the CRC of our maps that have a `map.ini`)?
8. Zero Hour only, or the base game `Generals/` too?

## 13. Phased plan

| Phase | Content | Verified by |
|---|---|---|
| 1. Core model | the shared library: AST, text form (parse + canonical print), checker, function table descriptions (the Hormuz set as data), format version 1 | Catch2 tests in the editor core's suite (`ctest`), run by `unit-tests.yml` on Linux, macOS, Windows: round trips text→tree→text and tree→text→tree on fixtures and on generated random trees; every checker error; refused future syntax (`for each`, arrays); the Hormuz draft as a fixture file. `Editor/format.sh --check`. |
| 2. Editor UI | store tables, commands, undo through `LayerFiles`, purple, save/load of `map.etg`, the Triggers tab (both clients), Legacy scripts tab, agent endpoints | core tests (each command, refusals, one undo step per edit, saved→undone→saved byte for byte, purple on/off); `--roundtrip-maps` still 150/150 byte for byte (the `.map` is untouched); `--ui-check-triggers` on macOS (gui-sandbox VM) and Windows (VM): create a trigger, nested argument, drag a line, text view apply, undo/redo, save, reopen; the agent server driven with curl; `Editor/README.md` Test coverage table updated. |
| 3. Engine | compiler and VM in the library; engine glue (`TheEndTriggers`: load in `loadMapINI`, link after `newMap`, pass in `ScriptEngine::update`, events from `Object::onDie`), CRC marker, save-game block, map transfer and map identity changes (7.3), bytecode cache last | VM unit tests (arithmetic table incl. overflow and division by zero, short-circuit, budget, bytecode hash equal on the three CI platforms); **Cross-platform Replay Tests unchanged** (maps without `map.etg`: same CRC sequences, no re-base); `-headless -testMap` on a test map built at run time from a game map plus a generated `map.etg` (like `scripts/qa/maps/run-map-scripting-tests-macos.sh`), printing variable values in `TEST_MAP` lines; a LAN game between two machines: the client without the map gets `map.etg`, a client with a stale `map.etg` is offered the transfer, the game stays in sync; save and load mid-game. |
| 4. Hormuz set | the engine implementations of the section 11 functions, the Hormuz map's triggers (after the owner confirms the mechanic) | headless test map: kills in the area raise `TensionPoints`, players' money and the derrick income in `TEST_MAP` lines match the formula; a recorded replay on the generated test map added to `Tests/replays/` so the replay CI plays it on Windows, macOS and Linux; the owner plays it. |
