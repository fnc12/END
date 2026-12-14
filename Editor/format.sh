#!/bin/sh
# Formats the editor's C and C++ sources, the EndTriggers, EndMap and EndModel libraries it shares with the
# engine and the engine's ReplayTraceStore library, with the repository's .clang-format (sqlite_orm's style).
# These folders are kept formatted as a whole; elsewhere scripts/format-changed.sh formats the files a change touches.
#   Editor/format.sh          format the files in place
#   Editor/format.sh --check  change nothing; exit with an error when a file is not formatted (CI)
# CLANG_FORMAT picks the binary; by default Homebrew's LLVM one, else clang-format from PATH.
# Different clang-format versions format a few things differently: use one version everywhere.
set -eu
cd "$(dirname "$0")"

if [ -z "${CLANG_FORMAT:-}" ]; then
    if [ -x /opt/homebrew/opt/llvm/bin/clang-format ]; then
        CLANG_FORMAT=/opt/homebrew/opt/llvm/bin/clang-format
    else
        CLANG_FORMAT=clang-format
    fi
fi

case "${1:-}" in
    "") mode="-i" ;;
    --check) mode="--dry-run --Werror" ;;
    *) echo "usage: $0 [--check]" >&2; exit 2 ;;
esac

# The style file is named, so every file gets the repository's one whatever folder it is in.
# shellcheck disable=SC2086
find core/src core/include core/cli core/tests core/tools macos linux/src linux/tests ../Core/Libraries/Source/EndTriggers ../Core/Libraries/Source/EndMap ../Core/Libraries/Source/EndModel \
    ../Core/Libraries/Source/ReplayTraceStore \
    \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) -print0 |
    xargs -0 "$CLANG_FORMAT" --style="file:$PWD/../.clang-format" $mode
