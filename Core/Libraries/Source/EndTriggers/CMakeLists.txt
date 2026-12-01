# EndTriggers: the END map trigger model (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md): the
# document tree, the function table, the text form (Parser and the canonical Printer) and the Checker.
# Plain C++20 with no engine headers and no dependencies, so the editor core uses it now and the
# engine can later. The editor core adds it by path (Editor/core/CMakeLists.txt); its tests are in
# the editor core's suite (Editor/core/tests/end_triggers_*_tests.cpp). One type per header:
# include/end_triggers/ is the public model, src/*.h are the parts only the library uses.
add_library(end_triggers STATIC
    src/model.cpp
    src/node_comparator.cpp
    src/expression_helpers.cpp
    src/error.cpp
    src/map_names.cpp
    src/function_table.cpp
    src/characters.cpp
    src/keywords.cpp
    src/parse_failure.cpp
    src/lexer.cpp
    src/recursive_descent.cpp
    src/parser.cpp
    src/precedence.cpp
    src/canonical_writer.cpp
    src/printer.cpp
    src/check_pass.cpp
    src/checker.cpp
)
target_include_directories(end_triggers PUBLIC include)
target_compile_features(end_triggers PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(end_triggers PRIVATE /W4 /utf-8)
else()
    target_compile_options(end_triggers PRIVATE -Wall -Wextra)
endif()
