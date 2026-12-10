#!/bin/bash
# Builds "END Editor.app": the C++ core (CMake) and the SwiftUI client, which links the core's
# static library and the project's pinned SQLite (cmake/sqlite.cmake; never the system's -lsqlite3).
# Output: build/editor-macos/END Editor.app
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/../.."
CORE_BUILD="$ROOT/build/editor-core-release"
OUT="$ROOT/build/editor-macos"
APP="$OUT/END Editor.app"
export PATH="/opt/homebrew/bin:$PATH"

cmake -S "$HERE/../core" -B "$CORE_BUILD" -DCMAKE_BUILD_TYPE=Release \
    -DEND_EDITOR_BUILD_TESTS=OFF -DEND_EDITOR_BUILD_CLI=OFF >/dev/null
cmake --build "$CORE_BUILD" --target end_editor_core end_map end_triggers end_model end_sqlite3

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS"
swiftc -O -parse-as-library \
    -import-objc-header "$HERE/bridge.h" \
    -I "$HERE/../core/include" -I "$CORE_BUILD/include" \
    "$HERE/Main.swift" "$HERE/CoreQueue.swift" "$HERE/ModelPreview.swift" "$HERE/GifExport.swift" "$HERE/MapView.swift" "$HERE/PerfHarness.swift" "$HERE/UICheck.swift" "$HERE/Play.swift" "$HERE/MapObjects.swift" "$HERE/MapObjectsCheck.swift" "$HERE/Scripts.swift" "$HERE/ScriptsCheck.swift" "$HERE/Triggers.swift" "$HERE/TriggerSyntax.swift" "$HERE/TriggersCheck.swift" "$HERE/TriggerColorsCheck.swift" "$HERE/PolygonTriggers.swift" "$HERE/PolygonTriggersCheck.swift" "$HERE/WaterCheck.swift" "$HERE/HeightsCheck.swift" "$HERE/Textures.swift" "$HERE/TexturesCheck.swift" "$HERE/PassabilityCheck.swift" "$HERE/MapProperties.swift" "$HERE/NewMap.swift" "$HERE/NewMapCheck.swift" "$HERE/MapPropertiesCheck.swift" \
    -L "$CORE_BUILD/lib" -lend_editor_core -lend_map -lend_triggers -lend_model -lhv_static -lend_sqlite3 -lz -lc++ -framework Security -framework CoreFoundation \
    -o "$APP/Contents/MacOS/END Editor"

# The pinned SQLite is inside the binary, the system's libsqlite3 is not linked.
BIN="$APP/Contents/MacOS/END Editor"
if grep -q libsqlite3 <<<"$(otool -L "$BIN")"; then
    echo "error: $BIN links the system libsqlite3" >&2; exit 1
fi
if ! grep -q ' T _sqlite3_libversion$' <<<"$(nm -U "$BIN")"; then
    echo "error: $BIN does not contain the pinned SQLite" >&2; exit 1
fi

cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>END Editor</string>
    <key>CFBundleExecutable</key><string>END Editor</string>
    <key>CFBundleIdentifier</key><string>studio.fnc.end-editor</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>0.1.0</string>
    <key>LSMinimumSystemVersion</key><string>14.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
codesign --force --sign - "$APP" >/dev/null
echo "built: $APP"
