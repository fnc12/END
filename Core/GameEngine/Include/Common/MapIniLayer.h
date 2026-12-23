#pragma once

#include <optional>
#include <utility>
#include <vector>

// The map INI layer of one store (END-SANDWORM-PLAN.md 3.6). A map's INI (an override load,
// INI_LOAD_CREATE_OVERRIDES) defines or redefines entries of the game's stores as the game's own INI does; the layer
// keeps each entry as it was before the map first changed it (a copy, or "absent") and puts them back when the game ends
// (MapIniLayerStore::restoreMapIniLayer, from GameLogic::reset), so the next map starts from the game's own data. A store
// plugs in with a member of this type over its container of entries by name: keep() before a map's block writes an
// entry, restore() at the end of the game.
// Entries is a map container (key_type, mapped_type, find, erase, insert). An entry that existed is restored in place
// (assigned), so the pointers other data keeps to it (an object's armor set to its ArmorTemplate) stay valid; one the
// map added is erased.
template <typename Entries>
class MapIniLayer {
  public:
    using Key = typename Entries::key_type;
    using Entry = typename Entries::mapped_type;

    // Called before a map's block writes the entry of this key: the first time in the game, the entry is kept as it is.
    void keep(const Entries& entries, const Key& key);

    // Every kept entry back as it was, the last kept first; the layer is empty after it.
    void restore(Entries& entries);

    // Whether the map changed nothing in the store (yet).
    bool isEmpty() const;

  private:
    struct KeptEntry {
        Key key;
        std::optional<Entry> original;  // empty: the map added the entry
    };

    std::vector<KeptEntry> keptEntries;
};

template <typename Entries>
void MapIniLayer<Entries>::keep(const Entries& entries, const Key& key) {
    for (const KeptEntry& keptEntry: this->keptEntries) {
        if (keptEntry.key == key) {
            return;
        }
    }
    KeptEntry keptEntry{key, std::nullopt};
    if (const auto found = entries.find(key); found != entries.end()) {
        keptEntry.original = found->second;
    }
    this->keptEntries.push_back(std::move(keptEntry));
}

template <typename Entries>
void MapIniLayer<Entries>::restore(Entries& entries) {
    for (auto keptEntry = this->keptEntries.rbegin(); keptEntry != this->keptEntries.rend(); ++keptEntry) {
        if (!keptEntry->original.has_value()) {
            entries.erase(keptEntry->key);
        } else if (const auto found = entries.find(keptEntry->key); found != entries.end()) {
            found->second = *keptEntry->original;
        } else {
            entries.insert(std::make_pair(keptEntry->key, *keptEntry->original));
        }
    }
    this->keptEntries.clear();
}

template <typename Entries>
bool MapIniLayer<Entries>::isEmpty() const {
    return this->keptEntries.empty();
}
