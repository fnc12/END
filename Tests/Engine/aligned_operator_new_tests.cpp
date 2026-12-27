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


#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <cstdint>
#include <new>

// The global aligned operator new of GameMemory.cpp (outside Windows), which the engine's libraries link into this
// program as into the game. Libraries ask it for any power of two: LLVM (in Mesa's lavapipe Vulkan driver) asks for 1,
// 2 and 4, which posix_memalign refuses below the size of a pointer.
TEST_CASE("operator new", "[operator new]") {
    const std::size_t alignment = GENERATE(1, 2, 4, 8, 16, 64, 4096);
    const std::size_t size = GENERATE(0, 1, 3, 24, 1000);
    INFO("alignment " << alignment << ", size " << size);

    SECTION("a single object") {
        void* const memory = ::operator new(size, std::align_val_t(alignment));
        REQUIRE(memory != nullptr);
        REQUIRE(reinterpret_cast<std::uintptr_t>(memory) % alignment == 0);
        ::operator delete(memory, std::align_val_t(alignment));
    }
    SECTION("an array") {
        void* const memory = ::operator new[](size, std::align_val_t(alignment));
        REQUIRE(memory != nullptr);
        REQUIRE(reinterpret_cast<std::uintptr_t>(memory) % alignment == 0);
        ::operator delete[](memory, size, std::align_val_t(alignment));
    }
    SECTION("without exceptions") {
        void* const memory = ::operator new(size, std::align_val_t(alignment), std::nothrow);
        REQUIRE(memory != nullptr);
        REQUIRE(reinterpret_cast<std::uintptr_t>(memory) % alignment == 0);
        ::operator delete(memory, std::align_val_t(alignment));
    }
}
