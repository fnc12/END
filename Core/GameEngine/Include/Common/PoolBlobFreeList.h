/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @tweak fnc12 13/12/2026 The free blocks of a memory pool blob (GameMemory.cpp's MemoryPoolBlob), without
// writing every block when the blob is made.
//
// EA's blob linked all its blocks into one free list when it was made: every page of the blob was written at once,
// so a pool's whole initial size (the DMA's 600000 small blocks, 14000 meshes, ...) was resident memory from the
// first allocation, used or not. Here the blocks never handed out stay untouched at the end of the blob and are
// handed out in address order once the freed blocks are used up. That is exactly the order of EA's list: it always
// was the freed blocks (last freed first) followed by the never used ones in address order, so every allocation gets
// the same block as before (the simulation may depend on the order of addresses: maps keyed by pointers).
// Standalone (no engine types): Tests/Catch2/pool_blob_free_list_tests.cpp.
//
// Block needs getNextFreeBlock() and setNextFreeBlock(Block *).

#pragma once

template <typename Block>
class PoolBlobFreeList
{
public:
	// All blockCount blocks of rawBlockSize bytes from blockData are free and were never used.
	void reset(char *blockData, int rawBlockSize, int blockCount)
	{
		m_firstFreeBlock = nullptr;
		m_nextUntouchedBlock = blockData;
		m_rawBlockSize = rawBlockSize;
		m_untouchedBlockCount = blockCount;
	}

	bool hasFreeBlock() const
	{
		return m_firstFreeBlock != nullptr || m_untouchedBlockCount > 0;
	}

	// The block to hand out (there must be one): the last freed block, else the next never used one, for which
	// firstUse is set (its header was never written).
	Block *take(bool &firstUse)
	{
		if (m_firstFreeBlock != nullptr)
		{
			Block *block = m_firstFreeBlock;
			m_firstFreeBlock = block->getNextFreeBlock();
			firstUse = false;
			return block;
		}
		Block *block = reinterpret_cast<Block *>(m_nextUntouchedBlock);
		m_nextUntouchedBlock += m_rawBlockSize;
		--m_untouchedBlockCount;
		firstUse = true;
		return block;
	}

	// A block handed out before is free again.
	void give(Block *block)
	{
		block->setNextFreeBlock(m_firstFreeBlock);
		m_firstFreeBlock = block;
	}

private:
	Block *m_firstFreeBlock = nullptr;	///< the freed blocks, the last freed first
	char *m_nextUntouchedBlock = nullptr;	///< the first block never handed out (they follow it in address order)
	int m_rawBlockSize = 0;
	int m_untouchedBlockCount = 0;
};
