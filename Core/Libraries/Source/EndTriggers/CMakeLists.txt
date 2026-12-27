# EndTriggers: the END map trigger system (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md): the
# document tree, the function table, the text form (Parser and the canonical Printer), the Checker,
# the Compiler into bytecode and the VirtualMachine that runs it on a Process, and the reader of an END
# map file's trigger rows. Plain C++20 with no engine headers; it links the EndMap library (the map
# file's rows, SHA-256). The engine gives the virtual machine its functions through EngineFunctions.
# The editor core and the game add it by path (Editor/core/CMakeLists.txt, Core/Libraries/CMakeLists.txt);
# its tests are in the editor core's suite (Editor/core/tests/end_triggers_*_tests.cpp). One type per
# header: include/end_triggers/ is the public model, src/*.h are the parts only the library uses.
add_library(end_triggers STATIC
    src/model.cpp
    src/node_comparator.cpp
    src/expression_helpers.cpp
    src/expression_typer.cpp
    src/fixed_decimal.cpp
    src/error.cpp
    src/map_names.cpp
    src/function_table.cpp
    src/value_type_help.cpp
    src/characters.cpp
    src/keywords.cpp
    src/parse_failure.cpp
    src/lexer.cpp
    src/highlighter.cpp
    src/recursive_descent.cpp
    src/parser.cpp
    src/precedence.cpp
    src/canonical_writer.cpp
    src/printer.cpp
    src/check_pass.cpp
    src/checker.cpp
    src/constant_folder.cpp
    src/compile_pass.cpp
    src/compiler.cpp
    src/linker.cpp
    src/nested_run.cpp
    src/execution_run.cpp
    src/virtual_machine.cpp
    src/runtime_error_kind.cpp
    src/runtime_error_printer.cpp
    src/byte_writer.cpp
    src/byte_reader.cpp
    src/program_encoder.cpp
    src/program_writer.cpp
    src/process_mapper.cpp
    src/save_refusal.cpp
    src/saved_records_codec.cpp
    src/saved_record_reader.cpp
    src/saved_process_records.cpp
    src/saved_process_migrator.cpp
    src/trigger_rows_reader.cpp
)
target_include_directories(end_triggers PUBLIC include)
target_link_libraries(end_triggers PUBLIC end_map)
target_compile_features(end_triggers PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(end_triggers PRIVATE /W4 /utf-8)
else()
    target_compile_options(end_triggers PRIVATE -Wall -Wextra)
endif()
