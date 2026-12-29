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

#pragma once

#include "WWLib/mempool.h"

// A real ObjectPoolClass that shows where its newest block of objects starts, so a test can check the block's layout:
// the link to the previous block first, then the objects.
template<class T, int BLOCK_SIZE>
class TestableObjectPool final : public ObjectPoolClass<T, BLOCK_SIZE> {
  public:
    // The start of the newest block (its link to the previous block), or nullptr before the first allocation.
    const void* newestBlock() const {
        return this->BlockListHead;
    }

    // The block before the given one, read from the given block's link.
    static const void* previousBlock(const void* block) {
        return *static_cast<const void* const*>(block);
    }
};
