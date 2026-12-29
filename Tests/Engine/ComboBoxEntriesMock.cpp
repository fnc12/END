// Copyright 2026 fnc12. GNU General Public License v3 or later.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "ComboBoxEntriesMock.h"

bool ComboBoxEntriesMock::isPickable() const {
    this->calls.push_back(IsPickableCall{});
    return this->pickable;
}

Int ComboBoxEntriesMock::length() const {
    this->calls.push_back(LengthCall{});
    return this->entryCount;
}

Int ComboBoxEntriesMock::selectedIndex() const {
    this->calls.push_back(SelectedIndexCall{});
    return this->selected;
}

void ComboBoxEntriesMock::pick(Int index) {
    this->calls.push_back(PickCall{index});
    this->selected = index;
}
