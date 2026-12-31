# END triggers: design

Status: design; phases 0 to 3 implemented on 01/12/2026 (6.5, 7.11 to 7.14 and 12.5 list what they
settled), phase 4 (the compiler, the virtual machine and the engine glue) on 02/12/2026 (9.9). First
version 30/11/2026 (`72a3b040f`), revised with the owner's answers of 30/11 and 01/12/2026
(section 14). Owner decisions are marked **(owner)**;
everything else is a proposal to confirm. Engine line numbers are from master `3960f727c` (the
engine code is the same as at `ea9535a0f`).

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
| Map file | **(owner)** **one map = one file**: a new single-file END map format (an SQLite database) that holds everything of the map: terrain, objects, the per-map INI layer, strings, triggers. No separate trigger file. **(owner, 01/12)** EA `.map` maps and campaigns keep playing: at game start they are converted into an `.endmap` in memory, so there is one loading path (7.6). Names **(owner)**: `.endmap`, `.endcampaign`. |
| Map identity | **(owner)** the map's identity covers all of its content, the side files of an EA map included. Proposal adopted: a digest of the canonical content, not of the SQLite bytes (7.3). Retail replays keep finding their maps through the legacy `.map` CRC (7.8). |
| Determinism | integer and fixed-point arithmetic only, a fixed place in the logic frame, no client-only state (section 9). |
| Overflow and errors | **(owner)** Swift style: `+ - *` trap on overflow, `&+ &- &*` wrap; a runtime error aborts the trigger run, marks the trigger failed, the game goes on, identically on every client (section 10). |
| Games | **(owner)** both Zero Hour and the base game; the goal is one client that plays both (Generals data on the Zero Hour engine, a "Classic Generals" option at game start). The trigger system is not Zero Hour-only in design (11.2). |
| First consumer | the "Strait of Hormuz" map (section 13). |

Not in scope now: loops, waits (WC3 `TriggerSleepAction`), user arrays, local variables, custom
script text (WC3 "Convert to custom text"), the bridge to EA counters and flags (8.4), custom
campaigns (room kept, 7.9), Classic Generals mode (11.3).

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
| Object editor fields | a changed field is shown in purple (bold in some versions); custom units are always purple | purple only where the game has an original to differ from: a predefined variable's start value; the map's own triggers, categories and variables are drawn plain (12.1). |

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
  (`cmake/config-build.cmake:92`); EndMap brings sqlite_orm (header only) and SQLite into the
  game (4.1).
- The engine side adds the **implementations** of the functions (they touch `Object`,
  `Player`, `AutoDepositUpdate`...), indexed by the same function IDs. A unit test fails when a
  description has no implementation or the reverse.
- Pipeline at map load: open the map file → read the trigger rows → parse (text → AST, once, at
  the boundary) → check (names, types, event responses) → compile (AST → `Program`) → link
  (names → engine handles for this game: players by start position, object templates, areas,
  map strings, predefined variables) → run (`Process` each frame).

### 4.1 One pinned SQLite everywhere

**(owner, 01/12)** Never the system SQLite, on no platform (Apple included): every build of the
game and of the editor bundles **one fixed SQLite release**, the amalgamation at a pinned
version (the latest release when it is pinned), whatever the OS has, so the project behaves the
same everywhere.

**Done (phase 0, 01/12/2026):** `cmake/sqlite.cmake` pins SQLite **3.54.1** (the latest release
that day; SHA-256 `0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9`) with the
options below as the static library `end_sqlite3`; the editor core, the macOS client (same static
library, `sqlite3.h` through the bridge header) and the WPF client (`end_sqlite3.dll` from the same
source, `Microsoft.Data.Sqlite.Core` + SQLitePCLRaw's dynamic provider) use it, and the start-up
checks are in place (`Editor/README.md`, "SQLite"). The game links it with phase 2 (EndMap).

How SQLite came in before phase 0 (checked):
- The editor core (`Editor/core/CMakeLists.txt:28–43`) links the **system** library on Apple
  platforms (`find_package(SQLite3)`) and elsewhere fetches the amalgamation with
  `FetchContent_Declare(sqlite_amalgamation URL https://www.sqlite.org/2024/sqlite-amalgamation-3460100.zip URL_HASH SHA256=...)`
  (3.46.1, from 2024) and builds it as the static library `end_editor_sqlite3`.
- The macOS client reads the store through the system library too (`Editor/macos/build.sh:22`,
  `-lsqlite3`; `import SQLite3` in `Main.swift`, `Play.swift`, `MapObjects.swift`,
  `Scripts.swift`). The WPF client uses `Microsoft.Data.Sqlite` 10.0.15
  (`Editor/windows/EndEditor/EndEditor.csproj:25`), which brings its own native SQLite build
  (SQLitePCLRaw). So today three different SQLite builds touch the editor's store.
- The game has no SQLite yet.

Plan:
- One CMake file, `cmake/sqlite.cmake` (proposed), declares the amalgamation once:
  `FetchContent_Declare` with the release URL and its `URL_HASH SHA256`, built as one static
  library with fixed compile options (`SQLITE_DQS=0`, `SQLITE_DEFAULT_PAGE_SIZE=4096`,
  `SQLITE_OMIT_LOAD_EXTENSION`, `SQLITE_DEFAULT_FOREIGN_KEYS=1`, threadsafe as the users need).
  The editor core includes it instead of its own block (the Apple branch goes), and the game's
  EndMap library links the same target. Updating SQLite = changing the URL and hash in that one
  file, on purpose, tested like any dependency update.
- The macOS client links the core's static SQLite and its `sqlite3.h` (through the bridge
  header) instead of `-lsqlite3`; the WPF client keeps `Microsoft.Data.Sqlite` only as the ADO
  layer (`Microsoft.Data.Sqlite.Core` with a SQLitePCLRaw provider bound to a native library
  built from the same pinned amalgamation, shipped next to the core DLL), or reads the store
  through the core's C ABI. Either way one SQLite build per release.
- A start-up check in debug and CI builds compares `sqlite3_libversion_number()` with the
  pinned number, in the game, the core and both clients.

## 5. The model in C++

### 5.1 Three layers: document, program, process

| Layer | Type | Lifetime | Mutable | Saved where |
|---|---|---|---|---|
| Document (AST) | `etg::TriggerMap` | editor: while the map is open; engine: during load only | editor only | the map file's trigger tables (7.2) |
| Program | `etg::Program`: bytecode, constant pool, name table, per-trigger entry points | from load to the end of the game | never | optional bytecode cache (9.7) |
| Link table | `etg::Links`: names resolved to this game's handles | from load to the end | never | rebuilt on every load, never cached |
| Process | `etg::Process`: variable values, per-trigger on/off and failed state, whether map.init ran (no event queue: engine events run when raised, 9.1) | the game | each frame | save games (7.8), logic CRC (9.8) |

The program is shared and immutable; everything that changes while the game runs is in the
process. A trigger's file flag "initially on" is program; "is on now" is process. Predefined
variables are not in the process: their value lives in the engine and is saved there (8.2).

### 5.2 The AST: `std::variant` of typed structs, `unique_ptr` only where it recurses

Following `AGENTS.md` ("END Editor C++ core style"): closed sets are variants of typed structs,
`enum class` only, no `new`/`delete`, a recursive member is a `std::unique_ptr` (or a
container) and only there, one type per header (`Core/Libraries/Source/EndTriggers/include/end_triggers/`),
full names. Condensed here (in the code every enumerator and member is on its own line):

```cpp
namespace etg {
    enum class ValueType : std::uint8_t { integer, boolean, player, object, objectType, area, text, trigger };
    enum class BinaryOperator : std::uint8_t {
        add, subtract, multiply,                          // trap on overflow
        wrappingAdd, wrappingSubtract, wrappingMultiply,  // &+ &- &*
        divide, remainder, equal, notEqual, less, lessOrEqual, greater, greaterOrEqual, logicalAnd, logicalOr };
    enum class UnaryOperator : std::uint8_t { negate, logicalNot };
    using FunctionId = std::uint16_t;  // index into the function table; the file stores the name

    // Where a node is written: 1-based line and byte column, length in bytes; all 0 in a tree
    // built in code. Every child that is written somewhere is a Spanned of its node.
    struct SourceSpan { std::uint32_t line, column, length; };
    template<class T> struct Spanned {
        SourceSpan sourceSpan;
        T node;
        bool operator==(const Spanned&) const = default;  // everything, the spans below included
        bool compareNodes(const Spanned& spanned) const;   // the nodes only (NodeComparator)
    };

    struct Expression;

    struct IntegerLiteral { std::int32_t value = 0; };
    struct BooleanLiteral { bool value = false; };
    struct TextLiteral { std::string utf8; };                 // a map string label or plain text
    struct VariableReference { std::string name; std::vector<Spanned<Expression>> keys; };  // keys: predefined variables only (8.3)
    struct Call { FunctionId functionId; std::vector<Spanned<Expression>> arguments; };     // recursion via the container
    struct UnaryOperation { UnaryOperator unaryOperator; std::unique_ptr<Spanned<Expression>> expression; };
    struct BinaryOperation {
        BinaryOperator binaryOperator;
        std::unique_ptr<Spanned<Expression>> leftExpression;
        std::unique_ptr<Spanned<Expression>> rightExpression;
    };

    struct Expression {
        std::variant<IntegerLiteral, BooleanLiteral, TextLiteral, VariableReference, Call, UnaryOperation,
                     BinaryOperation> node;
    };

    struct Comment { std::string text; };                     // a "//" line, kept where it was written
    struct Action;
    struct SetVariable { Spanned<VariableReference> variableReference; Spanned<Expression> expression; };
    struct IfThenElse {
        Spanned<Expression> conditionExpression;
        std::vector<Spanned<Action>> thenActions;
        std::vector<Spanned<Action>> elseActions;
    };
    // later: struct ForEachInteger { std::string counter; Spanned<Expression> from, to; std::vector<Spanned<Action>> body; };
    //        struct ForEachPlayer { std::vector<Spanned<Action>> body; };
    struct Action { std::variant<Call, SetVariable, IfThenElse, Comment> node; };  // the line's span is its Spanned's

    struct Event { Call call; };                              // the span of Spanned<Event> is the call's
    struct Condition { Expression expression; };              // a boolean expression; the list is AND-ed

    struct Trigger {
        std::string name;
        std::string categoryName;
        bool enabled = true;      // WC3 "Enabled": compiled at all
        bool initiallyOn = true;  // WC3 "Initially On": the process starts with it on
        std::vector<Spanned<Comment>> comments;               // WC3's trigger comment
        std::vector<std::variant<Spanned<Event>, Spanned<Comment>>> events;
        std::vector<std::variant<Spanned<Condition>, Spanned<Comment>>> conditions;
        std::vector<Spanned<Action>> actions;
    };
    struct Variable { std::string name; ValueType valueType; Spanned<Expression> initialExpression; /* later: array size */ };
    struct PredefinedInitialValue { Spanned<VariableReference> variableReference; Spanned<Expression> expression; };  // 8.5
    struct Category { std::string name; };
    struct TriggerMap {
        std::uint32_t formatVersion = 1;
        std::vector<std::variant<Spanned<Category>, Spanned<Comment>>> categories;
        std::vector<std::variant<Spanned<Variable>, Spanned<Comment>>> variables;
        std::vector<std::variant<Spanned<PredefinedInitialValue>, Spanned<Comment>>> predefinedInitialValues;
        std::vector<std::variant<Spanned<Trigger>, Spanned<Comment>>> triggers;
    };
}
```

Notes:
- Arithmetic and comparison are `BinaryOperation`/`UnaryOperation` nodes, not table functions
  (WC3 uses "Arithmetic" calls): the text form reads `100 + 20 * Tension`, and the GUI shows them
  as one line with three slots like WC3's.
- Conditions are boolean expressions, so `Or`, `And`, `Not` and comparisons need no special
  condition kinds.
- Names, not pointers, inside the AST (variables, triggers, areas, object types): the text
  form round-trips and renames are explicit edits. Parsing resolves function names to
  `FunctionId` once; an unknown name is a parse error at the boundary.
- **Source positions are not part of a node, they wrap it.** A node struct holds only what it
  means; where it was written is in the `Spanned<T>` that holds it, and every child that is
  written somewhere is such a `Spanned`: operands (`std::unique_ptr<Spanned<Expression>>`),
  arguments and keys (`std::vector<Spanned<Expression>>`), the expressions of `set`, `if`,
  variables and initial values, every line of a block (events, conditions, actions, comments),
  and every item of the set (categories, variables, initial values, triggers). The parser
  (`Parser`) builds the `Spanned` of each child as it reads it and returns the root as a
  `Spanned<T>` too. A parenthesized expression spans what is inside; an `if` spans its header;
  a trigger the keyword `trigger`; the set `etg 1`. There is no separate position tree and no
  "part index" convention: a position is read from the child itself.
- **Two comparisons.** `Spanned`'s `==` (defaulted) compares everything, the spans at every depth
  included: two parses of the same text are `==`, the same node written elsewhere is not.
  `spanned.compareNodes(other)` compares the nodes alone, recursively: `NodeComparator`
  (`node_comparator.h`) has one template for a `Spanned` (compare its node), one for lists
  (`std::equal` with both ranges), one for variants and one for the operand pointers, and one
  overload per kind of node that walks its children with `compare` again. A kind of node without
  an overload does not compile, so no position is compared by accident. A tree built in code has
  empty spans; tests compare it with a parsed tree by `compareNodes`, and check positions and
  byte-exact round trips with `==`.
- **The checker and the printer.** The `Checker` takes the `TriggerMap` and reports each error at
  the span of the `Spanned` child it is about (an argument, a key, a line); in a tree built in
  code that is position 0. The printer never looks at spans.
- Comments are lines of the document (`Comment`), kept where they were written: in a block they
  are entries of its list, at the top level an entry of the group of the item after them.
  They mean nothing to the game; the checker skips them.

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
- **event responses** (`event.object()`, `event.killer()`, `event.player()`) are used only in a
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
canonical text, `parse(print(tree)).node == tree` for any tree. The printer (`Printer`) is
canonical (fixed indentation, one statement per line, minimal parentheses from precedence), so an
exported set diffs cleanly in git. Text that is not canonical (other spacing, `;` between
statements, items in another order) parses to the same tree and prints canonically.

### 6.1 Example

```
etg 1

category "Oil"

variable integer TensionPoints = 0
variable integer TensionLevel = 0

trigger "Strait fighting" category "Oil" {
  // A ship or another object dies in the strait: tension rises.
  events {
    object.did_die()
  }
  conditions {
    area.contains(area("Strait"), event.object())
    not object.is_structure(event.object())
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
    set DepositAmount[object_type("TechOilDerrick")] = 100 + 20 * TensionLevel
    if TensionLevel >= 8 {
      message.all(label("MAP:HormuzCrisis"))
    } else {
      // nothing
    }
  }
}
```

### 6.2 Grammar (sketch)

```
file       = "etg" INT { comment | category | variable | initial | trigger }
category   = "category" STRING
variable   = "variable" type NAME "=" expr
initial    = "initial" varref "=" expr                   -- a predefined variable's start value (8.5)
trigger    = "trigger" STRING [ "category" STRING ] { flag } "{" { comment } events [conditions] actions "}"
flag       = "disabled" | "initially_off"
events     = "events" "{" { call | comment } "}"
conditions = "conditions" "{" { expr | comment } "}"
actions    = "actions" "{" { action | comment } "}"
action     = call | "set" varref "=" expr | if
if         = "if" expr "{" { action | comment } "}" [ "else" "{" { action | comment } "}" ]
comment    = "//" text-to-end-of-line                    -- a line of its own
varref     = NAME [ "[" expr { "," expr } "]" ]         -- keys: predefined variables only in version 1
expr       = or ; precedence low→high: or, and, not, comparison (== != < <= > >=),
             + - &+ &-, * / % &*, unary -
primary    = INT | "true" | "false" | STRING | varref | call | "(" expr ")"
call       = ID { "." ID } "(" [ expr { "," expr } ] ")"
```

Statements (the top-level items, events, conditions, actions) end at the end of their line, or
at a `;` that another statement follows on the same line (6.5).

- Function IDs are dotted lowercase (`object.did_die`, `oil.set_income`), stable forever; the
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
`set DepositAmount[object_type("TechOilDerrick")] = 100 + 20 * TensionLevel` reads "Set **Deposit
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

### 6.5 What the implementation settled (phase 1, 01/12/2026)

The grammar sketch of 6.2 left these open or ambiguous; the parser and printer do this:

- **Line based.** Every category, variable, initial value, event, condition and action is a
  statement that ends at the end of its line; an expression never continues on the next line.
  An `if` block's `}` and its `else {` are on one line.
- **Optional `;`, like Swift.** One statement per line is the norm, but `;` may separate several
  statements on one line (`set A = 1; set B = 2`, `category "A"; category "B"`, `}; set C = 3`
  after an `if`), and a `;` at the end of a line is allowed. A `;` is not an empty statement
  (`;;` is an error) and does not end a block (`a; }` is an error); `{` and `}` of a block stay
  on lines of their own. The printer writes one statement per line, so `a; b` prints back as two
  lines: the byte-exact round trip holds for canonical text.
