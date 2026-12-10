#include "model/change_set.h"

#include <catch2/catch_test_macros.hpp>

using namespace end_editor::client;

TEST_CASE("a change set holds the changes added to it", "[changes]") {
    ChangeSet changeSet;
    CHECK(changeSet.empty());
    changeSet.add(Change::map).add(Change::textures);
    CHECK(changeSet.has(Change::map));
    CHECK(changeSet.has(Change::textures));
    CHECK_FALSE(changeSet.has(Change::status));
    CHECK(changeSet.any({Change::status, Change::textures}));
    CHECK_FALSE(changeSet.any({Change::status, Change::play}));
    ChangeSet other{Change::status};
    changeSet.add(other);
    CHECK(changeSet.has(Change::status));
    CHECK(changeSet == ChangeSet{Change::map, Change::textures, Change::status});
}
