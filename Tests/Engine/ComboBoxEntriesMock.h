// Copyright 2026 fnc12. GNU General Public License v3 or later.
#pragma once

#include "GameClient/ComboBoxEntries.h"

#include <variant>
#include <vector>

// ComboBoxEntries for the tests: records every call in `calls` and answers from the public fields; pick selects the
// entry (and nothing else: no window, no GCM_SELECTED).
class ComboBoxEntriesMock final : public ComboBoxEntries {
  public:
    struct IsPickableCall {
        bool operator==(const IsPickableCall&) const = default;
    };

    struct LengthCall {
        bool operator==(const LengthCall&) const = default;
    };

    struct SelectedIndexCall {
        bool operator==(const SelectedIndexCall&) const = default;
    };

    struct PickCall {
        Int index = 0;

        bool operator==(const PickCall&) const = default;
    };

    using Call = std::variant<IsPickableCall, LengthCall, SelectedIndexCall, PickCall>;

    // The calls in the order they were made; the getters are const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    bool pickable = true;
    Int entryCount = 0;
    Int selected = -1;

    bool isPickable() const override;

    Int length() const override;

    Int selectedIndex() const override;

    void pick(Int index) override;
};
