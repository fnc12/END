#include "core/store_changes.h"

namespace end_editor::client {

    bool StoreChanges::empty() const {
        return !this->status && !this->gameData && !this->maps && !this->objectsData && !this->openedMap &&
               !this->mapProgress && !this->mapEditState && !this->mapObjectsChange && !this->polygonTriggersChange &&
               !this->terrainChange && !this->mapModelsChange && !this->editorChange && !this->playRow &&
               !this->previewChange && !this->terrainTextures && !this->textureUsage && !this->polygonTriggerTerms &&
               !this->editorTerms && !this->mapProperties && !this->mapTriggers;
    }
}
