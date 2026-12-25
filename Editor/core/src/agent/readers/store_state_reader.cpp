#include "agent/readers/store_state_reader.h"

namespace end_editor::agent {

    StoreStateReader::StoreStateReader(Storage& storage) : storage(storage) {}

    EditorState StoreStateReader::editorState() const {
        using namespace sqlite_orm;
        EditorState editorState;
        if (const auto statusRow = this->storage.get_pointer<StatusRow>(1)) {
            editorState.statusState = StatusState{statusRow->state,
                                                  statusRow->message,
                                                  statusRow->gameDir,
                                                  statusRow->objectCount,
                                                  statusRow->revision};
        }
        // The map row without its blobs (heights, lighting).
        for (auto& [path,
                    name,
                    state,
                    message,
                    progress,
                    width,
                    height,
                    objectCount,
                    modelCount,
                    modelsLoaded,
                    objectRevision,
                    undoCount,
                    redoCount,
                    edited,
                    lastObject,
                    editMessage,
                    savedPath,
                    saveConflict,
                    polygonRevision,
                    polygonCount,
                    lastPolygon]: this->storage.select(columns(&MapRow::path,
                                                               &MapRow::name,
                                                               &MapRow::state,
                                                               &MapRow::message,
                                                               &MapRow::progress,
                                                               &MapRow::width,
                                                               &MapRow::height,
                                                               &MapRow::objectCount,
                                                               &MapRow::modelCount,
                                                               &MapRow::modelsLoaded,
                                                               &MapRow::objectRevision,
                                                               &MapRow::undoCount,
                                                               &MapRow::redoCount,
                                                               &MapRow::edited,
                                                               &MapRow::lastObject,
                                                               &MapRow::editMessage,
                                                               &MapRow::savedPath,
                                                               &MapRow::saveConflict,
                                                               &MapRow::polygonRevision,
                                                               &MapRow::polygonCount,
                                                               &MapRow::lastPolygon),
                                                       where(c(&MapRow::id) == 1),
                                                       limit(1))) {
            editorState.mapState = MapState{std::move(path),
                                            std::move(name),
                                            std::move(state),
                                            std::move(message),
                                            progress,
                                            width,
                                            height,
                                            objectCount,
                                            modelCount,
                                            modelsLoaded,
                                            objectRevision,
                                            undoCount,
                                            redoCount,
                                            edited,
                                            lastObject,
                                            std::move(editMessage),
                                            std::move(savedPath),
                                            std::move(saveConflict),
                                            polygonRevision,
                                            polygonCount,
                                            lastPolygon};
        }
        if (const auto mapEditorRow = this->storage.get_pointer<MapEditorRow>(1)) {
            editorState.mapEditorState = MapEditorState{mapEditorRow->tool,
                                                        mapEditorRow->templateName,
                                                        mapEditorRow->roadType,
                                                        mapEditorRow->team,
                                                        mapEditorRow->angle,
                                                        mapEditorRow->picker,
                                                        mapEditorRow->pending,
                                                        mapEditorRow->note,
                                                        mapEditorRow->noteKind,
                                                        mapEditorRow->noteSerial,
                                                        mapEditorRow->selectionCount,
                                                        mapEditorRow->clipboardCount,
                                                        mapEditorRow->polygonsShown,
                                                        mapEditorRow->polygonsVisible,
                                                        std::nullopt,
                                                        mapEditorRow->polygonPoint,
                                                        mapEditorRow->draftCount,
                                                        mapEditorRow->waterAreasVisible,
                                                        mapEditorRow->waterMode,
                                                        mapEditorRow->waterHeight,
                                                        mapEditorRow->brushShape,
                                                        mapEditorRow->brushWidth,
                                                        mapEditorRow->brushFeather,
                                                        mapEditorRow->heightStrength,
                                                        mapEditorRow->heightTarget,
                                                        mapEditorRow->smoothRate,
                                                        mapEditorRow->smoothRadius,
                                                        mapEditorRow->rampWidth,
                                                        mapEditorRow->texture,
                                                        mapEditorRow->passabilityMode,
                                                        mapEditorRow->passabilityShown,
                                                        mapEditorRow->passabilityVisible,
                                                        mapEditorRow->sideShown};
            if (mapEditorRow->polygonSelected) {
                editorState.mapEditorState->polygon = mapEditorRow->polygon;
            }
        }
        // The preview's model row without its pose.
        for (auto& [name, state, message, animation]:
             this->storage.select(columns(&ModelRow::name, &ModelRow::state, &ModelRow::message, &ModelRow::animation),
                                  where(c(&ModelRow::id) == 1),
                                  limit(1))) {
            editorState.modelState =
                ModelState{std::move(name), std::move(state), std::move(message), std::move(animation)};
        }
        if (const auto playRow = this->storage.get_pointer<PlayRow>(1)) {
            editorState.playState =
                PlayState{playRow->state, playRow->message, playRow->mapPath, playRow->exitCode, playRow->runs};
        }
        return editorState;
    }
}
