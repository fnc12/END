/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// ObjectPoolClass (WWLib mempool.h): blocks of objects handed out one by one. Each block starts with the link to the
// previous block, a pointer, and the objects follow it. The objects used to start one uint32 after the block's start:
// on 64-bit the first object covered the upper half of the link, so filling it broke the list of blocks, which the
// pool's destructor walks to free them (AutoPoolClass<MultiListNodeClass,256>::Allocator crashed at every exit).
// One test case per function of the pool.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <vector>

#include "TestableObjectPool.h"

namespace {

    struct PoolEntry {
        std::array<std::uint8_t, 16> bytes{};
    };

    constexpr int poolBlockSize = 4;

}  // namespace

TEST_CASE("ObjectPoolClass", "[Allocate_Object_Memory]") {
    TestableObjectPool<PoolEntry, poolBlockSize> objectPool;
    std::vector<PoolEntry*> firstBlockEntries;
    for (int entryIndex = 0; entryIndex < poolBlockSize; ++entryIndex) {
        firstBlockEntries.push_back(objectPool.Allocate_Object());
    }
    const void* const firstBlock = objectPool.newestBlock();
    REQUIRE(firstBlock != nullptr);
    const std::uintptr_t firstBlockStart = reinterpret_cast<std::uintptr_t>(firstBlock);
    const std::uintptr_t firstBlockEnd = firstBlockStart + sizeof(PoolEntry) * poolBlockSize + sizeof(uint32*);

    SECTION("the objects of a block start after its link and end inside it") {
        for (PoolEntry* const poolEntry: firstBlockEntries) {
            const std::uintptr_t entryStart = reinterpret_cast<std::uintptr_t>(poolEntry);
            CHECK(entryStart >= firstBlockStart + sizeof(uint32*));
            CHECK(entryStart + sizeof(PoolEntry) <= firstBlockEnd);
            CHECK(entryStart % alignof(void*) == 0);
        }
    }

    SECTION("filling every object keeps the links of the blocks") {
        PoolEntry* const secondBlockEntry = objectPool.Allocate_Object();
        const void* const secondBlock = objectPool.newestBlock();
        REQUIRE(secondBlock != firstBlock);
        firstBlockEntries.push_back(secondBlockEntry);
        for (PoolEntry* const poolEntry: firstBlockEntries) {
            poolEntry->bytes.fill(0xFF);
        }

        CHECK(TestableObjectPool<PoolEntry, poolBlockSize>::previousBlock(secondBlock) == firstBlock);
        CHECK(TestableObjectPool<PoolEntry, poolBlockSize>::previousBlock(firstBlock) == nullptr);
    }

    for (PoolEntry* const poolEntry: firstBlockEntries) {
        objectPool.Free_Object(poolEntry);
    }
}
