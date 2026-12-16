#!/usr/bin/env bash
# Formats every C and C++ file (.h .hpp .c .cpp .inl) that changed since a base commit, each file entirely,
# with the repository's .clang-format. The code base reaches one format file by file: whatever a change
# touches is formatted whole (AGENTS.md, "Formatting").
#
#   scripts/format-changed.sh                 format in place the files changed since the merge base with
#                                             fork/dev (else origin/dev, dev, fork/master, origin/master, master)
#   scripts/format-changed.sh <base>          the same against a given commit, branch or tag
#   scripts/format-changed.sh --check [base]  change nothing; list the files that are not formatted and fail
#                                             (what CI runs)
#
# "Changed" means added, copied, modified or renamed between the base's merge base with HEAD and the working
# tree (committed, staged and unstaged changes), plus untracked files git does not ignore; deleted files are
# skipped. Files matching .clang-format-ignore (vendored code, build output) are skipped.
#
# CLANG_FORMAT picks the binary; by default Homebrew's LLVM one, else clang-format-21, else clang-format from
# PATH. Its major version must be CLANG_FORMAT_MAJOR (21): other versions format some constructs differently.
set -euo pipefail

required_major="${CLANG_FORMAT_MAJOR:-21}"
mode=format
base=""
for argument in "$@"; do
    case "$argument" in
        --check) mode=check ;;
        -h | --help)
            sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        -*)
            echo "unknown option: $argument" >&2
            exit 2
            ;;
        *)
            if [ -n "$base" ]; then
                echo "usage: $0 [--check] [base]" >&2
                exit 2
            fi
            base="$argument"
            ;;
    esac
done

root="$(git rev-parse --show-toplevel)"
cd "$root"

if [ -z "${CLANG_FORMAT:-}" ]; then
    if [ -x /opt/homebrew/opt/llvm/bin/clang-format ]; then
        CLANG_FORMAT=/opt/homebrew/opt/llvm/bin/clang-format
    elif command -v "clang-format-$required_major" > /dev/null; then
        CLANG_FORMAT="clang-format-$required_major"
    else
        CLANG_FORMAT=clang-format
    fi
fi
if ! version="$("$CLANG_FORMAT" --version 2> /dev/null)"; then
    echo "clang-format not found ($CLANG_FORMAT): install LLVM $required_major (brew install llvm) or set CLANG_FORMAT" >&2
    exit 2
fi
major="$(printf '%s\n' "$version" | sed -n 's/.*version \([0-9][0-9]*\)\..*/\1/p' | head -n 1)"
if [ "$major" != "$required_major" ]; then
    echo "$CLANG_FORMAT is \"$version\"; the repository is formatted with clang-format $required_major" >&2
    exit 2
fi

if [ -z "$base" ]; then
    for candidate in fork/dev origin/dev dev fork/master origin/master master; do
        if git rev-parse -q --verify "$candidate^{commit}" > /dev/null; then
            base="$candidate"
            break
        fi
    done
    if [ -z "$base" ]; then
        echo "no dev or master branch to compare with: pass the base commit" >&2
        exit 2
    fi
fi
if ! git rev-parse -q --verify "$base^{commit}" > /dev/null; then
    echo "unknown base: $base" >&2
    exit 2
fi
if ! merge_base="$(git merge-base "$base" HEAD)"; then
    echo "$base and HEAD have no common commit" >&2
    exit 2
fi

# The patterns of .clang-format-ignore, as shell patterns (in [[ == ]] a * also matches a /, so ** works).
ignore_patterns=()
if [ -f .clang-format-ignore ]; then
    while IFS= read -r line || [ -n "$line" ]; do
        line="${line%%$'\r'}"
        case "$line" in
            "" | "#"*) continue ;;
        esac
        ignore_patterns+=("$line")
    done < .clang-format-ignore
fi

is_ignored() {
    local pattern
    for pattern in ${ignore_patterns[@]+"${ignore_patterns[@]}"}; do
        # shellcheck disable=SC2053 # the pattern is meant to match as a pattern
        if [[ "$1" == $pattern ]]; then
            return 0
        fi
    done
    return 1
}

files=()
while IFS= read -r -d '' file; do
    case "$file" in
        *.h | *.hpp | *.c | *.cpp | *.inl) ;;
        *) continue ;;
    esac
    if [ ! -f "$file" ] || is_ignored "$file"; then
        continue
    fi
    files+=("$file")
done < <(
    {
        git diff -z --name-only --no-renames --diff-filter=ACMR "$merge_base" --
        git ls-files -z --others --exclude-standard
    } | sort -zu
)

echo "base: $base (merge base $(git rev-parse --short "$merge_base")); $(printf '%s\n' "$version" | head -n 1)"
if [ "${#files[@]}" -eq 0 ]; then
    echo "no changed C or C++ files"
    exit 0
fi

style="file:$root/.clang-format"
if [ "$mode" = check ]; then
    unformatted=()
    for file in "${files[@]}"; do
        if ! "$CLANG_FORMAT" --style="$style" --dry-run --Werror "$file" > /dev/null 2>&1; then
            unformatted+=("$file")
        fi
    done
    echo "checked ${#files[@]} changed C or C++ files"
    if [ "${#unformatted[@]}" -ne 0 ]; then
        echo "not formatted with .clang-format (${#unformatted[@]}):" >&2
        printf '  %s\n' "${unformatted[@]}" >&2
        echo "format them with scripts/format-changed.sh $base, as a separate commit before the change itself" >&2
        exit 1
    fi
    echo "all formatted"
else
    printf '%s\0' "${files[@]}" | xargs -0 "$CLANG_FORMAT" --style="$style" -i
    echo "formatted ${#files[@]} changed C or C++ files:"
    printf '  %s\n' "${files[@]}"
fi
