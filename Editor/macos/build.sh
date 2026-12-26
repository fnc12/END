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
# The oldest macOS the editor runs on (LSMinimumSystemVersion below): the core, its libraries and the Swift client
# are built for it, and every Mach-O in the app is checked against it at the end.
MACOS_MINIMUM="14.0"

cmake -S "$HERE/../core" -B "$CORE_BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET="$MACOS_MINIMUM" \
    -DEND_EDITOR_BUILD_TESTS=OFF -DEND_EDITOR_BUILD_CLI=OFF >/dev/null
cmake --build "$CORE_BUILD" --target end_editor_core end_map end_triggers end_model end_sqlite3

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
# The editor's icon (Editor/icons: the blueprint with the END shield): Finder, the Dock, the About window.
cp "$HERE/../icons/end-editor.icns" "$APP/Contents/Resources/end-editor.icns"
swiftc -O -parse-as-library -target "arm64-apple-macos$MACOS_MINIMUM" \
    -import-objc-header "$HERE/bridge.h" \
    -I "$HERE/../core/include" -I "$CORE_BUILD/include" \
    "$HERE/Main.swift" "$HERE/CoreQueue.swift" "$HERE/ModelPreview.swift" "$HERE/GifExport.swift" "$HERE/Model/MapListItem.swift" "$HERE/Model/MapObjectItem.swift" "$HERE/Model/StartLabel.swift" "$HERE/Model/MapLink.swift" "$HERE/Model/MapEditState.swift" "$HERE/Model/HeightToolSettings.swift" "$HERE/Model/MapEditorState.swift" "$HERE/Model/MapGesture.swift" "$HERE/Model/BrushFeedback.swift" "$HERE/Model/CellOutline.swift" "$HERE/Model/MapOverlay.swift" "$HERE/Model/RoadTypeItem.swift" "$HERE/Model/MapPlayer.swift" "$HERE/Model/MapObjectProperty.swift" "$HERE/Model/MapModelPart.swift" "$HERE/Model/MapModelData.swift" "$HERE/Model/TerrainChunk.swift" "$HERE/Model/MapScene.swift" "$HERE/Rendering/MapViewState.swift" "$HERE/Rendering/MapRenderer.swift" "$HERE/Rendering/MapShaders.swift" "$HERE/Rendering/MapUniforms.swift" "$HERE/Rendering/PartUniforms.swift" "$HERE/Rendering/Instance.swift" "$HERE/Rendering/MapMTKView.swift" "$HERE/Rendering/MapMetalView.swift" "$HERE/Views/MapLoading.swift" "$HERE/Views/MapPane.swift" "$HERE/Views/MapScreen.swift" "$HERE/Views/PlacementBar.swift" "$HERE/Views/HeightToolOptions.swift" "$HERE/Views/PlacementToolRowLayout.swift" "$HERE/Views/TemplatePicker.swift" "$HERE/Views/CommitField.swift" "$HERE/Views/MapObjectInspector.swift" "$HERE/Views/SelectionForm.swift" "$HERE/Views/MapBrowser.swift" "$HERE/PerfHarness.swift" "$HERE/UICheck.swift" "$HERE/Play.swift" "$HERE/MapObjects.swift" "$HERE/MapObjectsCheck.swift" "$HERE/Scripts.swift" "$HERE/ScriptsCheck.swift" "$HERE/Triggers.swift" "$HERE/TriggerSyntax.swift" "$HERE/TriggersCheck.swift" "$HERE/TriggerColorsCheck.swift" "$HERE/PolygonTriggers.swift" "$HERE/PolygonTriggersCheck.swift" "$HERE/WaterCheck.swift" "$HERE/HeightsCheck.swift" "$HERE/Textures.swift" "$HERE/TexturesCheck.swift" "$HERE/PassabilityCheck.swift" "$HERE/MapProperties.swift" "$HERE/NewMap.swift" "$HERE/NewMapCheck.swift" "$HERE/MapPropertiesCheck.swift" "$HERE/Model/EditorModelSideChoices.swift" "$HERE/Views/MapSideFilter.swift" "$HERE/Views/ObjectForSidePicker.swift" "$HERE/Model/MapSlotRule.swift" "$HERE/Model/MapSlotRulesData.swift" "$HERE/Model/StoreReaderSlotRules.swift" "$HERE/Views/MapSlotRuleRow.swift" "$HERE/Views/MapSlotRulesSection.swift" \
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

cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>END Editor</string>
    <key>CFBundleExecutable</key><string>END Editor</string>
    <key>CFBundleIdentifier</key><string>studio.fnc.end-editor</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleIconFile</key><string>end-editor</string>
    <key>CFBundleShortVersionString</key><string>0.1.0</string>
    <key>LSMinimumSystemVersion</key><string>$MACOS_MINIMUM</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
# Every Mach-O in the app is built for MACOS_MINIMUM or older (LC_BUILD_VERSION minos).
too_new=""
while IFS= read -r -d '' file; do
    file -b "$file" | grep -q Mach-O || continue
    minos="$(otool -l "$file" | awk '$1 == "minos" { print $2; exit }')"
    if [[ -z "$minos" ]] || [[ "$(printf '%s\n%s\n' "$minos" "$MACOS_MINIMUM" | sort -V | tail -1)" != "$MACOS_MINIMUM" ]]; then
        too_new+="  ${file#"$APP"/} (minos ${minos:-none})"$'\n'
    fi
done < <(find "$APP" -type f -print0)
if [[ -n "$too_new" ]]; then
    printf 'error: Mach-O files in %s need a macOS newer than %s:\n%s' "$APP" "$MACOS_MINIMUM" "$too_new" >&2; exit 1
fi
codesign --force --sign - "$APP" >/dev/null
echo "built: $APP"