- **Comments are `//` lines** (owner, 01/12: one-line comments, two slashes). A comment is a line
  of its own (`set X = 1 // why` is an error) and can be at the top level, at the start of a
  trigger (its comment, WC3's trigger comment), and inside the events, conditions and actions
  blocks at any depth; not between a trigger's blocks. They are kept in the document where they
  were written (5.2), so a parsed set prints back byte for byte. A top-level comment belongs to
  the group of the item after it (comments at the end of the text stay at the end). One space
  after `//` is part of the syntax.
- **A line is turned off by commenting it out**: `// object.did_die()`. There is no other way to
  disable a line (the earlier `- ` prefix is gone). A commented-out line is a comment: it is not
  parsed and **not type-checked**, and a commented-out event gives no event responses. A trigger
  is still turned off as a whole with its `disabled` flag, and a disabled trigger is checked.
- **Negative literals**: `-5` (minus right before the digits) is the literal -5, so
  `-2147483648` is `INT32_MIN`; a negation of a literal prints as `-(5)`, of a negation as
  `-(-x)`. This keeps `parse(print(tree)).node == tree` exact.
- **Comparisons do not chain** (`a < b < c` is a parse error, as in Swift); write parentheses.
- **A trigger as a value**: `trigger("Name")`, a constant call like `area("Name")`, for
  `trigger.enable(trigger("Crisis"), false)`. `trigger` is also a keyword; a keyword is read as a
  call only when `(` follows it directly.
- **Reserved now** so that later syntax cannot break files: `for`, `each`, `while`, `wait` and
  user arrays (`variable integer K[8]`, `K[1]` on a user variable) are refused with "not in format
  version 1". `#` is not a comment and is refused.
- **Untrusted input**: nesting (parentheses, unary operators, `if` blocks) is limited to 200
  levels; texts and comments must be valid UTF-8.
- **Positions**: every written node of the tree is a `Spanned` (5.2): errors and the editor's
  highlighting take line and column from the node they are about; the node structs themselves
  hold no positions.

## 7. The END map file: one map = one file

### 7.1 Why

Today a map is a folder of files: the `.map` (EA's DataChunk stream: terrain, objects,
polygon triggers, waypoints, sides, teams, EA scripts, world info, the MapPreview), the lobby
preview `.tga`, `map.ini` (the per-map INI layer), `map.str` (the map's strings), `solo.ini`,
`assetusage.txt`, `readme.txt`. Each is announced in a bit mask and transferred on its own, and
the map's identity (the CRC in the map cache and the lobby) covers the `.map` only: a player
with a stale `map.ini` and the same `.map` counts as having the map, gets no transfer and
desyncs. A separate trigger file would have had the same gap.

**(owner)** A new END map format holds everything that belongs to the map in one file, and its
identity covers all of the map's content. **(owner, 01/12)** EA maps are not a second loading
path: at game start an EA map is converted into an `.endmap` in memory and runs through the
same pipeline (7.6). One loading path for every map.

### 7.2 The format

An **SQLite database** (**(owner)** any format would do; SQLite is what the editor core
already uses through sqlite_orm). **(owner)** Name: `Maps/<name>/<name>.endmap` (lowercase
extension, Linux is case sensitive). The folder layout of EA maps is kept so the engine's map
name, user Maps folder and map list code stay valid; the folder holds nothing else.

- The header marks the file: `PRAGMA application_id` is a fixed END tag (bytes 68–71 of the
  SQLite header), `PRAGMA user_version` is the format version (bytes 60–63).
- The schema is defined once, in sqlite_orm, in `Core/Libraries/Source/EndMap/` and shared by
  the editor, the engine and the converter (7.6).

| Table | Holds | Replaces |
|---|---|---|
| `map_info` (one row) | format version, the game data it is for (Zero Hour / Generals, 11.2), the converter version for a converted EA map (7.6) | |
| `map_chunks` (one row) | the map's EA DataChunk stream as one blob: terrain, blend tiles, objects, polygon triggers, waypoints, sides, teams and EA scripts, world info, lighting, MapPreview. Format version 1 stores exactly the bytes a `.map` would have, so every engine parser and the editor's writer are reused unchanged. Later versions may move parts into their own tables, one at a time, each with a format version step. | the `.map` |
| `map_ini` | the per-map INI layer as text, one row per file (`map.ini`, `solo.ini`) in load order, parsed by the engine's INI parser as today | `map.ini`, `solo.ini` |
| `map_strings` | label, text (UTF-8): the map's localized strings | `map.str` |
| `map_files` | name, bytes: the lobby preview image, `readme.txt`, `assetusage.txt`; (17/12/2026) the map's own W3D animation clips, `art/w3d/<clip>.w3d` (see below) | the `.tga`, `readme.txt`, `assetusage.txt` |
| `trigger_categories`, `trigger_variables`, `triggers` | the trigger set: categories in order; variables (name, type, initial value as text); triggers (name, category, order, flags, canonical text, section 6) | |
| `predefined_initials` | the start values of predefined variables that differ from their engine default (8.5) | |
| `map_slots` (version 3) | (24/12/2026) the map's slot rules, one row per lobby slot (see below) | |
| `map_rules` (version 3) | (24/12/2026) the map's rules as a whole, key and value (see below) | |

No row holds a timestamp, a path of the machine that wrote it, or anything else that is not
map content.

**A map's own animation clips** (17/12/2026). `map_files` also takes `art/w3d/<clip>.w3d`: `<clip>` 1 to 15 of
`a-z 0-9 _` (the W3D name field; lowercase, so one clip has one name everywhere), the bytes one or more W3D
animation chunks (`0x200` or the compressed `0x280`) whose header names the clip, nothing else (no mesh, no
hierarchy: `end_map::W3dAnimationFileChecker`; a map file is untrusted and the W3D loader trusts its input). The
schema does not change. While the map is loaded the game
finds the clips like its own files (`FileSystem::mountMapFiles` in `GameLogic::startNewGame`, unmounted in
`GameLogic::reset`): an animation `<skeleton>.<clip>` loads `<clip>.w3d` from `Art/W3D/`. A clip whose path the
game has already is not mounted, so a map only adds names. The map's INI attaches a clip to a unit with
`ExtendModule <draw module tag>` (`ThingTemplate::parseExtendModule`): `ConditionState` blocks (and
`DefaultConditionState`, `AliasConditionState`, `TransitionState`) parsed on top of a copy of the unit's
`W3DModelDraw`, a state with the same conditions replaced. The game's asset manager forgets its "missing animation"
list when a map is loaded, so a clip one map lacked is found by the next map that has it. Clips are client only: the
logic and its CRC never see them. The editor reads `art/w3d/*.w3d` next to an EA map and keeps an END map's clips
through open and save (`MapAnimationFolder`, `MapSideFiles::animationFiles`).

**The END a map needs** (17/12/2026). The format version (`map_info.format_version`, the same number in the
header's `PRAGMA user_version`) is the oldest END format that can play the map, not the newest the writer knows:
`end_map::FormatVersionRule` gives it from the content, 1 for a map without new features (every map of before,
byte for byte, and their cache keys unchanged), 2 for a map with clips in `art/w3d/` or an `ExtendModule` line in
its map.ini or solo.ini. The editor and the converter write that number (`MapAnimationFiles::addTo`, the
converter's last step); the checker refuses a map whose number is not its content's. A build reads 1 to
`Format::version` (3 now); a header above that is `unsupportedVersion`, and one whose `map_info` says another
number is `badValue`. The game's map list keeps such a map (`MapCache::newerEndMaps`) and shows it in grey as
"<folder> - needs a newer END" (Russian "нужна новая версия END"); OK does nothing for it, and it is never loaded
or offered to a lobby. Builds of before (0.1.5) cannot read this number: they leave a map with clips out of the
list ("not a map the game can read"), refuse it in `-testMap`, and a replay on it plays to its end with no world.
**The lobby** refuses another build: the build is `END-<commit, 12 digits>-<INI CRC>` (`EndLobbyBuild`, the same
string the online relay already keys its rooms with, so the relay never mixes builds). On a LAN the join request
carries it after EA's fields (`'ENDB'` and 32 characters, the message size unchanged) and the host denies a
joiner without the same build with EA's CRC mismatch answer, which a build of before shows as such; the host's
game options carry `EV=<build>` (builds of before skip the key), and a joiner refuses a host whose `EV` is
missing or another. Skirmish games and replays have no `EV`, so their options and CRCs are as before.

**Slot rules and map rules** (24/12/2026). A map may say which lobby slots it has and what each may be, and how it
is won; a map without them plays as always. `map_slots` has one row per slot (positions 0.. without gaps, at most 8,
the lobby shows exactly these): `controller` (`human`, `computer`, `map`: a computer player that the map's triggers
drive, without a skirmish brain, or `any`: open, closed, a human or a skirmish computer as always) and
`controller_locked`; `factions` (PlayerTemplate names separated by `;`, `""` the usual list) and `faction_hidden`;
`difficulty` (`easy`, `medium`, `hard` or `""`) and `difficulty_locked`; `start_positions` (`1;2`, `""` any, `none`);
`teams` (`1;2`, `""` any); `starting_objects` (`faction`, as always, or `none`). `map_rules` has `victory` = `engine`
(as always) or `triggers`. `end_map::SlotRulesChecker` refuses values outside these, lists out of order, a human slot
with a difficulty, no slot a human may take, two slots that must take the same start position, and every slot in one
team with the engine's victory; what needs the terrain (enough start positions) is the map list's to check. The two
tables are in the canonical stream (7.3) after `predefined_initials`, only in version 3 and above, so every map of
before keeps its bytes and identity. A map with either is format version 3 (first released in END 0.1.7). This
version of the library only stores and checks them; the map list, the lobbies and the game start read them in later
steps.

**Starting money and the general's powers** (28/12/2026). Format version 4 (also first released in END 0.1.7) adds
`starting_money` as the last column of `map_slots` (`""` the lobby's Starting Cash, else a number from 0 to
2147483647 without leading zeros) and the map rule `general_powers` = `on` (as always, no row) or `off`. The game
gives a slot's player its money instead of the lobby's after the players are made; with `off` no player gets a
general's point (not at rank 1, not by promotion, the player's template or a script) and the rank limit is 1, so
nobody, human or computer, buys a general's power, and the general's powers window offers nothing to buy. A map
with neither stays version 3 and keeps its bytes; the column is in the canonical stream only from version 4.

**Untrusted input.** A map file comes from other players over the network. The engine opens it
read-only from memory: the bytes are read through `TheFileSystem` (so it works for loose files
and `.big` archives alike) and handed to `sqlite3_deserialize`, never opened as a writable
path. The connection is hardened before the first query: `SQLITE_DBCONFIG_DEFENSIVE`,
`SQLITE_DBCONFIG_TRUSTED_SCHEMA` off, no extension loading, tight `sqlite3_limit`s. Then the
application id, the format version and the exact schema (tables and columns the version
defines) are checked; anything else is a format error (10.1). Only plain `SELECT`s of known
tables are run.

### 7.3 Identity: a canonical content digest, not the file bytes

**Choice** (the owner asked for a deterministic identity on every platform and for one of the
two ways to be picked and justified): the map's identity is a **digest of its canonical
content**, not a hash of the SQLite file's bytes.

The canonical content is a byte stream defined by the format, not by SQLite: the format
version; then each table in a fixed order; in each table the rows in primary-key order; each
value as a type tag, a length and its bytes (integers as little-endian `int64`, text as UTF-8,
blobs as they are). Two digests are computed from it in one pass:

- **`CRC`** (32 bits, the engine's existing `CRC` class, as `calcCRC` uses at
  `Core/GameEngine/Source/GameClient/MapUtil.cpp:84–106`) and **`size`** (the canonical length):
  what the lobby (`MC=` / `MS=` in the game options, `GameInfo.cpp:1004–1008`), the map cache
  and replay headers carry; the fields keep their width, so the protocol does not change.
- **`SHA-256`**: the key of the caches (7.6, 9.7) and the program hash in save games.

Why not the raw file bytes, now that every build has the same pinned SQLite (4.1)?
- With one pinned SQLite, the same writer and a canonical write (below), the bytes are in
  practice the same on every platform. But that is not something SQLite promises, and the
  bytes still carry more than the content:
  - the page layout depends on the insert and delete history; a file edited in place differs
    from one written fresh, and only the canonical write hides that;
  - the header stores the version number of the SQLite library that last wrote the file
    (bytes 96–99) and a file change counter (bytes 24–27), so a file opened and written again,
    or written after the pinned version is updated, has new bytes for the same content.
- A raw-file hash would therefore be enough only for files that are always written fresh by
  exactly one pinned SQLite, and **every SQLite update would change the identity of every map**
  (needless transfers, our own replays no longer finding their map by CRC). Converted EA maps
  are rebuilt on every machine, so they would be hit by each update.
- The content digest is defined by our format spec, so it is the same for the same content on
  every platform, independent of the SQLite version and of how the file was written, and it
  still covers everything in the file (every table is in it): the stale side-file gap is
  closed. **The digest stays**; the pinned SQLite makes the files reproducible as well, which
  helps diffing and caching but is not what the identity rests on.

The files are still written canonically, as hygiene (small, stable files; byte-identical in
practice on one platform): `page_size` fixed (4096), `journal_mode=DELETE`, no WAL, rows
inserted in primary-key order, then `VACUUM INTO` a new file that replaces the old one. The
identity never depends on it.

Cost: computing the digest reads the tables. The map cache does that once per file and keeps
the result (7.5).

### 7.4 Loading in the engine

`GameLogic::startNewGame` (`GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp:1230`,
the work in `tryStartNewGame`) loads a map in this order today (verified):

1. `loadMapINI(TheGlobalData->m_mapName)` (1476): for a map from a save game it takes the
   **pristine** map name (2681–2683), cuts the file name off to the folder (2690–2697), loads
   `map.ini` (2705–2710) and `solo.ini` (2715) with `INI::load(..., INI_LOAD_CREATE_OVERRIDES)`,
   `map.str` through `TheGameText->initMapStringFile` (2725–2728), and asks the display to
   preload by `AssetUsage.txt` (2731–2737).
2. `TheTerrainLogic->loadMap(m_mapName)` (1479) reads the `.map` chunks.
3. Sides and teams (1499–1668), `ThePlayerList->newGame()` (1675),
   `TheScriptEngine->newMap()` (1681), then objects and the rest.

The new path, for every map:

- **Open once, first.** At the top of the map load, before `loadMapINI`, a new `TheEndMap`
  subsystem gets the map as an `.endmap` in memory: the file's bytes for an `.endmap`, the
  converter's output for an EA map (7.6). It opens the database (7.2), keeps it open until the
  load is done and keeps the bytes for the game (the save game needs them, 7.8).
- **INI layer and strings from the file.** `loadMapINI` takes the `map_ini` rows and the
  `map_strings` table from `TheEndMap` instead of the folder files. `INI::load` reads a file
  by name today (`Core/GameEngine/Include/Common/INI.h:193`); it gets a load from a memory
  buffer (the engine has `RAMFile`, `Core/GameEngine/Include/Common/RAMFile.h:70`), with the
  map's name and the row name (`map.ini`) in its error messages. `GameTextManager` gets a map
  string load from rows next to `parseMapStringFile` (`Core/GameEngine/Source/GameClient/GameText.cpp:1326`).
  The asset usage preload reads its row.
- **Chunks from the file.** Every reader of the map's chunks opens a `CachedFileInputStream` on
  the map path: `TerrainLogic::loadMap` (`Core/GameEngine/Source/GameLogic/Map/TerrainLogic.cpp:1214`),
  `W3DTerrainLogic::loadMap` (`GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameLogic/W3DTerrainLogic.cpp:120`),
  `W3DTerrainVisual::load` (`Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DTerrainVisual.cpp:549`),
  the map cache's metadata read (`Core/GameEngine/Source/GameClient/MapUtil.cpp:220`) and
  `getMapPreviewImage` (`MapUtil.cpp:1130`, the MapPreview chunk at 1228).
  `CachedFileInputStream` already reads the whole file into a buffer; one change there (for the
  map being loaded, serve the `map_chunks` blob of `TheEndMap`) covers all of them, and the
  DataChunk parsers do not change.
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
- **Same simulation for EA maps.** A converted EA map gives the engine the same `.map` bytes,
  the same `map.ini` / `solo.ini` text in the same order and the same strings, so the game
  state, and the logic CRCs the replay CI compares, are the same as loading the folder today.
- The same code serves the base game: the map cache, file transfer and terrain readers are in
  `Core/` already; `loadMapINI` and `startNewGame` have their copies in `Generals/`.

### 7.5 Map list, cache and CRC

- `MapCache` lists maps by `*.map` (`MapUtil.cpp:526`); it lists `*.endmap` too. The metadata
  (players, start and supply positions, the name label) comes from the chunks blob through the
  same parsers.
- `MapMetaData::m_CRC` and `m_filesize` become the content digest and the canonical length
  (7.3) for every map, an EA map's from its conversion (7.6). Today `addMap` computes `m_CRC`
  with `calcCRC` over the `.map` (650) and reuses a cached entry when the `.map`'s size matches
  (594); the freshness check now covers every source file (the `.map` and its side files: size
  and time), so an edited `map.ini` makes a new entry.
- For EA maps the cache **also keeps the legacy identity**: `legacyCRC` / `legacySize` (2b, 7.12), the
  CRC and size of the `.map` alone exactly as computed today. It is used only to find the map of
  a replay or lobby that carries the legacy identity (7.8); it never decides that a player
  "has the map".
- `GameInfo::setMapCRC` / `setMapSize` (`Core/GameEngine/Source/GameNetwork/GameInfo.cpp:626–700`)
  mark a player as having the map when `m_CRC` and `m_filesize` match: unchanged code, now
  comparing content identities. A player with a stale `map.ini` no longer has "the same map".

### 7.6 EA maps: converted at game start

**(owner, 01/12)** An EA map (the `.map` plus its `map.ini`, `map.str`, `solo.ini`, `.tga`,
`assetusage.txt`, `readme.txt`) is converted into an `.endmap` in memory and loaded through
the same pipeline. Retail maps, the official campaigns (`Campaign.ini` and their mission
`.map`s) and existing user maps keep playing; they simply get an END identity.

- **The converter** is part of the EndMap library: `map_chunks` = the `.map` bytes, `map_ini`
  rows = the side INI files in the engine's load order (`map.ini`, then `solo.ini`),
  `map_strings` = `map.str` parsed by the same rules as `parseMapStringFile`, `map_files` = the
  preview, readme and asset usage files, `map_info` = format version, game, **converter
  version**. No triggers, no predefined initials. The editor's "Save as END map" (7.10) uses the
  same converter.
- **Deterministic by construction**: the output content is a function of the source files'
  bytes and the converter version only; no timestamps, no paths, no locale, no unordered
  containers, rows in primary-key order. Its identity is the content digest (7.3), so it is the
  same on every platform for the same converter version (and would stay so across a SQLite
  update). A
  Catch2 test converts fixture maps (made by `Editor/core/tests/test_map_writer.h`) on the
  three CI platforms and compares the digests with fixed values.
- **Different converter versions** put a different version into `map_info`, so their digests
  differ: such clients see a CRC mismatch and the normal transfer path sends the host's
  converted `.endmap` (7.7). No special case.
- **Cache**: converted maps are kept in the user cache dir (`<cache>/endmap/`, found by
  platform code in `Core/GameEngineDevice/` like the bytecode cache, 9.7), keyed by
  `SHA-256` of each source file's bytes (and which side files exist) plus the converter
  version; the entry holds the converted `.endmap` and its digests. A miss converts again
  (cheap: copies and one parse of `map.str`). Never shipped, never transferred as cache.
- EA scripts run on every map as today. Predefined variables exist on every map, because they
  are engine values (8.2); a converted EA map never references them, and the legacy oil income
  actions write the same values (8.4).

### 7.7 Map transfer: one file

Today the host announces the optional files in a bit mask and sends each before the `.map`
(verified):

| Step | Today | New |
|---|---|---|
| Probe | `GameInfo::setMap` (`GameInfo.cpp:524–618`) sets `m_mapMask` bits: 1 map, 2 `.tga` preview, 4 `map.ini` (564–572), 8 `map.str`, 16 `solo.ini`, 32 `assetusage.txt`, 64 `readme.txt`; the mask goes into the game options as `M=%2.2x` (1004, 1007), read back with `grabHexInt` (1237) | there are no side files any more: the mask is 1 |
| Send | `DoAnyMapTransfers` (`Core/GameEngine/Source/GameNetwork/FileTransfer.cpp:216–254`) sends each file whose bit is set, then the map | only one file goes: the `.endmap`; for an EA map the host's converted `.endmap` (from its cache). The receiver stores it as `Maps/<name>/<name>.endmap`. |
| Send: packing | `ConnectionManager::sendFile` (`Core/GameEngine/Source/GameNetwork/ConnectionManager.cpp:2306–2343`) sends the whole file as one file command, compressed only for `.tga` | compress `.endmap` too (SQLite pages compress well) |
| Receive: extension | `hasValidTransferFileExtension` (`ConnectionManager.cpp:58–87`: map, ini, str, wak, tga, txt) refuses others | add `endmap` |
| Receive: size and content | `TransferFileType` (89–99), `transferFileRules` (107–115: `.map` 5 MB, `.ini` 2 MB, `.str` 512 KB), `hasValidTransferFileContent` (130–) | `TransferFileType_EndMap`, a rule `{ ".endmap", 16 MB }` (proposed: the file also holds what the side files held), and a content check of the SQLite header magic `SQLite format 3\0`, the END application id and a known format version. After receiving, the client opens it (7.2) and checks that its digest equals the announced `MC` / `MS`; otherwise it is dropped. |

### 7.8 Save games and replays

- A save game embeds the pristine map file (`embedPristineMap`,
  `GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameStateMap.cpp:78`). It embeds
  the `.endmap` bytes of `TheEndMap`, a converted EA map included, so on load the INI layer,
  strings and triggers come from the embedded copy, not from the original folder
  (`loadMapINI`'s pristine-name rule, 2681–2683, is no longer needed for them). A save is
  self-contained.
- The trigger process is saved in a new snapshot block next to `CHUNK_ScriptEngine`
  (`GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameState.cpp:341`) with the
  `SHA-256` of the program it belongs to, checked on load as a guard. Predefined variable
  values are saved where they live (8.2).

**Replays (verified).** What a replay stores about the map and how playback uses it:

- The header (`RecorderClass`, `GeneralsMD/Code/GameEngine/Source/Common/Recorder.cpp`) holds
  the exe CRC and INI CRC (written at 600–601) and the game options string from
  `GameInfoToAsciiString` (618–650): `M=<mask><map path>;MC=<map CRC>;MS=<map size>;SD=<seed>;C=<CRC interval>;...`
  (`GameInfo.cpp:1004–1008`). The map path is the portable one (`maps/tournament desert`,
  `userdata/maps/<name>`).
- Playback does **not** compare the map CRC. `replayMatchesGameVersion` (`Recorder.cpp:1143–1154`)
  checks only version, exe CRC and INI CRC; `loadQueuedReplay` (1176–) refuses only when the map
  is not in the map cache; `playbackFile` (1216–) starts the game on `m_gameInfo.getMap()`. In
  `ParseAsciiStringToGameInfo` (`GameInfo.cpp:1169–1720`) `MC` and `MS` must be present, and
  their one use is a GeneralsX fallback (1667–1701): when the map path is not found in the
  cache, the map is looked up **by CRC and size**. `setMapCRC` / `setMapSize` (1716–1717) only
  set slot availability for a game in a lobby, not for a replay.
- **The CI depends on that fallback.** The vanilla test replay
  (`Tests/replays/macos/macos_2p_vanilla_map.rep`: `M=07maps/tournament desert;MC=15F63DEA;MS=144534`)
  is resolved by it on every run (`logs/replay-tests/macos_2p_vanilla_map.log`: "Replay map
  resolved via CRC fallback: CRC=0x15F63DEA size=144534 -> 'maps\tournament desert\tournament desert.map'").
  The two custom-map replays (`macos_2p_custom_map`, `macos_6p_custom_map`) are found by path.

So, to keep retail replays and the CI valid:
- the fallback matches a header's `MC` / `MS` against the END identity **or** the legacy
  identity (`legacyCRC` / `legacySize`, 7.5). Retail and older GeneralsX replays carry the
  legacy one and keep resolving exactly as today; replays we record carry the END identity;
- the simulation of a converted EA map is the same as today (7.4), so the logic CRC sequences
  of the three test replays stay the same on every platform: **no re-base**;
- a replay played against a map whose side files changed since recording is not caught by
  the legacy identity (as today); with the END identity in our own replays it is visible
  (the fallback finds no map with that identity when the path is unknown, and a known path
  can be compared and warned about).

### 7.9 Room for custom campaigns

**(owner)** Custom campaigns like the Heroes of Might and Magic III editor's will come: a
campaign is a file with maps and the transitions between them. Room kept, nothing designed:

- **(owner)** a campaign file is a second SQLite format, `.endcampaign`, holding its maps as
  `.endmap` blobs, unchanged, so each map keeps its identity (its digest) inside the campaign;
- transitions (which map follows on a win or a loss) and what carries over between maps (a
  later "campaign variable" kind next to predefined variables) are campaign data; the map
  format gets no campaign fields.

### 7.10 The editor and the two formats

- The editor still reads and writes EA maps byte for byte (`--roundtrip-maps` stays 150/150).
- A map with END-only content (triggers, predefined initial values) is saved as `.endmap`;
  "Save as END map" converts any map with the engine's converter (7.6): the `map_chunks` blob
  is the output of the editor's existing `.map` writer, `map_ini` and `map_strings` come from
  the map's `LayerFiles` (`Editor/core/src/layer_files.h`). Opening an `.endmap` reads them back
  into the same model.
- Play writes the test copy as `Maps/__EditorTest/__EditorTest.endmap` (done 01/12/2026, for every
  map: the same file Save as END map writes; an older `.map` test copy and its side files are
  removed).

### 7.11 What phase 2a settled (01/12/2026)

Phase 2 was split: **2a** (done) is the format library, the converter and the editor side;
**2b** is the engine (15). The library is `Core/Libraries/Source/EndMap/` (namespace `end_map`,
static library `end_map`, plain C++20, links only `end_sqlite3`; sqlite_orm is pinned once for
the editor and the library in `cmake/sqlite_orm.cmake`; the public headers in
`include/end_map/` carry no sqlite_orm).

**API** (one type per header):

| Type | Job |
|---|---|
| `MapContent` | the whole file as values: one member per table, rows in primary key order |
| `MapInfoRow`, `MapChunksRow`, `MapIniRow`, `MapStringRow`, `MapFileRow`, `TriggerCategoryRow`, `TriggerVariableRow`, `TriggerRow`, `PredefinedInitialRow` | the rows |
| `Format`, `Game`, `MapFileNames` | application id `0x454E444D` ("ENDM"), format version 1, page size 4096, `.endmap`; Zero Hour 1, Generals 2; the file names of `map_ini` / `map_files` |
| `ContentChecker` | the rules of a valid content (below), used by the writer and the reader |
| `EndMapWriter` | `write(MapContent)` → the file's bytes or a `WriteError`; `writeFile(MapContent, path)` (next to the target, then renamed over it) |
| `EndMapReader` | `read(bytes, ReadLimits)` → `MapContent` or a `ReadError` (`ReadErrorKind`: `fileTooLarge`, `badHeader`, `wrongApplicationId`, `unsupportedVersion`, `corrupt`, `schemaMismatch`, `valueTooLarge`, `badValue`) |
| `ContentDigester` | `digest(MapContent)` → `ContentDigest` {`crc`, `size`, `sha256`} |
| `EngineCrc`, `Sha256` | the engine's map CRC (`CRC::computeCRC` reimplemented, no engine dependency) and SHA-256 (written for the library) |
| `MapStringFile` | `parse(map.str bytes)` → rows by the engine's rules; `render(rows)` → a map.str that parses back to the same rows |
| `EaMapSources`, `EaMapConverter` | an EA map's bytes → `MapContent`; `EaMapConverter::version` = 1 |

**Schema, format version 1** (every column `NOT NULL`):

| Table | Columns (primary key first) |
|---|---|
| `map_info` | `id` INTEGER (1), `format_version` INTEGER, `game` INTEGER, `converter_version` INTEGER (0: not converted) |
| `map_chunks` | `id` INTEGER (1), `bytes` BLOB |
| `map_ini` | `position` INTEGER, `name` TEXT (`map.ini`, `solo.ini`, each at most once), `text` BLOB (bytes, so a zero byte survives) |
| `map_strings` | `position` INTEGER, `label` TEXT, `text` TEXT |
| `map_files` | `name` TEXT (`assetusage.txt`, `preview.tga`, `readme.txt`, or `art/w3d/<clip>.w3d`), `bytes` BLOB |
| `trigger_categories` | `position` INTEGER, `name` TEXT |
| `trigger_variables` | `position` INTEGER, `name` TEXT, `type` TEXT, `initial_value` TEXT |
| `triggers` | `position` INTEGER, `name` TEXT, `category` TEXT ("" none), `enabled` INTEGER (0/1), `initially_on` INTEGER (0/1), `text` TEXT |
| `predefined_initials` | `position` INTEGER, `variable` TEXT, `value` TEXT |

Positions are a load or display order, not dense; text columns are UTF-8 without a zero byte.
What exactly the trigger tables' text holds (one canonical text per trigger, comments) is phase
3's to settle with the editor's trigger store; format version 1 already has the tables.

**The canonical content stream** (7.3), never built in memory (`CanonicalStream` feeds the
digests piece by piece):

```
stream = integer(map_info.format_version)
         then for each table in the order map_info, map_chunks, map_ini, map_strings, map_files,
         trigger_categories, trigger_variables, triggers, predefined_initials:
           text(table name), integer(row count),
           then each row in primary key order (integers ascending, map_files names byte by byte),
           its columns in the order of the table above
value  = tag byte (1 integer, 2 text, 3 blob), length (uint32, little endian), the bytes:
         integer / flag: int64 little endian (length 8); text: its UTF-8 bytes; blob: as it is
```

`crc` is `EngineCrc` of the stream (the engine's `CRC` class, verified on the machine against the
legacy CRC of the retail Tournament Desert `.map`: `0x15F63DEA`, 144534 bytes, as the replay CI
logs it), `size` its length, `sha256` its SHA-256. Every table, every column, the lengths and the
tags are in it, so a value moved from one column to the next is another content.

**Canonical write**: a fresh in-memory database (`page_size` 4096 is the pinned build's
default), `application_id` and `user_version` set, the schema made by sqlite_orm, the rows
inserted in primary key order in one transaction, `VACUUM`, then the image taken with
`sqlite3_serialize`. The bytes in memory and on disk are the same, and the same for the same
content with the pinned SQLite (the tests check it). It replaces `VACUUM INTO` with the same
effect: no temporary file, and the engine needs the bytes in memory anyway.

**Hardened read** (7.2): header first (at most 64 MB, the magic, page size 4096, a whole number
of pages, rollback journal not WAL, application id, version); then an in-memory connection with
`SQLITE_DBCONFIG_DEFENSIVE` on, `TRUSTED_SCHEMA`, triggers and views off (extension loading is
compiled out), the bytes given read-only to `sqlite3_deserialize`, and lowered limits
(`SQLITE_LIMIT_LENGTH` 32 MB, `ATTACHED` 0, small SQL, column, expression, compound, function
argument, variable and trigger depth limits); then `PRAGMA quick_check`; the schema compared with
the one the writer makes (the objects' type, name, table and whether a table is virtual, and each
table's `table_xinfo`; not the SQL text, which depends on sqlite_orm's version); every column's
`typeof()`; then plain `SELECT`s in primary key order and `ContentChecker`. sqlite_orm has no
`sqlite3_deserialize`, `sqlite3_serialize` or `sqlite3_db_config`: those are the only C API calls
(`src/deserialized_database.h`, `src/end_map_writer.cpp`); limits, pragmas and every query go
through sqlite_orm. A text value is read up to its first zero byte (as every reader of the
content sees it). The tests feed it wrong headers, application ids and versions, another
program's database, an extra table, index or column, a missing table, values of the wrong type,
flags other than 0/1, two `map_info` rows, unknown file names, Latin-1 text, a row over the
limit, every truncation at a page boundary and a fixed-seed fuzz loop of 650 damaged files: each
is refused or read into a valid content, none crashes.

**map.str** (`MapStringFile`) follows `parseMapStringFile` and its helpers byte for byte: line
lengths (10240 for a label line, 10239 inside an entry; a longer line is read as two), whitespace
trimming, `//` comments, `END` in any case, the string up to the next unescaped quote over line
ends (whitespace and line ends become spaces, at most 10240 characters, the rest of the closing
line, the speech name, skipped), the escapes of `translateCopy`, `stripSpaces`, a second string of
an entry dropped, the same label twice kept twice, an entry cut off by the end of the file kept as
read. Each byte is one character U+0000..U+00FF, as `translateCopy` takes it (labels too), stored
as UTF-8; 2b turns them back into the engine's strings the same way. (7.13: a file with the UTF-8
byte order mark is UTF-8.) Where the engine's behaviour
is undefined or never ends, the converter stops cleanly: a string still open at the end of the
file ends there (the engine's `readToEndOfQuote` reads on forever) and a byte 0xFF (EOF to the
signed `Char`) ends the string at that byte (the engine leaves its buffer unterminated).
`TheLanguageFilter` is applied by the engine when it loads the rows, not by the converter.

**Converter**: `map_chunks` = the `.map` bytes as they are (a RefPack-compressed map too:
`CachedFileInputStream` unpacks it as today); `map_ini` = `map.ini` then `solo.ini`, positions
0.. over the files that exist; `map_strings` from `MapStringFile`; `map_files` the preview,
readme and asset usage that exist; `map_info` = version 1, the game, converter version 1. The
fixture digests (`Editor/core/tests/end_map_converter_tests.cpp`) are fixed values every CI
platform must compute.

**Editor**: `map.open` of an `.endmap` reads it with `EndMapReader` (a refused file sets the map
row to "error" with the reason); the chunks go to the same `parseMap`, `map.ini` and the strings
(rendered by `MapStringFile::render`) to the layer, `solo.ini`, readme and asset usage are kept
(`MapSideFiles`; for an EA map they are read from its folder) and written back. `map.save` with a
`.endmap` file and the new `map.save_as_end <name>` write through `EaMapConverter` and
`EndMapWriter`: `map_chunks` is exactly what the `.map` save writes, the preview is drawn again,
nothing is written next to the file. Opened and saved again, an END map is the same file byte for
byte. The user Maps folder lists `.endmap` files too; the macOS and WPF open and save panels
offer the type. Play still writes a `.map` test copy (the game reads END maps from 2b on; an
`.endmap` since 01/12/2026, 7.10). Since 02/12/2026 Save writes only END maps: `map.save` takes only an
`.endmap` name, `map.save_as` writes `<name>/<name>.endmap` (`map.save_as_end` folded into it), the save
panels offer only `.endmap`; the EA `.map` bytes live on as `map_chunks` (the byte-for-byte checks read
them there).

**Left for 2b** (the engine half of 15 row 2): `TheEndMap` in `GameLogic` (open once from
memory, `EndMapReader` on the bytes from `TheFileSystem`, the EA conversion at game start);
`INI::load` and `GameTextManager` loads from the rows (`MapStringRow` back to the engine's
strings, then `TheLanguageFilter`); `CachedFileInputStream` serving `map_chunks`; `MapCache`
listing `*.endmap` with the END and legacy identities and the freshness check over every source
file; the converter cache (`<cache>/endmap/`, keyed by the sources' SHA-256 and the converter
version; not in 2a because only the engine needs it); one-file transfer (`TransferFileType_EndMap`,
the size rule, header check, digest check after receiving); the replay map fallback on both
identities; the self-contained save game; Play writing `__EditorTest.endmap`; the same logic CRCs
and unchanged Cross-platform Replay Tests.

### 7.12 What phase 2b settled (01/12/2026)

**2b** is the engine half: every Zero Hour map, and every base game map, is loaded through END map
content. The engine code is in `Core/GameEngine` (shared by both games) and in the two copies of
`GameLogic.cpp` and `GameStateMap.cpp`; `end_map` is linked into the game (`Core/Libraries/CMakeLists.txt`
adds `Source/EndMap`, `corei_gameengine_public` links it).

| Engine type | Job |
|---|---|
| `EndMapSource` (`Common/EndMapSource.h`) | a map's `MapContent` from its path through `TheFileSystem` (loose files and `.big` archives): a file that starts with the SQLite header (`end_map::Format::sqliteHeaderMagic`) is read by `EndMapReader` whatever its extension; any other file is an EA `.map`, converted with its side files, found by the same names and separators the engine always used (`/map.ini`, `/solo.ini`, `\map.str`, `\AssetUsage.txt`, `\readme.txt`, `\<name>.tga`; no side files for a path shorter than four characters, as `loadMapINI` had it). Every file is read as bytes (binary), so the content and its identity are the same on every platform (the engine used to read `map.str` in text mode, which on Windows turned CRLF into LF; strings are UI only). |
| `EndMap`, `TheEndMap` (`Common/EndMap.h`) | the map of the game. `GameLogic::tryStartNewGame` opens it right before `loadMapINI` with `TheGlobalData->m_mapName`; a map in the save directory takes an EA map's side files from the pristine map (the rule that was in `loadMapINI`). It stays open until the next map or `GameLogic::reset`. A map that cannot be read leaves it closed: the load then fails like that of a missing map. `fileBytes()` is the END map file of the game: the file's own bytes, or for a converted map the content written by `EndMapWriter` (on demand). |
| `CachedFileInputStream` (`Common/CachedFileInputStream.h`, moved out of both `DataChunk.cpp` copies) | for the path `TheEndMap` has open: its `map_chunks` blob; any other END map file: its blob; anything else: the file as before; then the RefPack unpacking as before. Every DataChunk reader (terrain logic and visual, W3D terrain, map cache metadata, waypoints) is unchanged. |
| `INI::loadText` | the parse of `INI::load` on text in memory (`prepText`, shared `parsePrepared`); the source name in messages is `<map path>: map.ini`. |
| `GameTextInterface::initMapStrings` | the map's string table from the rows: labels back to their bytes, text to characters (each U+0000..U+00FF), `TheLanguageFilter` applied as `parseMapStringFile` does, 500 empty entries more than strings as `getStringCount` makes it, the same sorted lookup table. |
| `Display::doSmartAssetPurgeAndPreload(std::string_view)` | takes the asset usage list itself (the `assetusage.txt` row; empty: every asset freed, as for a missing file before). |

**`loadMapINI`** loads the `map_ini` rows in position order (`map.ini`, then `solo.ini`) with
`INI_LOAD_CREATE_OVERRIDES`, then the strings, then the asset usage purge. A `map.str` with no entries
now gives no table at all (before: 500 empty entries); nothing can look an empty label up.

**Map cache.** `MapMetaData::m_CRC` / `m_filesize` are the END identity (7.3) for every map;
`legacyCRC` / `legacySize` are the file's own CRC and size (what `MapCache.ini` has always held as
`fileCRC` / `fileSize`). Choice: the END identity is **not stored in `MapCache.ini`**. The format of
that file stays exactly as it was, because the user data folder is shared with older builds (an
unknown field is an INI error there), and because the official maps' identities come from EA's
shipped `MapCache.ini`, which cannot carry it. Instead `MapCache::findMap` computes the identity of
the map it returns when it is not known (read, convert, digest: a few milliseconds for one map) and
keeps it with the stamps (size and time) of the files it was made of: the map file and its side files
(`MapIdentitySources`). `updateCache` marks every identity to be checked again, and the first `findMap` after it
stamps the files again and computes the identity only when a stamp differs (this is the freshness check over every
source file). Shaky choice (31.12.2026, card 1195): before, `updateCache` forgot every identity, so a replay list with
a replay whose map is not found by name read, converted and digested every map (about 150) each time it opened:
2.3 s. A file rewritten with the same size within the same file time keeps its old identity until it changes again;
the alternatives are the bytes' hash of every source file at each update (the converter cache key, about a fifth of
the old cost) or the old forgetting. Every user of `m_CRC` gets its map through
`findMap` (lobbies, skirmish, `-testMap`, `GameInfo::setMapCRC` / `setMapSize`). The cache's own
freshness check (whether to read a map's metadata again) still compares the file's size, now
`legacySize`. `*.endmap` files are listed next to `*.map` (`Maps/<name>/<name>.endmap`); their metadata
comes from the chunks through the same parsers and their display name from their own strings.
`getMapPreviewImage` writes an END map's `preview.tga` row where it copies an EA map's `.tga`.

**Replays.** `MapCache::findMapByIdentity(crc, size)` replaces the loop of the GeneralsX fallback:
first the legacy identity of EA maps (no file is read; the CI's vanilla replay resolves here and
logs "resolved via CRC fallback" as before), then the END identity of every map (computed where
needed). The replays we record now carry the END identity in `MC=` / `MS=`.

**Game options and transfer.** The map path in the options names the map's folder (the receiver
appends `/<name>.map`), so a new bit of the map contents mask, `GameInfo::mapContentsEndMap` (0x80),
says the file is an `.endmap`. `GameInfo::setMap` sets the mask to `0x81` for an END map (no side
files are probed), so `DoAnyMapTransfers` sends only the file. `ConnectionManager` accepts the
`endmap` extension, `TransferFileType_EndMap` with a 16 MB limit, and checks the received bytes with
`EndMapReader` (a refused file is never written) and, when the file is the game's map, that its
content digest equals the announced `MC` / `MS`. Builds without the bit see a map they do not have.
**Not changed**: an EA map is still transferred as its `.map` and side files (the receiver converts
it and gets the same identity); sending the host's converted `.endmap` instead (7.7) needs the
converter cache and is left. The `.endmap` is sent uncompressed (`COMPRESS_TARGAS` only packs `.tga`).
**Tested 07/12/2026** (`scripts/qa/network/`, `docs/WORKDIR/support/LAN-GAMES.md`): headless LAN games of the Hormuz
`.endmap` between game instances; the joiners without the map receive the one file and every instance reads the same
identity. The first run found that a macOS or Linux host never saw a joiner finish the transfer
(`ConnectionManager::getFileTransferProgress` compared a lower case path with one in the user folder's case); fixed.

**Save games.** `GameStateMap::xfer` embeds `TheEndMap->fileBytes()` for every save (a first save and
a save of a game loaded from a save alike), so the save is self-contained: on load the extracted
file in the save directory is an END map file and the INI layer and strings come from it. Saves
written before embed a `.map`; they load as before (converted with the pristine map's side files).
**Untested**: no headless save and load exists yet.

**Not done in 2b**: the converter cache (`<cache>/endmap/`, 7.6: not needed, a conversion is a copy
and one parse of `map.str`; it becomes useful for sending the converted file); Play writing
`__EditorTest.endmap` (the editor still writes a `.map` test copy; the game reads both). Both done
since: the cache in 7.14, Play in 7.10.

**Checked** (macOS, release build): the three test replays pass with the same CRCs (155, 110 and
220 compares, the vanilla one resolved by the CRC fallback through the legacy identity, every map
loaded through `TheEndMap` and `INI::loadText`); `run-map-scripting-tests-macos.sh` 10 of 10 (its
`map.ini` ColorTint now comes from the row); `-headless -testMap` prints a new `TEST_MAP end_map`
line (file kind, rows, strings, files, END and legacy identities) and `TEST_MAP logic_crc`: on Tournament
Desert, Bitter Winter, MD_USA01, MD_GLA01 and MD_GLA03_END (map.ini and a non-empty map.str), on user
copies and on `.endmap` files made from them, the logic CRC after 900 frames is the same as master's,
and a map gives the same END identity from the `.big`, from a user folder and as an `.endmap` file.

### 7.13 map.str text as real UTF-8 (01/12/2026)

**(owner)** The `.endmap` stores real UTF-8 text, and moving there should be elegant; the owner
suggested the byte order mark: a `map.str` that starts with the UTF-8 BOM (EF BB BF) is UTF-8, any
other one is read the legacy way. Before 7.13 the converter stored each byte as the code point of the
same value (U+0000..U+00FF), so a UTF-8 file came out as mojibake.

**What the original engine does with bytes >= 0x80 (verified in this tree).**
- `parseMapStringFile` reads the file in text mode line by line into `Char` buffers (`char`, signed
  on every target), `readToEndOfQuote` collects the string, `translateCopy`
  (`Core/GameEngine/Source/GameClient/GameText.cpp`) turns it into `WideChar`s with
  `*outbuf++ = *inbuf & 0x00FF`. The `& 0xFF` undoes the sign extension of the promoted `char`: byte
  `0xE9` becomes U+00E9, never 0xFFE9. **Each byte is the Unicode character of the same number:
  ISO 8859-1 (Latin-1)**, not Windows-1252 and not the system code page: 0x80..0x9F become the C1
  control characters U+0080..U+009F (no glyph), not "€", "„" or "—".
- `WideChar` is `wchar_t` (`Dependencies/Precompiled/Precompiled/unichar.h`): 16 bits on Windows,
  32 on macOS, iOS and Linux. The font code takes 16 bits on every platform:
  `FontCharsClass::Get_Char_Data` (`Core/Libraries/Source/WWVegas/WW3D2/render2dsentence.cpp`)
  casts the character to `uint16` first (a GeneralsX fix for the 32-bit `wchar_t`) and draws it
  through GDI on Windows and FreeType elsewhere, with a fallback font for characters the main one
  lacks. So any character of the Basic Multilingual Plane can be shown (the game's own strings in
  `generals.csf` are UTF-16), a character above U+FFFF cannot.
- So a `map.str` in Latin-1 (German, French, Spanish, ...) showed correctly; one in Windows-1251
  (Russian) or UTF-8 showed Latin-1 mojibake (UTF-8 "При" as "Ð", a control, "Ñ", a control, "Ð¸"), and
  there was no way to show Cyrillic or CJK through `map.str` at all.
- A file with a BOM was already broken: `removeLeadingAndTrailing` trims with `iswspace` of signed
  bytes, so EF BB BF stays at the front of the first label, that label is never found (its
  string is lost), and every other string shows UTF-8 as mojibake.
- `0xFF` reads as EOF (`readChar` returns a signed `Char`), so a Latin-1 "ÿ" ended the string
  (7.11). Labels are bytes (`AsciiString`) compared without case; they are matched against the
  byte strings of the map's chunks (scripts, object names), which the engine and the END Editor
  treat as Latin-1 (`Editor/core/src/map_scripts.h`, `scriptTextToUtf8`).

**What wrote these files.** WorldBuilder never writes `map.str`; it only reads it through the same
`initMapStringFile` (`GeneralsMD/Code/Tools/WorldBuilder/src/WorldBuilderDoc.cpp`). Map makers
wrote it in a text editor. Windows Notepad saved "ANSI" (the system code page: 1252 in the West,
1251 in Russia, ...) by default and wrote a BOM when "UTF-8" was chosen; since Windows 10 1903 it
saves UTF-8 **without** a BOM by default and offers "UTF-8 with BOM" separately. Notepad++, VS Code and
others default to UTF-8 without a BOM. The 11 `map.str` files of the retail games (Zero Hour and
Generals `.big` archives, counted here, nothing copied) are pure ASCII: none has a BOM, a byte
>= 0x80 or a non-ASCII label.

**Is the BOM rule sound?** Yes:
- It never changes what a working legacy map shows. A file without a BOM is read exactly as
  before. A file with a BOM never worked (first string lost, the rest mojibake), so reading it as
  UTF-8 only repairs it.
- The BOM is the one encoding signature that is unambiguous: in the legacy reading it would be the
  three characters "ï»¿" at the start of a label, which nobody writes on purpose. The WHATWG
  encoding standard (what browsers do) lets a BOM override everything else; Python's `utf-8-sig`,
  .NET's `StreamReader` and Notepad all strip it and read UTF-8. Unicode calls the UTF-8 BOM
  "neither required nor recommended", but allowed as a signature, which is this use.
- It is deterministic and explicit: the result depends on three bytes, not on guessing.

**The alternative considered: "valid UTF-8 means UTF-8".** Many editors (Notepad, Notepad++, VS Code's `files.autoGuessEncoding`, `chardet`) read a BOM-less file as UTF-8 when all of
it is well formed UTF-8 and it has bytes >= 0x80, because real Latin-1 or Windows-125x text is almost
never valid UTF-8 ("für" is 66 FC 72; FC cannot start a sequence). It would also catch the files
modern editors write without a BOM. **Not adopted** (for now): it is a guess, so a legacy file
that happens to be valid UTF-8 (short strings; Windows-1251 "Р«" is D0 AB, a valid sequence) would
show differently from the original engine, which the converter promises not to do; and one
stray byte flips the whole file back. New maps do not need it: the END Editor saves `.endmap`
(UTF-8 by format) and gives an ASCII `map.str` the BOM when it puts other letters into it (below).
If BOM-less UTF-8 files turn up in practice, the heuristic can be added later as converter version 3.

**The rule (implemented).**
- **`.endmap` text is always UTF-8**, well formed, no zero byte (as 7.11 already checked).
- **The converter** (`MapStringFile::parse`, converter version **2**): a `map.str` that starts with
  EF BB BF is UTF-8; the BOM is dropped, the bytes are parsed by the same rules as before (lines,
  quotes, escapes, `END`, the line limits in bytes: UTF-8 is ASCII compatible, so every rule is the
  same; an escaped multi-byte letter stays whole), then decoded; what is not well formed becomes
  U+FFFD, one for each maximal ill-formed part (Unicode's recommended practice, as browsers do).
  Labels and strings alike. Any other file is legacy: each byte one character U+0000..U+00FF,
  exactly what the original engine displayed (C1 controls included). The version step changes every
  converted EA map's END identity once (the converter version is in `map_info`); the legacy identity
  and the logic are unchanged.
- **`MapStringFile::render`** (the editor opening an `.endmap`, the rows back to a `map.str`): a
  legacy file when every character is at most U+00FE (the original engine reads it the same), else
  UTF-8 with the BOM. `parse(render(rows)) == rows` in both cases.
- **The engine** (`GameTextManager::initMapStrings`): a text is decoded from UTF-8 to the
  `UnicodeString`; a character above U+FFFF becomes U+FFFD, because the font code takes 16 bits on
  every platform (a surrogate pair on Windows and a truncated character elsewhere would differ). A
  label goes back to its Latin-1 bytes (what the chunks' byte strings are matched against); a label
  character no byte holds becomes '?'. Strings are UI only: no logic CRC changes.
- **The editor** (`MapStrings`): a BOM is kept byte for byte and is not part of the first label; an
  ASCII-only `map.str` gets the BOM when the editor sets a string with other letters (so the game
  shows them), a file with Latin-1 bytes stays as it is and the layer's check still warns about
  non-Latin text in it.
- **The map list** (fixed 01/12/2026, after the first round left it): the display name of an EA map
  comes from `MapCache::addMap` (`MapUtil.cpp`), which loads the map's strings to look its name label
  up. It used the engine's own map.str parser, so a BOM file's label was not found, and it looked for
  the file at `<maps folder>\\<map path without .map>\\map.str`: the map path is already the whole
  path, so for a user map no map.str was found at all and a map's own name showed as
  `MISSING: '<label>'`. Now `GameTextManager::initMapStringFile` reads the file with
  `end_map::MapStringFile` (this rule; the engine's parser `parseMapStringFile` is gone, so WorldBuilder
  reads it the same way) and `addMap` finds it where the game does (`EndMapSource::sideFileFolder`, the
  folder `GameLogic::loadMapINI` cuts from the map path). An `.endmap`'s name comes from its rows.
  `-headless -testMap` prints `TEST_MAP map_name lookup='<label>' name='<the list's name>'` (UTF-8).
  Checked with a user map whose map.str has the BOM and a Cyrillic name: before
  `name='MISSING: 'Test' (2)'`, after `name='Тест BOM map (2)'`; the same file without a BOM and with a
  Latin-1 `é` (CRLF lines): `name='Café legacy (2)'`. The replays: 3 of 3, the same CRCs.
  Still EA's: an entry already in `MapCache.ini` with an unchanged size takes its name from the game's
  strings only (`TheGameText->fetch` without the map's strings), so a user map's own label is found
  when the cache entry is made, not from the cached entry.

### 7.14 The converter cache (01/12/2026)

7.6's cache, built:
- **Where**: `Platform::GetUserCacheDirectory()` (`Core/Libraries/Source/Platform/PlatformCacheDirectory.h`,
  the platform layer): `%LOCALAPPDATA%\GeneralsX\Cache` on Windows, `~/Library/Caches/GeneralsX` on
  macOS and iOS (HOME is the app's container there), `$XDG_CACHE_HOME/GeneralsX` or
  `~/.cache/GeneralsX` on Linux; the entries in `<cache>/endmap/`. The system may purge it and backups
  skip it. Both games share it (the key has the game).
- **Key** (`end_map::EaMapCacheKey`, in the library so every platform computes the same, a fixed value
  in the tests): SHA-256 of a tag, the converter version, the format version, the game, then for each
  source in a fixed order (`.map`, `map.ini`, `solo.ini`, `map.str`, preview, `readme.txt`,
  `assetusage.txt`) whether it exists and the SHA-256 of its bytes. A missing side file and an empty one
  are different keys.
- **Entry** (`EndMapCache`, `Core/GameEngine/Include/Common/EndMapCache.h`): `<key>.endmap`, the converted
  content written canonically by `EndMapWriter`, and `<key>.digest`, its content digest as text (`CRC`,
  size, SHA-256). Each is written next to its target and renamed over it, the map first and the digest
  last.
- **Use**: `EndMapSource` converts every EA map through it (the map of the game and `MapCache`'s
  identities). An entry is used only when `EndMapReader` reads it (the same hardened read as any map),
  `map_info` has the current converter version and the game, and the content's digest equals the stored
  one; anything else (a cut file, a changed byte, a stale digest, an old converter's file) is converted
  again and written anew, with one `[EndMapCache] ...` line on stderr. Without a cache directory, or when
  writing fails, the map is converted as before. The content is the same either way, so a hit costs a
  read and a digest instead of the conversion; what it adds is the converted map as a file.
- **Never shipped, never transferred as a cache**: nothing reads another machine's entries.
- **Checked** (macOS, headless, a throwaway HOME): the first `-testMap` on MD_GLA03_END writes one entry,
  the second uses it (the file is not touched); the entry cut to 100000 bytes is refused ("not a whole
  number of pages") and rebuilt, a byte changed inside the chunks blob reads but fails the digest and is
  rebuilt, a wrong `.digest` is rebuilt; the logic CRC is the same in every case.
- **Left: sending an EA map as the host's converted `.endmap`** (7.7). The entry is the file to send,
  but it is not a one-line change: the host would announce the map with `MapContentsMask::endMap` while
  it plays its own `.map` (clients then resolve `<folder>/<name>.endmap`, which has the same identity, so
  the simulation is the same), and `doFileTransfer` / `ConnectionManager::sendFile` send a file under its
  own path, so they need a source path (the entry) separate from the name the receiver stores
  (`Maps/<name>/<name>.endmap`). No LAN game can be played here to check it; it is the next step for the
  transfer.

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

**(owner, 01/12)** One value per object type, **the same for every player**: "Oil has one
price per barrel in the news — why a separate value for each player?"

So:
1. At map load, after the INI layer (a map may add its own types with an `AutoDepositUpdate`),
   the engine builds a **live deposit table**: one entry per object template that has an
   `AutoDepositUpdate`, in the thing factory's template order (logic state, the same on every
   client), each **copied from the INI `DepositAmount`**. A reskin or build variation shares
   the entry of the template it is equivalent to, as the legacy actions treat it today
   (`AutoDepositIncomeFilter` uses `ThingTemplate::isEquivalentTo`,
   `AutoDepositUpdate.cpp:335–348`; the QA map's reskin `HormuzOilDerrick` counts as a
   `TechOilDerrick`). (Built in phase 4, 9.9: a reskin keeps an entry of its own with its own INI
   amount, so no existing payout changes, and every write through a type writes the entries of all
   the types equivalent to it, so they move together.)
2. `AutoDepositUpdate::getIncome` reads the table entry of its object's type, whoever owns the
   object (then the upgrade boost is added as today, `getUpgradedSupplyBoost`, 229). The
   per-object `m_scriptIncomeAmount` / `m_scriptIncomePercent` go away;
   `AutoDepositUpdate::xfer` goes to version 4 without them (a version 3 save's two ints are
   read and dropped).
3. The table is **saved in the save game** (xfer, as template name and amount pairs, never name
   keys) and in the logic CRC under the END marker (9.8).
4. The predefined variable `DepositAmount[objectType]` is a reference to the table entry; the
   legacy actions `OIL_DERRICK_SET_INCOME` / `_PERCENT` write the same entries (8.4).

Behaviour that changes from today's legacy actions (added on 28/11, no shipped map uses them,
so changing them is free): a new value applies to every object of the type, including ones
built or spawned later (today only existing objects change), and a percent is of the INI
amount (8.4).

### 8.3 Keys, range, syntax

- `DepositAmount[object_type("TechOilDerrick")]`: a predefined variable can have keys (here an
  object type). User variables have no keys in version 1 (user arrays come later with their own
  syntax, 6.2); the checker knows each predefined variable's key types.
- Range: `DepositAmount` is `0..100000` (the limit the legacy action clamps to today,
  `ScriptActions.cpp:4135–4140`, chosen so that amount × percent / 100 fits an `Int`). Writing
  a value outside the range is a runtime error (10.3) from a trigger; a constant outside it is a
  compile error. The legacy actions keep clamping, as EA-style actions do.
- `object_type("")` ("every type with an AutoDepositUpdate") is not a key; the action
  `oil.set_income(object_type(""), amount)` writes every entry of the table.

### 8.4 The legacy oil income actions

Our six script actions of 28/11 (`Scripts.h:547–552`, `ScriptActions::doSetOilDerrickIncome`,
`ScriptActions.cpp:4125`):

| Action | With the live table |
|---|---|
| `OIL_DERRICK_SET_INCOME` | writes `DepositAmount` of the type (or of every type) |
| `OIL_DERRICK_SET_INCOME_PERCENT` | writes `INI amount × percent / 100` (percent of the default; today a percent and an amount set before compose) |
| `PLAYER_OIL_DERRICK_SET_INCOME`, `PLAYER_OIL_DERRICK_SET_INCOME_PERCENT` | no per-player value exists any more: **removed in the engine phase (recommended)** |
| `OIL_DERRICK_INCOME_DISPLAY` / `_HIDE` | unchanged (they read the income) |

What uses the two player actions (checked with grep over the repository): their enum entries
(`Scripts.h:549–550`), their templates (`ScriptEngine.cpp:5264–5289`) and dispatch
(`ScriptActions.cpp:7236–7241`); the editor's generated script templates
(`Editor/core/src/script_templates.inc:924–927`, regenerated by `end-editor-cli
--script-templates` and compared by a core test); and only one map: the QA test map's scripts
`scripts/qa/maps/oil-income-tint/scripts.json` (the `SetOil` script), checked by
`scripts/qa/maps/run-map-scripting-tests-macos.sh` (the `earned=6370` and `income=750` lines).
No shipped map uses them.

Recommendation: **remove them** rather than map them onto the global value (**done in phase 4**,
02/12/2026: `oil-income-tint` now expects 5470 earned and a display of 300). Kept, they would
say "a player's derricks" and change everyone's, which is worse than not having them. With the
removal, in the same change:
- the two enum entries go; `OIL_DERRICK_INCOME_DISPLAY` / `_HIDE` move down by two. That is
  safe: a map stores each action with its name key and the reader rematches by name
  (`Scripts.cpp:2443–2451`), and the QA map is generated at test time anyway;
- `oil-income-tint/scripts.json` drops the two player actions and the test's expected numbers
  are worked out again for the new rules (one price per type, a percent of the INI amount);
- the editor's script templates are regenerated.

**Bridge to EA counters and flags (later).** **(owner)** wanted, not for Hormuz: ScriptEngine's
counters and flags (`m_counters`, `m_flags`) exposed as predefined variables that reference
ScriptEngine's values (`LegacyCounter["name"]`, `LegacyFlag["name"]`), so a map can migrate
step by step. Not in the first phases.

### 8.5 Initial values

A map can give a predefined variable a start value: the `initial` line of the text form, stored
in `predefined_initials` (7.2), applied at link time after the table is built from INI.
`initial DepositAmount[object_type("TechOilDerrick")] = 150`. Only entries that differ from the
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

**The END trigger pass (map.init, time.every) runs inside `ScriptEngine::update`, right after the
per-side loop (after line 5661) and before `updateTeamStates()` (5665). Engine events (the object
events, 9.10) are not part of the pass: their triggers run at the moment the engine raises them
(below).**

- Same gates as EA scripts: nothing runs while the end-game timer counts down or under the
  debug time freeze (5613, 5622).
- Triggers see this frame's team entered/exited flags and UI interactions before they are
  cleared, and the results of this frame's EA scripts. If both systems write the same value
  (a deposit amount), the END trigger's write is the later one in that frame. The order is
  fixed: EA scripts → END triggers → team states → sequential scripts.
- Their effects are in this frame's logic CRC (computed at 4079, after the script engine).
- **Engine events run their triggers when they are raised** (settled 02/12/2026, as in WC3: a
  trigger runs when its event fires, and the event responses are the live objects).
  `object.did_die` (until 02/12/2026 `unit.dies`; 9.10 has the other object events) is raised by
  `Object::onDie` as its first statement, before the booby trap, the die modules
  (which may destroy the object: `DestroyDie` calls `GameLogic::destroyObject`, which runs the
  modules' `onDelete` and takes the object out of its container and the partition manager), the
  radar, the partition cell maintenance and the team's death notice. There the object is whole:
  its position, owner, team, container and modules are as they were when it died, so
  `area.contains(area("Strait"), event.object())` and `object.is_structure(event.object())` see it. The
  triggers that are on and listen to the event run at once, conditions and actions, in file order,
  inside whatever logic killed the object (a weapon in an object update, an EA script action). This
  is deterministic: `onDie` is only reached from game logic (`ActiveBody::attemptDamage` and
  `InactiveBody`, both under `GameLogic::update`), which every client runs in the same order on the
  same state; the trigger runs read and write logic state only. The first phase 4 build queued the
  event and handled it in the next frame's pass instead: by then the object could already be gone.
- **Nesting** (an action that raises an engine event; later, one that kills an object): the event's
  triggers run inside that action, before the rest of the run. At most `maximumNestedRuns` (8)
  runs are in progress at once (`RunNesting`, counted by the virtual machine: the start values,
  pass runs and event runs alike); an event raised inside 8 runs runs no trigger, and the
  innermost run, the one whose action raised it, fails with the runtime error `event_depth` when
  that action returns (10.3). The runs around it go on. Each run has its own instruction budget.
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
| Fixed point (later, when a map needs fractions) | type `fixed`, Q16.16 in `int32`; multiply and divide in `int64`, rounded to the nearest, ties to even (like C's `double`); the same trap and wrap rules. |
| Values read from the engine that are `Real` (a distance, health) | converted by one fixed rule (scale, then truncate toward zero) inside the function implementation. The logic floats themselves are already identical across platforms (that is what the replay CI checks, under `ScopedFPUGuard`, `GameLogic.cpp:3997`); the VM never computes in float. |
| Evaluation order | arguments left to right, then the call; a condition list stops at the first false one. |

### 9.3 Iteration and randomness

- Functions that walk objects (counts in an area, later "for each object") walk in object ID
  order (or `TheGameLogic`'s object list order, which is logic state); never a hash map's
  order or pointer order.
- A random function uses the logic random generator only (`GameLogicRandomValue`), never the
  client one.

### 9.4 No client-only state in logic

- No "local player", camera, selection, screen, options, language or real time function.
- Text is only an argument of display actions (a message, a label); it is never compared or
  computed with in logic. A display action reads logic state and changes only the client (like
  `OIL_DERRICK_INCOME_DISPLAY`, kept in `InGameUI`'s xfer, or a radar event, 13.2, kept in `Radar`'s).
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
  booleans are 0/1, a player a player index, an object its `ObjectID`, an object type / area / text an
  index into the link table. No tagged values, no heap, nothing to collect or free. An object
  that died is an ID that no longer resolves; functions treat it as "no object".
- One `Program` per map: ops, constant pool (names, texts), per trigger the entry of its
  conditions and of its actions, per event kind the list of triggers listening to it, and per
  op the source position (trigger, line path, span) for error messages.
- A pass: map.init (once), then the periodic events due; an engine event when it is raised. For
  each event, the triggers that are on and listen to it, in file order: run the conditions, and
  if true the actions.

### 9.7 Bytecode cache

Compiling a map's triggers is expected to take well under a millisecond; the cache is the
last thing to build, and only if measuring shows it is worth it. (Measured in phase 4, 9.9: it is
not; not built.)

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
deposit table are added under their own marker **only when the map has END
triggers**, so desyncs in trigger state are seen at once, and the CRC of every other map (all
current test replays) is unchanged: no re-base.

### 9.9 What phase 4 settled (02/12/2026)

Phase 4 is built: the compiler and the virtual machine in `Core/Libraries/Source/EndTriggers/`, the engine
glue in Zero Hour (`GeneralsMD/Code/GameEngine/.../GameLogic/EndTriggers`, `EndTriggerFunctions`,
`EndTriggerMapNames`, `LiveDepositTable`). What the build had to settle, and where it differs from the
sketches above:

- **Instructions are typed structs, not an opcode with loose operands** (9.6 sketched `enum class OpCode` +
  `struct Op { p1, p2, p3 }`). `AGENTS.md` asks for a closed set of alternatives as a `std::variant` of
  typed structs, so `etg::Instruction` holds `Operation = std::variant<LoadInteger, LoadLink, LoadVariable,
  StoreVariable, LoadPredefinedVariable, StorePredefinedVariable, LoadEventResponse, ApplyBinaryOperator,
  ApplyUnaryOperator, Jump, JumpIfFalse, JumpIfTrue, CallFunction, Halt>` (one header each) and the index
  of its `InstructionSource` (trigger, line path, span in the trigger's own text, the canonical text of the
  expression). The program is still one flat vector with register and jump indices, VDBE style. There is
  no `copy`: every expression is compiled into the register it is used in (a stack discipline: an
  expression compiled into register r uses r and above; a statement starts at 0).
- **What the library computes itself** (`Builtin` grew): `min`, `max`, `clamp` (one implementation in
  `Arithmetic` for the checker and the VM), `map.init` and `time.every` (scheduled by the VM),
  `event.object()` / `event.killer()` (`LoadEventResponse`), `trigger("X")` (the trigger's index),
  `label("X")` (a text constant marked as a label) and `trigger.enable` (the process). Everything else is
  `EngineFunctions` (`link`, `call`, `readPredefinedVariable`, `writePredefinedVariable`), which the engine
  implements and the tests mock.
- **Linking**: a call is linked once per load (a `LinkRequest`, resolved by `Linker` into `Links`) when its
  arguments are all constants and the function is `constant` (`start_player`, `player`, `object_type`) or a
  lookup whose parameters are all constant (`area`). A text value is the index of a `TextConstant` (plain
  or label). Engine values: an area is its 1-based index among the linked areas (0 none), an object type
  its 1-based index among the linked types (0 every type, -1 no such type), a player its player index (-1
  none), an object its object ID. Names are found by walking the polygon trigger and thing template lists,
  never through `NAMEKEY`, so a map load makes no name key.
- **Where the load runs it**: compile right after `TerrainLogic::loadMap` (not right after the INI layer:
  the checker needs the map's areas, which the chunks bring); link and start (the start values: the
  variables' initial values and the `initial` lines, which write the live deposit table) right after
  `ScriptEngine::newMap`. A map without trigger rows has no END triggers at all.
- **The pass**: map.init triggers once in the first pass; then the periodic events due in this frame,
  `frame % periodFrames == 0` and frame > 0 (no per-trigger timer state: a period counts from the start of
  the game, on or off). Within an event, triggers in file order. A disabled trigger keeps its index but has
  no events and no code.
- **Engine events run when raised** (9.1, settled 02/12/2026 after the first build): `Object::onDie` calls
  `EndTriggers::raiseUnitDies` (now `raiseObjectDidDie`, 9.10) as its first statement, which calls `VirtualMachine::raiseEvent` and reports
  that event's failures. The first build queued the event in the process (with its responses, saved and in
  the CRC) and handled it in the next frame's pass, where a dead object was often gone already; the queue, its
  part of the save block and of the logic CRC are removed. `virtualMachineVersion` is 2 (the rules changed,
  so the program's hash changed too), `CHUNK_EndTriggers` is version 2, and a version 1 save (only dev builds
  wrote it) is refused at its load with `[EndTriggers] ERROR the save game is from a build that queued engine
  events ...` instead of being converted. Nesting: at most 8 runs in progress, a deeper event runs nothing
  and fails the run that raised it with `event_depth` (`RunNesting`, 9.1). An event raised before the
  process is started (`link()`) is ignored; none is: no object dies during the map load.
- **Runtime errors**: `RuntimeErrorKind` overflow, division_by_zero, out_of_range (a predefined variable
  written, or an argument given, outside its range: the function table's parameter ranges are checked at
  run time too), no_such_entry (`DepositAmount` of a type without an `AutoDepositUpdate`),
  instruction_budget (100000 instructions a run), event_depth (an action raised an engine event inside 8
  nested runs, 9.1). The failed mark keeps the first error (frame,
  instruction, two operands). Reported once per trigger and kind on stderr, the game's output, which the
  editor writes to `play.log`:
  `TRIGGER_ERROR frame=300 trigger="Overflows" path=actions/0 line=7 column=15 length=10 kind=overflow
  message="Trigger \"Overflows\" failed: integer overflow in actions/0 (Big + 1000: 2147483000 + 1000)"`
  (texts quoted with the text form's escapes; line and column in the trigger's own text, its map file
  row); in a `-testMap` game (the editor's test play) also a red line on screen. Phase 3 left the editor's
  reading of these lines open; the format is fixed, and the editor reads it since 02/12/2026 (10.4). The
  fields are `name=value` separated by spaces, every one of these once; a reader skips a field it does
  not know, so a later game may add one without breaking an older editor.
- **Format and type errors at load**: `[EndTriggers] ERROR Error in map '<map>', trigger "<name>" (triggers
  row <n>): <line>:<column>: <message>` for a row that does not read, `... trigger "<name>" <line>:<column>:
  <message>` for a checker error, then an `INIException` with that text: the game ends like for a
  malformed `map.ini` (`RELEASE_CRASH`, exit 1; a `-headless` game too).
- **The live deposit table** (8.2): one entry per template with an `AutoDepositUpdate`, each with its own
  INI amount (a reskin gets an entry of its own, a copy of its own INI value, so no existing payout
  changes). An object reads the entry of its own type, else of the first type it is equivalent to; a
  write through a type (`DepositAmount[...]`, `oil.set_income`, the legacy actions) writes every entry of
  a type equivalent to it, so a reskin and its parent always move together. Saved as
  `CHUNK_LiveDepositTable` (template names and amounts).
- **Logic CRC and save games** (9.8, 7.8): `MARKER:EndTriggers` with the process and the live deposit table,
  only when the map has END triggers. `CHUNK_EndTriggers`: whether the map has triggers, the program's
  SHA-256 (`ProgramWriter::hash` over its fixed byte layout; a mismatch refuses the load) and the process.
  A save and load does not keep the logic CRC on any map, EA maps without END triggers included
  (checked on the stock Tournament Desert: other CRC right after the load), so the test compares the
  trigger state instead.
- **The base game** runs no END triggers yet: a map with trigger rows is refused at its load (11.2 stays
  the goal).
- **Bytecode cache (9.7): not built**, by 9.7's own condition. Measured (macOS, release, this library):
  a set of 4 triggers of 20 lines parses in 0.13 ms, checks in 0.05 ms and compiles in 0.1 ms; 200 such
  triggers (40000 instructions, far beyond Hormuz) 2.9, 0.4 and 3.7 ms. A cache would still have to hash
  the rows for its key, read and verify its file and, because the checker's names come from the game data
  and the map, check the set anyway; it would cost about what it saves. To be built only if a map ever
  shows a measurable load time here.
- **Found and fixed**: with the queued event, `area.contains(area, event.object())` of an object already
  removed by the next pass answered false, so "an object dies inside the strait" could not work. Since the
  events run when raised, the dying object is still whole: the headless test counts a ranger, a barracks
  and the 12 debris objects the barracks throws (they die about 1.5 s later) inside `InnerPerimeter1` of
  Tournament Desert, the barracks alone through `object.is_structure`, and nothing for `CombatZone`
  (`run-end-trigger-tests-macos.sh`). Note for map authors: `unit.dies` (now `object.did_die`) fires for
  every object that dies, debris included, so a scoring trigger checks the object's KindOf too (9.10).
- **Left open**: END triggers in the base game. (The editor reading the `TRIGGER_ERROR` lines from
  `play.log` is done: 10.4.)

### 9.10 The object events in the engine's terms (02/12/2026)

**(owner)** Death events mirror the engine's own taxonomy and are named will.../did... (Apple style:
the name says whether the state has already changed; no "on", no plain past). The engine has no Unit
class: what dies and what leaves the world is an `Object`, debris included. So:

| Event | Raised in | The object then | Gives |
|---|---|---|---|
| `object.did_die()` (was `unit.dies`, the same function index 2) | `Object::onDie`, first statement | already counted dead (`ActiveBody::internalChangeHealth` / `InactiveBody` made it effectively dead) and, when it has a killer, the kill already scored (`Object::scoreTheKill` ran just before); still whole and on the map; its die modules run after the triggers | `event.object()`, `event.killer()`, `event.death_type()`, `event.kill_scored()` |
| `object.will_destroy()` | `GameLogic::destroyObject`, after its "already destroyed" return, before the destroy modules | complete, not DESTROYED | `event.object()` |
| `object.did_destroy()` | `GameLogic::destroyObject`, last statement | `OBJECT_STATUS_DESTROYED` set, destroy modules and `Object::onDestroy` ran (out of its container), deleted at the end of the frame (`processDestroyList`) | `event.object()` |

- **No `will_die`.** There is no moment in the engine where an object is alive and certain to die
  (`onDie` is reached once the health is already 0, or from `kill()`); none is invented.
- **Naming (owner, 02/12/2026).** An event is named will... or did... after the engine's state at the
  moment it is raised (`will_destroy`: not destroyed yet; `did_die`: already dead), never "on...". Its
  responses use the engine's words: what the event is about is an `Object` (the value type `object`,
  `event.object()`; a type of object is `object_type("X")`, a ThingTemplate), never "unit", which the
  engine does not have (Thing → Object / Drawable; infantry, vehicle, structure are KindOf flags). Until
  02/12/2026 these were `unit`, `event.unit()`, `unit_type` and `unit.is_structure`; they were renamed
  with no alias, as nothing was published. The rename changed no instruction, function index or VM rule,
  so `virtualMachineVersion` (3) and the format version (1) stay; a program's bytes change only through
  the source texts it holds.
- **A possible future event, not implemented: "someone kills someone".** It would be raised where the
  engine credits a kill, `Object::scoreTheKill(const Object* victim)` (called on the killer), and named
  after that moment, for example `object.did_score_kill`; it would give `event.killer()` and
  `event.victim()`, the engine's two words for the two sides, not `event.object()`. `object.did_die`
  keeps `event.object()` (the dead object) and `event.killer()`.
- **A destroyed object (`object.did_destroy`)**: `GameLogic::findObjectByID` still finds it until the
  end of the frame, with its id, type, position and owner as they were, so the trigger functions read
  it (`area.contains`, `object.is_kind_of`, `object.test_status`: DESTROYED is set). Nothing acts on
  it: the engine itself does nothing more to a DESTROYED object (`destroyObject` returns at once for
  one; the AI was stopped; the modules were told `onDelete`). The rule for actions on objects (none
  exists yet): one that would change an object does nothing to a DESTROYED one. And if a
  `will_destroy` trigger's action ever destroys its object, `destroyObject` stops after the raise, as
  for any destroyed object.
- **Conditions in the engine's terms**: `object.is_kind_of(event.object(), kind_of("STRUCTURE"))`
  (`Object::isKindOf`), `object.test_status(event.object(), object_status("DESTROYED"))` (`Object::testStatus`),
  `event.death_type() == death_type("CRUSHED")` (the damage's `m_deathType`), `event.kill_scored()`.
  `kind_of`, `object_status` and `death_type` are value types of their own (the language is typed; a
  KindOf is not an integer or a text), made by a constant call with the engine's name, linked once per
  load to the engine's enumerator (`KindOfType`, `ObjectStatusTypes`, `DeathType`): at run time the VM
  holds the enumerator, never a string. The names are exactly the engine's (`KindOfMaskType::s_bitNameList`,
  `ObjectStatusMaskType::s_bitNameList`, `TheDeathNames`); the library keeps a copy
  (`kind_of_names.h`, `object_status_names.h`, `death_type_names.h`) so the editor's checker knows them
  without the engine; the game `static_assert`s the sizes and compares every name at a map load with
  triggers (a difference refuses the map; `TEST_MAP end_triggers_engine_names ... different=-`). They are
  not variable types in format version 1.
- **`event.kill_scored()`** is what the engine decided, captured where it decided it, not worked out
  again: `ScoreKeeper::addObjectDestroyed` returns whether it counted the victim (scoring on, a STRUCTURE
  with SCORE or SCORE_DESTROY, or INFANTRY / VEHICLE with SCORE or SCORE_DESTROY, not UNDER_CONSTRUCTION),
  and `Object::scoreTheKill` (after its own filters: a playable side, not IGNORED_IN_GUI, ENEMIES, another
  player) tells `EndTriggers::noteScoredKill(victim)`. Every caller of `scoreTheKill` kills or destroys the
  victim right after; the next `object.did_die` takes the note (true when it is that victim in that frame)
  and clears it, whoever dies. The note is not saved and not in the CRC: a note left from an earlier frame
  is never taken, and a loaded game has none, which answers the same.
- **When no object event runs**: before `link()`, after `EndTriggers::reset()`, and while a save game
  loads (`TheGameState->isInLoadGame()`). Checked callers: `destroyObject` is called only from game logic
  (object modules, AI, scripts, the command list in `GameLogic::update`, `TerrainLogic` bridges); the
  teardown paths are `GameLogic::reset` (it resets the triggers first, then `destroyAllObjectsImmediate`),
  the engine's shutdown (`GameEngine::~GameEngine` calls `reset()` before deleting the subsystems, so
  `~GameLogic`'s own `destroyAllObjectsImmediate` finds the triggers reset; the end of a match and leaving
  an editor test play go through it) and the load of a save game (`GameLogic::prepareLogicForObjectLoad`
  destroys the map's bridges, towers and walls to load them from the save: inside `GameState::loadGame`).
- **Nesting**: die modules that call `destroyObject` (`DestroyDie`, slow death, `SpawnBehavior`) run after
  the `did_die` raise has returned, so `will_destroy`/`did_destroy` there are not nested in a run; destroy
  modules that destroy other objects (contained ones) raise their events between the outer
  `will_destroy` and `did_destroy`, also outside any run. Runs nest only when a trigger action raises an
  event (none of today's actions destroys or kills); then the limit of 8 runs and `event_depth` apply as
  for every engine event (9.1).
- **Debris and the dynamic LOD.** `CreateDebris` in an ObjectCreationList makes real logic Objects (the
  template `GenericDebris`, `TheThingFactory->newObject`, an `ObjectID` each; `ObjectCreationList.cpp`
  `GenericObjectCreationNugget::reallyCreate`), and they die and are destroyed like any object, so the
  object events fire for them (the test: the barracks' 12 debris). The generic debris is skipped when
  `TheGameLODManager->isDebrisSkipped()` (`ObjectCreationList.cpp:1355`), which is
  `(++m_numDebrisGenerations & m_dynamicDebrisSkipMask) != m_dynamicDebrisSkipMask` (`GameLOD.h:236`),
  the mask of the dynamic LOD level that each client picks from its own frame rate (`W3DDisplay::draw`,
  `findDynamicLODLevel(m_averageFPS)`). The game's `GameLOD.ini` sets `DebrisSkipMask=0` (and
  `SlowDeathScale=1.0`, which also shortens slow deaths in logic, `SlowDeathBehavior.cpp:234`, `:385`) at
  every `DynamicGameLOD` level, with EA's own comment that the other values were commented out to prevent
  desyncs; with a 0 mask `isDebrisSkipped()` is always false, so every client makes the same debris and a
  trigger on debris deaths is in sync. The risk is real only with another `GameLOD.ini` (a mod, a loose
  file): it is loaded without the INI CRC (`GameLODManager::init`, `loadFileDirectory(..., nullptr)`), and
  then the engine itself already desyncs (a skipped debris object shifts every later `ObjectID`), triggers
  or not. The END mod's data must keep `DebrisSkipMask=0` and `SlowDeathScale=1.0`. Nothing in the LOD is
  changed; the "?" of `object.did_die` says it for map authors.
- **Save and load**: `virtualMachineVersion` is 3 (`LoadEventResponse` loads two more responses; new
  value types); the program's hash covers it, so a save of a map with END triggers from a version 2 build
  is refused by the hash guard, now with an `[EndTriggers] ERROR the save game's END trigger program ...`
  line. `CHUNK_EndTriggers` stays version 2: its layout (the process) did not change, and a save of a map
  without END triggers loads as before.
- **What the game showed** (`run-end-trigger-tests-macos.sh`, Tournament Desert, 81 s; a `-headless`
  game prints every object event as `TEST_MAP object_event event=... frame=... id=... type=...`): 14
  `object.did_die` (the ranger, the barracks, 12 of its `GenericDebris`), 42 `object.will_destroy` and
  `object.did_destroy`, each pair in one frame: the skirmish AI's command center at frame 0 (the AI takes
  its pre-placed one away, `AISkirmishPlayer`, without a death), the ranger after its slow death, the
  barracks at once in its death's frame, and 39 `GenericDebris`, 27 of them destroyed in their first frame
  without ever dying. So "objects destroyed" and "objects that died" are different sets, as in the engine.
  After a save and load the same events happen (none while the save loads), the debris in other frames.
- **Left open**: an in-game check of `event.kill_scored()` true. The test map could not get a scored kill
  from scripts: objects created for the AI player's team at a start position were not attacked or killed
  (not investigated further); the unit tests cover the response, and the capture is the engine's own
  decision (`addObjectDestroyed`'s result).
- **The "?" help** of every engine term is in the function table (`FunctionEntry::help`, and
  `valueTypeHelp` for the three types), 12.6.

### 9.11 The run order (settled 03/12/2026)

Checked in the compiler and the virtual machine (`CompilePass::compile`, `VirtualMachine::runListening`):

- **One list for the whole map.** A trigger's index is its place among the set's triggers, which is the
  order of the map file's `triggers` rows (`position`), which is the order the text prints them. The
  categories are folders for the editor only: neither the compiler nor the VM reads a trigger's category.
- **Within one event, in that order.** `runListening` walks the triggers from index 0 to the last and, for
  each, its events in their order; every one that is on and listens runs its conditions and, when they
  hold, its actions to the end before the next trigger starts. A trigger listening twice to what is due
  (two `time.every` that both divide this frame) runs twice.
- **Within a frame's pass**: the Map initialization triggers first (once, in the first pass), then the
  periodic ones due in this frame (`frame % periodFrames == 0`, frame > 0), each group in run order. An
  engine event (`object.did_die`, 9.10) runs its listeners in run order at the moment it is raised, nested
  inside whatever logic raised it (9.1).
- **What it means for a map author**: two triggers due at the same moment see each other's writes in run
  order. Hormuz's "Calm" (every 10 s, lowers `TensionPoints`) written before "Oil price" (every 5 s, reads
  `TensionPoints` into `TensionLevel` and the price) makes the price at 10 s, 20 s... follow the lowered
  tension; the other order prices with the tension from before the calm.
- **The editor** (until 03/12/2026 it kept each category's triggers together: `triggers.add` put a new
  trigger after its category's last one, so a written order across categories could not be reproduced):
  a new trigger runs last; `triggers.run_order <name> <position>` moves it in the run order (0 first),
  past triggers of other categories, its category unchanged; `triggers.move` (the tree, a category
  change) puts it among its category's triggers and so changes the run order too; `triggers.set_all_text
  <etg text>` replaces the whole set and keeps the written order; the text form, the `.endmap` rows and
  `GET /map/triggers.etg` keep it. Both clients show each trigger's number in the tree and "Run order: n of
  m" with Earlier / Later and a "?" in the trigger's detail; the agent server's `/map/triggers` has
  `run_order`.

### 9.12 Saves outlive a new compiler (settled 08/12/2026)

The owner's playtest of 08/12/2026: a save of "Straight to Hormuz" made by a build of virtual machine version 3
did not load in a build of version 4 (`object.did_take_damage`): the program's hash covers the version, and
the hash guard refused it. The trigger set itself was the save's own: a save embeds its map (7.8) and the load
compiles the trigger rows of that copy, never the map on disk. Only the program differed.

- **`CHUNK_EndTriggers` version 3**: the process keyed by names (`etg::SavedProcess`): the hash of the program
  that ran it, each variable by name and type with its value (a variable is an integer, a boolean or a player:
  no value is a place of the program), each trigger's on/off and failed mark by the
  trigger's name (the mark with its line path as well as its instruction), and whether `map.init` ran. Texts
  have any length (a byte count, then the bytes). The logic CRC keeps the process by place, as before: the
  CRC of every replay is unchanged.
- **The load** (`etg::ProcessMapper::restore`): into the program this build compiled from the save's trigger
  set. When the hash is the save's, everything is as saved. When it is not (another compiler or virtual
  machine), the state is restored by name, a failed mark at the instruction of the same trigger and line path
  (else the trigger's first), and the log says `[EndTriggers] the save game's END trigger program ... was
  compiled by another build ...`. `time.every` keeps no counter (it fires on frames that are multiples of
  its period), so there is nothing else to carry.
- **Version 2 saves** (by place, every build before this one) are named by the places of the program compiled
  now (`ProcessMapper::fromPlaces`): the same trigger set keeps its variables and triggers in file
  order. The counts must match.
- **A state that does not map** (a variable or a trigger on one side only, a variable of another type,
  other counts in a version 2 save) is refused: the reason in an
  `[EndTriggers] ERROR the save game's END trigger state cannot be continued: ...` line, and the player sees
  "This save was made with an older END trigger program and cannot be continued." (`SaveLoadFailureReason`,
  shown by the load menu instead of the generic error). A version 1 save is refused the same way. (Since 11/12/2026
  the messages are 9.13's, and a variable or trigger only the program has takes the new game's value.)
- **Tests**: `end_triggers_saved_process_tests.cpp` (the editor core's suite) and
  `scripts/qa/maps/run-end-trigger-save-migration-tests-macos.sh <new END.app> <old END.app>` (a save made by
  a build of 46bf5c1bb, version 3, goes on in the new build with the old build's CRCs and trigger state; a
  state that does not map gives the message).

### 9.13 Saves outlive new kinds of triggers and new fields (settled 11/12/2026)

The owner, 11/12/2026: when the set of END triggers changed, his old saves broke; a new kind of trigger or an
added field must never make an old save unloadable, and this must hold before release 0.1.1. 9.12 already
restored a save's state by name when only the compiler changed; what was still fragile in `CHUNK_EndTriggers`
version 3: its fixed layout (a field added means a new layout and a hand-written reader), the value type and the
runtime error kind saved as their enumerators' numbers (an enumerator inserted in the middle would silently
change an old save's meaning), a variable or trigger of the program the save had no state for refused the whole
save, and a save of a newer version gave only the generic load error (`xferVersion` throws).

- **`CHUNK_EndTriggers` version 4**: the same "has triggers" flag, then one text holding records of named fields
  (`etg::SavedRecord`: a kind and fields; `etg::SavedRecordsCodec`: the record count, each record's kind and
  field count, each field's name, a tag byte `i` (8 byte integer), `b` (boolean) or `t` (text) and the value;
  little endian). The records (`etg::SavedProcessRecords`): `process` (program_hash, map_initialized),
  `variable` (name, type, value), `trigger` (name, on, and when it failed failure_kind, failure_frame,
  failure_instruction, failure_line_path, failure_first_operand, failure_second_operand). Types and runtime error
  kinds by their text names. Nothing depends on the place of a record or a field.
- **Missing means the new game's value**: a variable or a trigger of the program the save holds nothing of, a value
  or an on/off a record lacks, take what the process a new game of the save's trigger set starts with (the process
  the map's load started, before the save is applied: the initial values, each trigger on as the set says); a
  missing type is not checked; missing failure details are 0 or empty. The log lists each: `[EndTriggers] the save
  game does not hold the variable "Bonus": it takes the new game's`. Only `process.map_initialized` and the names
  are required.
- **Unknown means refused, with words**: a record kind, a field, a type name or a runtime error kind this build
  does not know, a version above this build's, damaged bytes, a state the program does not have (a variable or a
  trigger only in the save, a variable of another type) are refused (`etg::SaveRefusal`): the reason in an
  `[EndTriggers] ERROR the save game's END trigger state cannot be loaded: ...` line, and the player sees one
  sentence per kind (`SaveRefusal::playerMessage`, through `SaveLoadFailureReason`): "This save was made by a newer
  version of END and cannot be loaded by this one.", "This save holds END trigger data this version of END does
  not know, so it cannot be loaded.", "This save's END trigger data is damaged, so it cannot be loaded.", "This
  save's END trigger state does not fit its map's triggers, so it cannot be loaded.", "This save was made by an
  early test build of END and cannot be loaded." (version 1). No crash, no partial state.
- **One migration per version, run as a chain** (`etg::SavedProcessMigrator`, `etg::savedProcessVersion`): a load
  reads its version's layout into records as that version meant them, then runs the steps from its version up:
  step 2 (by place: the program's names for the places, the counts must match), step 3 (the enumerators' numbers
  of version 3 named by the enumerations as version 3 had them, frozen in the step). A future version N + 1 that
  changes the meaning of something adds step N; adding a kind or a field needs no new version at all.
- **Determinism**: the logic CRC keeps the process by place as before; only the save file's bytes changed. A save
  loads into the same process as before, so a game continued from a save matches the original.
- **What a save embeds**: the whole END map file (`GameStateMap::xfer`, `embedEndMap`: the `.endmap` bytes, with
  its INI layer of custom objects and weapons, strings, side files and trigger rows), not only the classic map. A
  load extracts that copy and plays it, never the map on disk, so a save keeps working after its map gets a new
  version. The embedded file is read by the END map reader of the build that loads it, which today accepts only
  format version 1 with exactly its schema (7.2): the first change of the END map format must come with a
  migration of older files too, or every save (and map) of the older format will be refused at load.
- **Tests**: `Editor/core/tests/end_triggers_save_migration_tests.cpp` (a save made before the trigger set gained a
  variable and a trigger loads with the new game's values for them; a golden version 4 chunk; a field added later;
  unknown kinds, fields, types, runtime errors, a newer version, damaged bytes refused with the message; the chains
  3 to 4 and 2 to 3 to 4) and `scripts/qa/maps/run-end-trigger-save-migration-tests-macos.sh` (an older build's
  save goes on with its CRCs in the new build; a save with an unknown field and one of a newer version give the
  player's message).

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
range, the instruction budget, engine events nested too deep) are handled the same way on every client in the same frame:

- the current run of the trigger is **aborted** at the failing instruction; the actions before
  it in this run stay done (no rollback);
- the trigger is **marked failed** in the process (with the first error: the frame, the line
  path such as `actions/2`, the operation and its operands). **(owner, 01/12)** The mark is
  only for reporting: the trigger stays on and runs again at its next event (WC3 and SC2 also
  only stop the thread). The mark is logic state, saved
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

### 10.4 The test play's errors in the editor (settled 02/12/2026)

- **The line format is 9.9's, unchanged**: `trigger` and `path` find the trigger and its line in the
  editor (the engine's paths count comments like the editor's: `actions/2/then/0`, `conditions/1`), and
  `line`, `column`, `length` are in the trigger's own text, the same text the editor shows. A start
  value's error (`trigger=""`, `variables/<n>`, `initials/<n>`) is about the n-th variable or predefined
  start value. Nothing in it is logic state; it is client output only.
- **Reading** (`Editor/core/src/play/`): `TriggerErrorLineParser` turns one line into a
  `PlayTriggerError` (frame, trigger name, line path, line, column, length, `RuntimeErrorKind`, message)
  or a `TriggerErrorLineRefusal` with the reason: every field once, texts UTF-8 with the text form's
  escapes, numbers whole and in range; a cut or malformed line is refused whole and skipped.
  `PlayLogReader` follows the file as it grows (a whole line at a time, at most 1 MB a read, a line
  longer than 64 KB skipped, a file written again from its start read again).
- **When**: Play (`map.play`) starts a new set: the last play's errors are gone and its `play.log` is
  followed from the core's tick (every 250 ms while the game runs, once more when it ended).
  `play.read_log <path>` does the same with any game output file (a log of a game started by hand, the
  UI checks' fixtures). Opening another map clears them. They are kept in the core for the current map
  and published with the triggers, so an edit after the play keeps the marks (on the trigger and line
  that have that name and path now).
- **Store**: `map_trigger_run_errors` (the log's errors in order, with the trigger and line rows they
  name, 0 when the map has no such trigger or line), `map_triggers.failed`,
  `map_trigger_lines.run_error`. Agent server: `run_errors` in `GET /map/triggers` and
  `/map/triggers/<name>`, `failed` on a trigger, `run_error` on a line.
- **Both clients**: the failed trigger is marked in the tree (macOS also on a closed category), the
  failing line is red with "Test play: <message>" under it, the text view lists the error at its line
  and column; "Last test play: N runtime errors" lists them, and a click on one selects its trigger and
  line (marked, scrolled to; a start value's error opens the variables).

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
| `help` | the "?" of an engine term (12.6): what it is in the engine and where it comes from; empty for the rest |
| `parameters` | types and defaults: `objectType = object_type("")`, `integer = 0` |
| `returns` | a `ValueType` (calls, predefined variables) |
| `keys`, `range`, `writable` | predefined variables: `DepositAmount`, key `objectType`, `0..100000`, read-write |
| `provides` (events) | which event responses it gives (`event.object`, `event.killer`) |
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

### 11.3 Classic Generals mode (later)

**(owner, 01/12)** Later, not now: the base game's data played on the Zero Hour engine, with a
"Classic Generals" option at game start. What a comparison of the two games' effective INI
sets found (names and counts only):

- **The vanilla balance barely changed.** For the objects both games share, Zero Hour changed 0
  prices, about 9 build times, about 9 health values, 19 weapons and 1 upgrade cost. Zero Hour
  mostly **adds** content and mechanics: 815 objects only in Zero Hour (468 of them for the
  generals' sub-factions, 76 for the generals' challenge), new units, structures, upgrades and
  powers per vanilla faction (for example the GLA fake buildings), against 12 objects only in
  the base game (the America detention camp, the GLA toxin infantry, some props).
- **The Zero Hour engine cannot load the base data as it is.** Values the Zero Hour engine does
  not know: the armor type `FLESHY_SNIPER`, the command option
  `SPECIAL_POWER_FROM_COMMAND_CENTER` (the base game's 15 "...FromCommandCenter" buttons), the
  KindOf `AIRFIELD`; the missing `Data\INI\Weather`; and fields the Zero Hour parser drops
  without a word (`SoundDie`, `SoundDieFire`, `SoundDieToxin`, `TakeoffSpeedForMaxLift`,
  `ParentFireBoneName`, `ParentFireBoneOnTurret`, `InitialCreditsMin` / `Max`).
- **Plan**: Generals data on the Zero Hour engine plus a small compatibility layer (those
  values and fields mapped or supported, a default weather), selected by the option at game
  start; the trigger function table already takes the game data into account (11.2).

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
  - Triggers, the map's variables and categories are never purple **(owner, 08/12/2026)**: the
    game has no END triggers, so every one of them would be purple and the colour would say
    nothing. Purple stays only where an original of the game exists to compare with.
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
  file is written on save (7.10).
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
- Save writes the map file (7.2, 7.10) in the user data folder, never the game folder. Play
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

### 12.5 What phase 3 settled (01/12/2026)

- **The map file's trigger rows**: `trigger_categories` (name), `trigger_variables` (name, the type's
  text form name, the initial value's canonical text), `triggers` (name, category, flags and the
  trigger's whole canonical text; the columns must agree with the text, else the map is refused),
  `predefined_initials` (`DepositAmount[object_type("TechOilDerrick")]`, `150`), positions 0.. in the set's
  order. The editor's set has **no top-level comments** (there are no rows for them); comments live in
  the triggers (the trigger's comment, the lines of its blocks).
- **One history**: `LayerFiles` gets the whole set's canonical text; each `triggers.*` edit is one step
  next to the object and map.ini edits. An edit parses the text into a fresh tree, edits it, prints it
  and reads it back (it must read back to the same nodes), so a refused edit changes nothing and the tree
  always has the canonical text's positions: a checker error's line in a trigger's own text is its line
  in the set minus the trigger's first line.
- **Commands as built** (12.2 with these choices): one argument with the variable and its keys for
  `triggers.initial.set|clear` (`DepositAmount[object_type("X")]`); `triggers.comment` and
  `triggers.set_text` take the rest of the command, tabs included; `triggers.variable.set` renames the
  variable's uses, `triggers.rename` the `trigger("...")` arguments, a category rename its triggers; a
  category with triggers is not deleted. **Paths**: lines `events/0`, `conditions/1`, `actions/2/then/0`;
  arguments add `argument/<n>`, `key/<n>`, `variable`, `value`, `condition`, `left`, `right`,
  `operand`. A move's `to` is a place in the trigger before the move (before the line there, or the
  end of the list); a line goes only into a section of its kind (comments anywhere), never into itself.
  A line is turned off by commenting it out and on by reading the comment back as a line of its section;
  an if block is not turned off as one line. A trigger text that does not parse is refused at the
  boundary with its position (`map_trigger_apply`).
- **Purple of a predefined variable**: its default is the object type's INI `DepositAmount` as it is on
  the map (map.ini over the game); a start value equal to it removes the row. Keys listed: every object
  type with an `AutoDepositUpdate`, and the map's initial values of other keys (with the checker's error
  when the type does not exist).
- **EA maps**: opened, never written: since 02/12/2026 every save is an `.endmap` (an EA map is saved as
  `<name>.endmap`, like a `.doc` as a `.docx`; `map.save` of a `.map` is refused), so the earlier refusal of
  an EA `.map` save while the map has triggers is moot. Play refuses while the checker has
  errors; its test copy is the `.endmap`, triggers included (the engine runs them from phase 4).
- Left: copy and paste of lines. (Failed lines from the last test play: done 02/12/2026, 10.4.)

### 12.6 The "?" help of the engine terms (02/12/2026)

- **(owner)** Every engine term shown in the Triggers tab has a small "?": hover shows the help as a
  tooltip, a click opens it in a popover (macOS) or a pop-up (Windows). The terms: the three object
  events, KindOf, ObjectStatus, DeathType and the kill scored (9.10); since phase 5 (13.1) also the
  area (polygon trigger) and its test, the object type, the start position and the slot's player, the
  string label, DepositAmount, the income display and the message line, and the argument types area
  and object type.
- **One source**: the texts are in the trigger library (`src/engine_help_texts.h`), carried by the
  function table (`FunctionEntry::help`) and `valueTypeHelp(ValueType)`. The core publishes them:
  `trigger_functions.help` (the function lists: "?" next to a function), `map_trigger_lines.help` (the "?"
  of a line: every engine term the line uses, once each, as `<function id>: <help>` paragraphs;
  `EngineTermHelp`) and `map_trigger_parts.help` (an argument of type `kind_of`, `object_status`,
  `death_type`: the "?" of the argument dialog). The argument dialog offers every engine name of the three
  enumerations as presets, in the engine's order. The agent server's `GET /triggers/functions` has `help`.
- The texts say where a term comes from (the INI `KindOf` field, the engine's status flags, the
  damage's death type, `Object::scoreTheKill` and `ScoreKeeper::addObjectDestroyed`), and for
  `object.did_die` that the object is already dead and the kill counted but it is still on the map, that
  debris are objects too and fire it, how to leave them out with a KindOf condition, and the dynamic LOD
  note of 9.10.

### 12.7 The map's strings and name in the editor (03/12/2026)

Part of 12.4, built for the Hormuz playtest map (its agent had to write map.str and WorldInfo's
`mapName` by hand): `map.str.set <label> <text>` and `map.str.delete <label>` edit the map's strings
one entry at a time (one undo step each; the text a command's escaped argument, so a line break is
`\n`), `map.world_info.set mapName string MAP:<label>` gives the map its name in the game's map list
(the label, looked up like any text: the game's string table first, then map.str), and Map > Map
Properties… in both clients shows the name the list will show, the WorldInfo values and the strings
with Add / Change / Delete, each with its "?". The agent server reads them at `GET /map/properties`
and `GET /map/strings`. Not yet: the strings table with search over the game's strings and the
trigger argument dialog picking a label from it.

## 13. Hormuz: first map's needs

**(owner)** The draft mechanic is the right direction ("sexy"); the numbers are found by
playtesting. The numbers below are starting values for the first playtest.

**Mechanic.** A tension value rises with fighting in the strait and slowly falls when it is
quiet; oil income of every derrick follows it ("fighting makes oil expensive").

1. Integer `TensionPoints` 0..1000, `TensionLevel = TensionPoints / 100` (0..10).
2. An object dies inside the area "Strait": +10; a structure dies inside "Strait" or "Kharg": +50.
   In the engine's terms (13.1): the +10 is for a unit, KindOf `INFANTRY` or `VEHICLE` (aircraft
   are `VEHICLE` too), the +50 for KindOf `STRUCTURE`; debris and hulls are objects with neither
   flag and add nothing. **(owner, 02/12)** Confirmed: "unit" = KindOf `INFANTRY` or `VEHICLE`,
   "structure" = KindOf `STRUCTURE`.
3. Every 10 s: −5 (not below 0).
4. Every 5 s: every oil derrick pays `100 + 20 * TensionLevel` per payout:
   `set DepositAmount[object_type("TechOilDerrick")] = ...` (8.2); `AutoDepositUpdate` uses it at
   its next payout (`update()`, `AutoDepositUpdate.cpp:148`). No per-player loop: one write sets
   the income of every derrick.
5. Kharg Island: **(owner, 01/12)** the island exists, with **no special rules** for now (an
   earlier draft's 150 % income bonus was ours, not the owner's, and is dropped). The
   asymmetry wanted ("whoever holds Kharg has the advantage, the other side is motivated to take
   it back fast") is to be found by playtesting; the area "Kharg" is used only by the tension
   rule of item 2.
6. The income is shown on screen ("Oil $<income>", the existing income display) and a message
   is shown when the level reaches 8 ("Crisis in the strait"); both texts are map strings.

**Ideas to try in playtests (the owner's; not decisions):**
- (a) six oil derricks on the island;
- (b) three derricks plus a capturable tech building that keeps spawning defenders, like Zero
  Hour's `TechReinforcementPad`, so a single infantryman cannot take the island even when its
  owner is careless;
- (c) a big "mega" derrick type that pays twice as much and has a bigger capture bonus. It fits
  the one-price rule: it is its own object type (a map copy of `TechOilDerrick` in the map's INI
  layer, with its own `DepositAmount` and `InitialCaptureBonus`, the field behind
  `AutoDepositUpdate::awardInitialCaptureBonus`, `AutoDepositUpdate.cpp:122`), so it has its own
  `DepositAmount` entry, and the income trigger writes `2 * (100 + 20 * TensionLevel)` to it.

None of them needs a trigger function beyond the set below: (a) and (b) are map objects, (c) is
map INI data plus one more `set` line.

**Minimal set derived from it.**

| Kind | ID | Meaning | Engine hook (all in the engine since phase 4; `:<line>` is `GeneralsMD/Code/GameEngine/Source/GameLogic/System/EndTriggerFunctions.cpp`) |
|---|---|---|---|
| Event | `map.init()` | once, frame 0 | first pass (the library: `VirtualMachine::runPass`) |
| Event | `time.every(seconds)` | periodic | frame counter in the process (the library); the pass runs in `ScriptEngine::update` (`ScriptEngine.cpp:5641`) |
| Event | `object.did_die()` (was `unit.dies()`) | any object did die, debris too; provides `event.object`, `event.killer` (the live objects), `event.death_type`, `event.kill_scored` | `Object::onDie` (`GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Object.cpp`) raises it first, before its die modules: the triggers run then, while the object is still in the area (9.1, 9.10) |
| Condition | (expressions) | comparisons, `and`, `or`, `not` | VM |
| Predefined variable | `DepositAmount[objectType]` | the live deposit amount, one per type for everyone (8.2–8.4) | the live deposit table read by `AutoDepositUpdate::getIncome` |
| Call | `area("Name")` → area | a polygon trigger by name, linked at load | `EndTriggerFunctions::linkArea` (`EndTriggerFunctions.cpp:257`, the map's polygon trigger list walked by name) |
| Call | `area.contains(area, object)` → boolean | the object's position is inside | `EndTriggerFunctions::areaContains` (`:328`): `PolygonTrigger::pointInTrigger` (`PolygonTrigger.h:141`) on the position cut to integers, as EA's trigger area conditions (`ScriptConditions.cpp:426`) |
| Call | `object.is_structure(object)` → boolean | KindOf STRUCTURE | `EndTriggerFunctions::objectIsStructure` (`:347`), `Object::isKindOf` |
| Call | `object.is_kind_of(event.object(), kind_of("..."))` → boolean | any KindOf, the engine's names (9.10); a debris filter for item 2 | `EndTriggerFunctions::objectIsKindOf` (`:310`), `Object::isKindOf` |
| Call | `event.object()`, `event.killer()` | event responses | the event being handled |
| Call | `start_player(N)`, `player(N)` → player | 1-based; constant when N is | `linkStartPlayer` / `linkPlayer` (`:278`, `:285`), at run time `startPlayer` / `player` (`:355`, `:371`): the slot's start position, the player named `player<slot>` |
| Call | `object_type("Name")` → object type | an object template; `""` = every type with an AutoDepositUpdate (only where the parameter allows it) | `linkObjectType` (`:266`, the thing factory's templates walked by name) |
| Call | `min(a, b)`, `max(a, b)`, `clamp(x, lo, hi)` | integers | VM |
| Call | `label("MAP:...")` → text | a map string | a text constant marked as a label (the library); looked up with `TheGameText->fetch` when shown (`EndTriggerFunctions::text`, `:449`); a label the map and the game lack is a compile error (`EndTriggerMapNames::hasLabel`) |
| Action | `set Var = expr` | user and predefined variables | VM |
| Action | `if / else` | blocks of actions | VM jumps |
| Action | `oil.set_income(objectType, amount)` | writes `DepositAmount` of the type (or every type), as `OIL_DERRICK_SET_INCOME` | `setOilIncome` (`:406`), the live deposit table |
| Action | `oil.show_income(objectType, text)`, `oil.hide_income(objectType)` | as `OIL_DERRICK_INCOME_DISPLAY` / `_HIDE` | `showOilIncome` / `hideOilIncome` (`:421`, `:428`): `InGameUI::addIncomeDisplay` / `removeIncomeDisplay` (`InGameUI.cpp:803`, `:821`), what `ScriptActions::doDisplayOilDerrickIncome` / `doHideOilDerrickIncome` call; display only |
| Action | `message.all(text)` | a message line for every player | `messageToAll` (`:435`): `InGameUI::messageNoFormat`, the message lines of EA's `DISPLAY_TEXT` (`ScriptActions::doDisplayText` → `InGameUI::message`, which also runs the text through printf formatting; ours shows it as it is); display only |
| Action | `trigger.enable(trigger, on)` | turn a trigger on/off | process (the library) |
| Action | `radar.create_event(object, radar_event_type("INFORMATION"))` (13.2) | a radar event at the object, on every player's radar, as `OBJECT_CREATE_RADAR_EVENT` | `createRadarEvent`: `Radar::createEvent` at the object's position (`ScriptActions::doObjectRadarCreateEvent` does the same); display only |
| Call | `radar_event_type("Name")` → radar event type (13.2) | one of the engine's `RadarEventType` (`Radar.h`) by its enumerator's name without `RADAR_EVENT_`; no `INVALID` | `linkRadarEventType`: the library's name list (`radar_event_type_names.h`; the engine has none, the game `static_assert`s its size) |
| Types | integer, boolean, player, object, object type, area, text, trigger | variables only need **integer** for this map | |

The percent actions of the first draft (`oil.set_income_percent`,
`oil.player_set_income_percent`) are not needed: a percent is arithmetic on `DepositAmount`,
and there is no per-player income.

### 13.1 What phase 5 settled (02/12/2026)

- **Nothing of the minimal set was missing in the engine.** Phase 4 had built every entry: the
  library computes `map.init`, `time.every`, `min` / `max` / `clamp`, `label`, `trigger`,
  `trigger.enable` and the event responses; `EndTriggerFunctions` implements the rest (the table
  above names each hook), and its constructor names any entry without an implementation (the
  headless test prints `missing_functions=-`). Phase 5 added the "?" help of the set's engine terms
  (12.6): `area`, `area.contains`, `object.is_structure`, `object_type`, `start_player`, `player`,
  `label`, `oil.set_income` (DepositAmount, DepositTiming), `oil.show_income` / `oil.hide_income`
  (OIL_DERRICK_INCOME_DISPLAY), `message.all` (DISPLAY_TEXT), and the argument types area and object
  type. The trigger system's own words (`map.init`, `time.every`, `min`, `max`, `clamp`, `trigger`,
  `trigger.enable`) have none.
- **Item 2 in the engine's words.** The owner's draft said "a unit dies"; the engine has no unit
  class, and every object fires `object.did_die`, debris included (9.10). The engine's own split of
  what dies is KindOf: the score counts a `STRUCTURE`, or `INFANTRY` / `VEHICLE`
  (`Object::scoreTheKill`, 9.10's kill scored), so a unit is KindOf `INFANTRY` or `VEHICLE` (aircraft
  have `VEHICLE` too) and a structure KindOf `STRUCTURE`. Debris (`GenericDebris`: KindOf
  `UNATTACKABLE` only) and hulls (`...DeadHull`, the `HULK` objects) have neither, so they add
  nothing. This is a mapping of the owner's words, not a new rule; **the owner confirmed it on
  02/12/2026** (14.1, 18).
- **The set as data**: `scripts/qa/maps/hormuz/hormuz.etg` (the core's tests read the same file), with
  `map.str` for its two labels (`MAP:HormuzOilIncome` "Oil", `MAP:HormuzCrisis` "Crisis in the
  strait"). The crisis message is shown once each time the level reaches 8 ("Crisis" turns itself
  off and "Oil price" turns it on again below 8).
- **The test map** is built at run time from the stock Tournament B (sea, a main island with the four
  start positions, two small islands with two derricks each): `make_test_maps.py` adds the areas
  `Strait` (the channel to the north-west island and the main island's shore) and `Kharg` (that
  island) as polygon triggers and EA scripts that kill units and structures there
  (`add_map_scripts.py` writes polygon triggers now), then `end-editor-cli --end-map` makes the
  `.endmap`. The areas agent's editor commands were not there yet, so the EA map's PolygonTriggers chunk
  is written directly. Over 390, 690, 1650 and 3330 frames the headless game gives exactly the values
  the rules give (TensionPoints 20, 65, 850, 820; DepositAmount 100, 100, 260, 260; player0 earned 100,
  100, 720, 2020), the crisis message once at frame 1050, and a probe set on the same map shows that 47
  debris and hull deaths in the strait and a ranger's death on Kharg added nothing
  (`run-end-trigger-tests-macos.sh`).
- **The replay**: a `-headless -testMap` game now passes the message stream on to the command list each
  frame, as `GameEngine::update` does, and ends its replay with the frame count when it stops, so a test
  replay can be recorded headless (before, the logic CRC messages never reached the recorder and the
  replay held only its header). `Tests/replays/macos/macos_1p_hormuz_end_triggers.rep` (3330 frames, 32
  CRCs) plays on the generated map; the replay CI builds `end-editor-cli` and the map on each platform
  first (`Tests/replays/generated-maps.json`). The replay fails when a rule changes: with +20 instead of
  +10 it mismatched at frame 400.
- **Left for the owner**: the playtest itself (a real Hormuz map with the strait and Kharg drawn on it, the
  numbers), and the candidate maps for it (the diary of 02/12/2026).

### 13.2 The second playtest: areas everybody crosses, a radar event, a flashing income (03/12/2026)

**(owner, 03/12)** In the first playtest the price never moved: the "Strait" area was land nobody passed
through (`docs/WORKDIR/planning/END-MAP-IDEAS.md`). The owner's spec for the next playtest, built as given; the
scoring numbers stay (+10 unit, +50 structure, -5 per 10 s, `100 + 20 * TensionLevel`):

1. **Areas** (polygon triggers of `scripts/qa/maps/hormuz/setup.json`, the same on the test map and the
   playtest map; Tournament B's playable area is 0..3500 on both axes, +y north as the radar shows it):
   - `Center`: the square in the middle, side half the map's width (875..2625 on both axes, a quarter of the
     map's area). The four start positions are just outside it; the front of each base is inside.
   - `Oil NW`, `Oil SE`: the two small islands with the four tech oil derricks (two each), their land
     (heights above the water's 5) as a convex outline 40 units out from the shore.
   - `Supplies SW`, `Supplies NE`: the corner land with the extra supply dock (the bottom-left and top-right
     corners), clipped to the playable area.
   A unit (KindOf `INFANTRY` or `VEHICLE`) dying in any of them adds 10, a structure 50 ("Units lost",
   "Structures lost"; replacing "Fighting in the strait" and "Structures lost" with Strait and Kharg).
2. **The radar event** ("something is going on here", the Warcraft III Alt+click ping). The engine's own
   equivalent is a radar event: a player who places a beacon makes one of type `INFORMATION`
   (`GameLogicDispatch.cpp`, `MSG_PLACE_BEACON`), EA's scripts make one with `RADAR_CREATE_EVENT`,
   `OBJECT_CREATE_RADAR_EVENT` and `TEAM_CREATE_RADAR_EVENT` (`ScriptActions::doObjectRadarCreateEvent`).
   `radar.create_event(object, radar_event_type)` mirrors the object one: `Radar::createEvent` at the
   object's position, 4 seconds, with the radar's "RadarEvent" sound when it shows (`W3DRadar::drawEvents`);
   the space bar ("view last radar event") jumps to it, with or without a radar (`CommandXlat`), but the mark
   itself shows only on a player's radar (no radar: a dark minimap). The death that takes the tension to the
   next level makes it: `if min(1000, TensionPoints + 10) / 100 > TensionPoints / 100 { radar.create_event(
   event.object(), radar_event_type("INFORMATION")) }` before the `set`. `radar_event_type` is a new value
   type of the engine's enumeration (like `kind_of`): `CONSTRUCTION` .. `FAKE`, enumerator = index + 1.
   **Determinism**: the radar's events are client display (`Radar::crc` is empty, no logic reads them; they
   are kept in a save game by `Radar::xfer`, as EA's script events are); every client runs the same triggers
   in the same frame, so every client makes the same event. The replays keep their CRCs (the replay CI's
   Hormuz replay has nine of them).
3. **The income line flashes** when its value changes, for 3 seconds (`INCOME_DISPLAY_FLASH_SECONDS`), the way
   a countdown timer at zero does: `NamedTimerCountdownFlashColor` and another colour in turns, switching
   every `NamedTimerCountdownFlashDuration` (InGameUI.ini: 500 ms; `InGameUI::namedTimerFlashingColor`, the
   code the countdown timers ran inline). Zero Hour's InGameUI.ini makes that flash colour white, the lines'
   own colour, so a countdown's flash is invisible there; the income line alternates it with the local
   player's colour instead, as a ready superweapon's countdown line alternates its player's colour with
   `SuperweaponCountdownFlashColor` (white too). Not the first value shown. Client only. Seen in the
   gui-sandbox VM: "Oil $100" white, then green (the player's colour) and white in turns at each change.

The test map `HormuzTest` checks it headless (`run-end-trigger-tests-macos.sh`): tension 50, 145, 980, 950 at
390, 690, 1650, 3330 frames, the price 100, 100, 280, 280, the radar event at the power plant in Center at
660 (95 to 145) and eight more at 960 (every second plant in Oil NW, 140 to 990), the crisis message once at
1050. The playtest map "Hormuz Playtest 2" is built through the agent server only
(`scripts/qa/maps/hormuz/build_playtest_map.py`); its compiled program is the test map's, hash for hash.

### 13.3 The third playtest: no flicker at the cap, a smaller middle, only real deaths (03/12/2026)

**(owner, 03/12)** The owner's second playtest (a 30-minute game on "Hormuz Playtest 2" against three AIs; its
replay re-run headless with a trace of every death, variable and radar event) showed five problems, and the owner
approved fixing all five. The numbers stay (+10 unit, +50 structure, -5 per 10 s, `100 + 20 * TensionLevel`, the
crisis at level 8).

1. **Hysteresis.** The tension reached the 1000 cap at 9.6 min and stayed at 900–1000; every "Calm" took it to 995
   (level 10 to 9, $300 to $280) and the next counted death back: 57 of the 81 radar events and about 100 of the
   106 price changes were this flicker. Now the level rises as before, when the points reach the next level's
   threshold, but falls only when the points are a whole level (100) below the current level's threshold
   (level 10, reached at 1000, goes back to 9 below 900; 9 to 8 below 800 ...), and to 0 when the points reach 0
   (the band of level 1 would otherwise never end: the points cannot go below 0). No new language feature: the
   death triggers raise `TensionLevel` at once (`if TensionPoints / 100 > TensionLevel { ... set TensionLevel =
   TensionPoints / 100 }`), "Calm" lowers it (`min(TensionLevel, TensionPoints / 100 + 1)`, 0 at 0 points), and
   "Oil price" only reads it every 5 s.
2. **The radar event only on a real rise**: it is made inside that `if`, so only when the level rises (with the
   hysteresis a death that takes 895 back to 905 at level 10 makes none). The income line still flashes at every
   price change (13.2).
3. **A smaller Center**: 875..2625 covered the front of the four bases. Derived from Tournament B's own base areas:
   the map's polygon triggers `InnerPerimeter1`..`4`, the base of each start position as the engine's skirmish AI
   uses it (`[Skirmish]MyInnerPerimeter`, `Scripts.h`, `ScriptEngine.cpp`). Their edges nearest to the middle
   (1750, 1750): `InnerPerimeter3` (west, start 3) reaches x 1148, `InnerPerimeter4` (south, start 4) y 1142,
   `InnerPerimeter2` (east, start 2) x 2328, `InnerPerimeter1` (north, start 1) y 2395. The largest square around
   the middle that touches none of them has the half side min(602, 608, 578, 645) = 578; rounded down to whole 25s:
   **1175..2325** (the side 1150, about a third of the map's width; the four start positions are 922–975 from the
   middle, the old edge was 875). Checked against the playtest: every base structure that died inside the old
   Center (China's bunkers and gattling cannons at 668–872 from the middle in the larger axis, the USA airfield at
   722, the Toxin GLA base at 685–870, the Demolition GLA tunnel at 825) is outside the new one; inside it stay only
   the Toxin GLA's forward stinger site and tunnel at (1393, 1355) and (1491, 1338), built in the middle where the two
   GLA armies fought.
4. **Only real deaths count**, in the engine's terms (data from Zero Hour's INI, the trace of the playtest):
   - a GLA building that dies leaves its hole (`RebuildHoleExposeDie`), a STRUCTURE of its own with KindOf
     `REBUILD_HOLE` (and `SCORE_DESTROY`; the GLA buildings themselves have only `SCORE_CREATE`); when the hole is
     killed it added +50 a second time. "Structures lost" now has `not object.is_kind_of(event.object(),
     kind_of("REBUILD_HOLE"))`.
   - infantry killed by poison or fire leaves a second object (`OCL_ToxicInfantry*`, `OCL_FlamingInfantry`:
     `ToxicInfantry`, `ToxicInfantryBeta`, `ToxicInfantryGamma`, `FlamingInfantry`, ...) with KindOf `INFANTRY` and
     no `SCORE`; it died again (its `LifetimeUpdate`) and added +10. A unit is now what the engine's score counts as
     a unit destroyed (`ScoreKeeper::addObjectDestroyed`): `INFANTRY` or `VEHICLE` **with `SCORE` or
     `SCORE_DESTROY`**. This completes the mapping of 13.1 (decision 18), which took INFANTRY / VEHICLE from the same
     function. It also leaves out other objects the score does not count: civilians and civilian cars, the soldiers
     a stinger site spawns (`SPAWNS_ARE_THE_WEAPONS`), drones (`DRONE`), the angry mob; in the playtest's areas 30 deaths
     of the old rules, 22 of them stinger soldiers and drones.
   - civilian buildings counted as structures. The engine's own line is the player: a civilian building belongs to
     the map's civilian player (`PlyrCivilian`), which is no playable side, and `Object::scoreTheKill` counts no
     kill of a player that is not (`Player::isPlayableSide`). Two new functions in the engine's words:
     `object.controlling_player(object)` → player (`Object::getControllingPlayer`) and
     `player.is_playable_side(player)` → boolean (`Player::isPlayableSide`), with their "?" help;
     "Structures lost" has `player.is_playable_side(object.controlling_player(event.object()))`. A civilian
     building with a garrison inside is the garrison's player's and counts; a tech building nobody holds (the
     neutral player's) does not.
   Checked against the trace: in the new areas the new rules leave out 12 stinger soldiers, 3 FlamingInfantry, 1
   ToxicInfantryBeta, 2 civilian vans, 1 drone (units) and 3 holes (structures); the 3 civilian buildings that died
   in the old Center (at the Toxin GLA base) are outside the new one.
5. **The derricks to the neutral player.** Tournament B puts its four tech oil derricks on the civilian player's
   team; `AutoDepositUpdate` pays an uncaptured derrick's income to its owner unless that is the neutral player
   (`isNeutralControlled`), so the civilians earned all game. The neutral player is the engine's owner of a tech
   building nobody holds: a defeated player's tech buildings go back to it (`Team::killTeam`), and a dying tech
   building is put on its team (`TechBuildingBehavior::onDie`); a building is "captured" only while a playable side
   owns it (`TechBuildingBehavior`). Capture is the same: `ActionManager::canCaptureBuilding` needs KindOf
   `CAPTURABLE` and a relationship that is not ALLIES, which holds for the neutral player as for the civilians,
   and the skirmish AI's tech building search (`evaluateSkirmishPlayerTechBuildingWithinDistancePerimeter`) leaves
   out only allies and the player itself. The playtest map gets them with editor commands (`selection.set` of every
   TechOilDerrick, `selection.owner` of the neutral team `team`).
6. **$100 from the start**: the set has `initial DepositAmount[object_type("TechOilDerrick")] = 100` (8.5), applied at
   the load, so the first 5 s no longer show the INI's $200 (and no flash to $100 at 0:05). The language's own start
   value rather than a `set` at `map.init`: it holds from before the first frame.

The test map `HormuzTest` adds the cases of item 4 (a GLA barracks of player0 and its hole, a civilian shop of
`PlyrCivilian`, a ToxicInfantry and a FlamingInfantry in Center) and `run-end-trigger-tests-macos.sh` checks the new
values (13.1's table in the script's header; a 60-frame run shows the initial $100), `HormuzProbe` counts what the
set leaves out; the VM test runs 100 minutes against a model of the new rules and checks that the level only steps
down one level at a time. `macos_1p_hormuz_end_triggers.rep` recorded again. The playtest map "Hormuz Playtest 3"
is built with agent server commands only (`build_playtest_map.py`).

**The owner's game through the new rules** (an approximation: the same deaths at the same places, while live
players and the AI would play differently with other prices and pings): 119 counted deaths instead of 322, 8 radar
events instead of 81, 10 price changes instead of 105; the level peaks at 8 ($260) at 13.6 min instead of 10 at
9.6 min, falls to 7 at 21 min and 6 at 25 min. Most of the difference is the smaller Center. Four of the eight
radar events are fights at the front of the owner's base (x 2259–2314, just inside the new east edge; its gattling
cannons stood at x 2404 and beyond), four in the GLA-against-GLA fight in the south-west of the middle.

### 13.4 The first shot (08/12/2026)

**(owner, 08/12)** New players thought the oil price does not work: it rose only after 100 points of deaths in the
counted areas. The owner's design: the moment the first damage happens in a counted area between two players who
play a side, the price goes up at once if it is still at its minimum; after that everything goes on gradually.

- A new engine event, `object.did_take_damage()` (`Object::attemptDamage`, at its end, when the body dealt more than
  0 damage and it is not healing: the test of the engine's "under attack" radar warning), with `event.object()`,
  `event.attacker()` (the damage's source object) and `event.attacking_player()` (the source's controlling player,
  or the player the damage was dealt as when the source no longer exists). A lethal hit raises it after
  `object.did_die`. The engine raises it only when a trigger of the map listens to it (it comes with every hit).
  Virtual machine version 4.
- The trigger "First shot" (category Tension): `TensionLevel == 0`, both players playable sides, not the same
  player, the damaged object in a counted area. It sets `TensionPoints = 100` and `TensionLevel = 1` (the first
  level's threshold: the smallest visible step, no new number), makes the level's radar event and writes the price
  (`100 + 20 * TensionLevel`, $120) in the same moment instead of at the next "Oil price". After a calm back to
  level 0 the next first hit does it again.
- Test: `run-hormuz-map-tests-macos.sh`, HormuzFirstShot (a hit on the shore: level 1 and $120 before the first
  price tick), HormuzFirstShotBase (a hit in a main base: nothing), HormuzFirstShotLevel (a hit at level 1: 150
  points stay 150). `macos_1p_hormuz_end_triggers.rep` recorded again.

## 14. Decisions (30/11 and 01/12/2026) and open questions

### 14.1 Decisions

| # | Topic | Decision | Where |
|---|---|---|---|
| 1 | Hormuz mechanic | the direction is right; numbers by playtesting | 13 |
| 2 | Map file | no separate trigger file; one map = one file, a new END map format (SQLite is fine) with terrain, objects, INI layer, strings, triggers; EA maps and campaigns in a compatibility mode; custom campaigns later (a file of maps and transitions); map CRC = hash of the whole file; the editor keeps the byte-for-byte EA round trip | 7 |
| 3 | Predefined variables | the first is the deposit amount, a reference to the engine's live per-type value (copied from INI at map load, saved, read by `AutoDepositUpdate`); no "is overridden" flag; the legacy oil income actions write the same value | 8 |
| 4 | Purple | everything that differs from the game's original or default; a predefined variable when its initial value differs from INI; the map's triggers, categories and variables never (nothing to differ from; owner, 08/12/2026) | 12.1 |
| 5 | Overflow, runtime errors | Swift style: trap, `&+ &- &*` wrap; a runtime error aborts the run and marks the trigger failed, the game continues, deterministically; a red line in test play that leads to the editor, the log otherwise; constant overflow caught in the editor | 9.2, 10.3 |
| 6 | Malformed data, type errors | malformed trigger data behaves like a malformed INI (the game ends at map load with a crash log); type errors are compile errors, handled like a format error at load | 10.1, 10.2 |
| 7 | EA counters and flags | a bridge later, as predefined variables referencing ScriptEngine's values; not for Hormuz, not in the first phases | 8.4 |
| 8 | Games | Zero Hour and the base game; goal: one client for both ("Classic Generals"); the function table is per game data | 11.2 |
| 9 | Localization | a strings viewer in the editor, a separate item | 12.4 |
| 10 | Kept rules | AST with `std::variant`, `unique_ptr` only where recursive, flat vector as the alternative; bytecode cache keyed by VM/function-table version and data hash in the user's cache dir; no GC languages; deterministic integer/fixed-point math; program vs process | 5, 9 |
| 11 | Per-player deposit amounts (01/12) | no: "oil has one price per barrel in the news"; `DepositAmount` is one live value per object type for everyone; `PLAYER_OIL_DERRICK_SET_INCOME` / `_PERCENT` are removed in the engine phase (recommended; used only by the QA map `oil-income-tint`) | 8.2, 8.4 |
| 12 | Failed triggers (01/12) | a failed trigger stays on and runs again at its next event; "failed" is only a mark for reporting | 10.3 |
| 13 | EA maps (01/12) | converted at game start into an `.endmap` in memory and loaded through the same pipeline; the identity covers the side files (stale `map.ini` gap closed); the conversion is deterministic on every platform for one converter version (identity = canonical content digest); a different converter version means a CRC mismatch and a transfer; converted maps cached by source hashes and converter version; retail replays still resolve their map through the kept legacy `.map` CRC | 7.3–7.8 |
| 14 | Names (01/12) | `.endmap`, `.endcampaign` | 7.2, 7.9 |
| 15 | Classic Generals (01/12) | Generals data on the Zero Hour engine with a small compatibility layer, a "Classic Generals" option at game start; later, not now | 11.3, 15 |
| 16 | SQLite (01/12) | never the system SQLite; every build of the game and the editor bundles one pinned SQLite release (amalgamation); the identity stays the content digest | 4.1, 7.3 |
| 17 | Kharg (01/12) | the island exists with no special rules; the 150 % bonus is dropped; the asymmetry comes from playtests (ideas listed, not decided) | 13 |
| 18 | Unit and structure (02/12) | in the Hormuz rules a "unit" is KindOf `INFANTRY` or `VEHICLE` (aircraft included), a "structure" KindOf `STRUCTURE`; debris and hulls are neither | 13, 13.1 |
| 19 | Second playtest (03/12) | areas everybody crosses: the middle square (half the map's width), the derricks' islands, the corners with the extra supplies, all scoring like the strait; the death that raises the level pings its spot on every radar (not a danger alert); the income line flashes when it changes; the scoring numbers unchanged | 13.2 |
| 20 | Third playtest (03/12) | the level falls only a whole level below its threshold (ping and price change only on real changes); Center = the largest middle square clear of the bases' InnerPerimeter areas (1175..2325); a unit is one the score counts (KindOf SCORE / SCORE_DESTROY), a structure not a REBUILD_HOLE and of a playable side; uncaptured derricks on the neutral team; $100 from the load | 13.3 |

### 14.2 Remaining questions

None at the moment. The Hormuz numbers and the Kharg asymmetry are left to playtesting (13).

## 15. Phased plan

| Phase | Content | Verified by |
|---|---|---|
| 0. Pinned SQLite | `cmake/sqlite.cmake` with the pinned amalgamation; the editor core, the macOS client (instead of `-lsqlite3`) and the WPF client (instead of the SQLite build inside `Microsoft.Data.Sqlite`) on it (4.1) | the editor's core tests and UI checks on macOS and Windows; the version check reports the pinned number in the core and both clients |
| 1. Trigger model | EndTriggers library: AST, text form (parse + canonical print), checker (types, event responses, constant folding with the overflow rules), function table descriptions (the Hormuz set as data, per game), predefined variable descriptions, format version 1 | Catch2 tests in the editor core's suite (`ctest`), run by `unit-tests.yml` on Linux, macOS, Windows: round trips text→tree→text and tree→text→tree on fixtures and on generated random trees; every checker error, constant overflow and division by zero included; refused future syntax (`for each`, user arrays); the Hormuz draft as a fixture. `Editor/format.sh --check`. |
| 2. END map format | **2a, done 01/12/2026 (7.11):** EndMap library: schema (sqlite_orm), canonical content digest (7.3), canonical write (fresh database, `VACUUM`, `sqlite3_serialize`), hardened read-only open from memory with schema check, the EA map converter (7.6); editor: Save as END map, open `.endmap`, the EA round trip unchanged. **2b, done 01/12/2026 (7.12):** engine: every map through `TheEndMap` (an EA map converted at game start), INI layer and strings from the file (INI and GameText loads from memory), chunks through `CachedFileInputStream`, map list with END and legacy identities (7.5), transfer of one `.endmap` file (7.7; untested here), the replay map fallback on both identities, save game self-contained (7.8; untested here). 7.13: map.str as real UTF-8 (BOM rule); 7.14: the converter cache. Left: sending an EA map as the host's converted `.endmap`; Play writes `__EditorTest.endmap` (7.10) | library tests: write → read → same content, the digest equal for the same content written twice and by different SQLite builds, malformed and hostile files refused (bad header, wrong version, extra tables, oversized rows); converter digests of fixture maps equal on Linux, macOS and Windows; `--roundtrip-maps` still 150/150 byte for byte; every game map started headless through the converter gives the **same logic CRCs** as before the change over the first frames; **Cross-platform Replay Tests unchanged** (same CRC sequences, no re-base; the vanilla replay still logs "resolved via CRC fallback" through the legacy identity); a LAN game: a client without the map gets one file, a client with a stale `map.ini` is offered the transfer, the game stays in sync; save and load mid-game. |
| 3. Editor UI (**done 01/12/2026**, 12.5) | store tables, commands, undo through `LayerFiles`, purple (12.1), save/load of triggers in the map file, the Triggers tab (both clients), Legacy scripts tab, agent endpoints, test-play errors from `play.log` | core tests (each command, refusals, one undo step per edit, saved→undone→saved byte for byte, purple on/off for predefined initials); `--ui-check-triggers` on macOS (gui-sandbox VM) and Windows (VM): create a trigger, nested argument, drag a line, text view apply, undo/redo, save, reopen; the agent server driven with curl; `Editor/README.md` Test coverage table updated. |
| 4. Engine triggers (**done 02/12/2026**, 9.9; the bytecode cache not built, as measured) | compiler and VM in the library (trap and wrap arithmetic, runtime errors, budget); engine glue (`TheEndTriggers`: compile after the INI layer, link after `newMap`, pass in `ScriptEngine::update`, engine events run when `Object::onDie` raises them), the live deposit table and `DepositAmount` (`AutoDepositUpdate` without the sentinel, xfer version 4, `OIL_DERRICK_SET_INCOME` / `_PERCENT` on the table, the two `PLAYER_OIL_DERRICK_*` actions removed with `oil-income-tint` and the editor's script templates updated, 8.4), failed marks and error reporting, CRC marker, save-game block; bytecode cache last | VM unit tests (arithmetic table: every overflow and division case traps, wrapping operators wrap, short-circuit, budget; bytecode hash equal on the three CI platforms); **Cross-platform Replay Tests unchanged** (no END triggers in them: same CRC sequences, no re-base); `run-map-scripting-tests-macos.sh` with the new expected income; `-headless -testMap` on a test `.endmap` built at run time from a game map plus generated triggers (like `scripts/qa/maps/run-map-scripting-tests-macos.sh`), printing variable values and deposit amounts in `TEST_MAP` lines; a trigger that overflows: failed mark, the game goes on, the error line in `play.log`; a malformed trigger row: the game ends at load with the message; save and load mid-game. |
| 5. Hormuz set (**built 02/12/2026**, 13.1; the playtest is open) | the engine implementations of the section 13 functions, the Hormuz map's triggers, then playtesting for the numbers | headless test map: kills in the area raise `TensionPoints`, players' money and the derrick income in `TEST_MAP` lines match the formula; a recorded replay on the generated test map added to `Tests/replays/` so the replay CI plays it on Windows, macOS and Linux; the owner plays it. |
| Later, separate | localization strings viewer (12.4, any time, independent of the phases); the EA counters/flags bridge (8.4); loops and waits (6.4); custom campaigns (`.endcampaign`, 7.9); **Classic Generals mode** (11.3: Generals data on the Zero Hour engine with a small compatibility layer, a "Classic Generals" option at game start) | per item |
