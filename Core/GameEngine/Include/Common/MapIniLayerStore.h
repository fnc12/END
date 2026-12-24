#pragma once

// A store a map's INI may change for one game (END-SANDWORM-PLAN.md 3.6): it keeps what the map changed in its
// MapIniLayer and gives the game's own entries back when the game ends. GameLogic::reset calls every such store
// (GameLogic::mapIniLayerStores). Objects are not one: a map's Object block makes an override of the game's template
// (ThingFactory::newOverride), which ThingFactory::reset deletes, AddModule / ReplaceModule / RemoveModule included.
class MapIniLayerStore {
  public:
    virtual ~MapIniLayerStore() = default;

    // Every entry the map's INI changed back as the game's INI made it; one the map added is gone.
    virtual void restoreMapIniLayer() = 0;
};
