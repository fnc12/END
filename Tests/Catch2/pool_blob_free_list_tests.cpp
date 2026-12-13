// GeneralsX @tweak fnc12 13/12/2026 A memory pool blob's free blocks without touching the never used ones
// (Core/GameEngine/Include/Common/PoolBlobFreeList.h): every allocation must get the block EA's list gave.
#include <catch2/catch_all.hpp>

#include <cstdint>
#include <random>
#include <vector>

#include "Common/PoolBlobFreeList.h"

namespace
{
	// A block's header as far as the free list cares: the link to the next free block.
	struct FakeBlock
	{
		FakeBlock *nextFreeBlock;
		FakeBlock *getNextFreeBlock() { return nextFreeBlock; }
		void setNextFreeBlock(FakeBlock *block) { nextFreeBlock = block; }
	};

	constexpr int rawBlockSize = 48;	// a header and its user data: more than sizeof(FakeBlock)

	// EA's MemoryPoolBlob: all the blocks linked in address order when the blob is made, taken from the front,
	// freed blocks put back in front.
	class EagerFreeList
	{
	public:
		EagerFreeList(char *blockData, int blockCount)
		{
			for (int i = 0; i < blockCount; ++i)
			{
				FakeBlock *block = reinterpret_cast<FakeBlock *>(blockData + i * rawBlockSize);
				block->setNextFreeBlock(i + 1 < blockCount ? reinterpret_cast<FakeBlock *>(blockData + (i + 1) * rawBlockSize) : nullptr);
			}
			m_firstFreeBlock = blockCount > 0 ? reinterpret_cast<FakeBlock *>(blockData) : nullptr;
		}
		bool hasFreeBlock() const { return m_firstFreeBlock != nullptr; }
		FakeBlock *take()
		{
			FakeBlock *block = m_firstFreeBlock;
			m_firstFreeBlock = block->getNextFreeBlock();
			return block;
		}
		void give(FakeBlock *block)
		{
			block->setNextFreeBlock(m_firstFreeBlock);
			m_firstFreeBlock = block;
		}

	private:
		FakeBlock *m_firstFreeBlock;
	};

	struct Blob
	{
		explicit Blob(int blockCount) : bytes(static_cast<size_t>(blockCount) * rawBlockSize, 0) {}
		char *data() { return bytes.data(); }
		std::vector<char> bytes;
	};
}

TEST_CASE("PoolBlobFreeList: a new blob hands out its blocks in address order, each on its first use")
{
	Blob blob(4);
	PoolBlobFreeList<FakeBlock> freeList;
	freeList.reset(blob.data(), rawBlockSize, 4);
	for (int i = 0; i < 4; ++i)
	{
		REQUIRE(freeList.hasFreeBlock());
		bool firstUse = false;
		CHECK(reinterpret_cast<char *>(freeList.take(firstUse)) == blob.data() + i * rawBlockSize);
		CHECK(firstUse);
	}
	CHECK_FALSE(freeList.hasFreeBlock());
}

TEST_CASE("PoolBlobFreeList: freed blocks come back first, the last freed first, then the never used ones")
{
	Blob blob(4);
	PoolBlobFreeList<FakeBlock> freeList;
	freeList.reset(blob.data(), rawBlockSize, 4);
	bool firstUse = false;
	FakeBlock *first = freeList.take(firstUse);
	FakeBlock *second = freeList.take(firstUse);
	freeList.give(first);
	freeList.give(second);
	CHECK(freeList.take(firstUse) == second);
	CHECK_FALSE(firstUse);
	CHECK(freeList.take(firstUse) == first);
	CHECK_FALSE(firstUse);
	CHECK(reinterpret_cast<char *>(freeList.take(firstUse)) == blob.data() + 2 * rawBlockSize);
	CHECK(firstUse);
}

TEST_CASE("PoolBlobFreeList: the blocks never handed out are never written")
{
	Blob blob(64);
	PoolBlobFreeList<FakeBlock> freeList;
	freeList.reset(blob.data(), rawBlockSize, 64);
	bool firstUse = false;
	FakeBlock *block = freeList.take(firstUse);
	freeList.give(block);
	freeList.take(firstUse);
	for (size_t i = rawBlockSize; i < blob.bytes.size(); ++i)
	{
		REQUIRE(blob.bytes[i] == 0);
	}
}

TEST_CASE("PoolBlobFreeList: any sequence of allocations and frees gets the blocks EA's list gave")
{
	constexpr int blockCount = 200;
	for (std::uint32_t seed = 1; seed <= 20; ++seed)
	{
		INFO("seed " << seed);
		Blob eagerBlob(blockCount);
		Blob lazyBlob(blockCount);
		EagerFreeList eager(eagerBlob.data(), blockCount);
		PoolBlobFreeList<FakeBlock> lazy;
		lazy.reset(lazyBlob.data(), rawBlockSize, blockCount);
		std::vector<int> used;	// block indexes, the same in both blobs
		std::mt19937 random(seed);
		for (int step = 0; step < 5000; ++step)
		{
			REQUIRE(eager.hasFreeBlock() == lazy.hasFreeBlock());
			const bool allocate = eager.hasFreeBlock() && (used.empty() || random() % 100 < 55);
			if (allocate)
			{
				bool firstUse = false;
				const long eagerIndex = (reinterpret_cast<char *>(eager.take()) - eagerBlob.data()) / rawBlockSize;
				const long lazyIndex = (reinterpret_cast<char *>(lazy.take(firstUse)) - lazyBlob.data()) / rawBlockSize;
				REQUIRE(eagerIndex == lazyIndex);
				used.push_back(static_cast<int>(eagerIndex));
			}
			else
			{
				const size_t which = random() % used.size();
				const int index = used[which];
				used.erase(used.begin() + static_cast<long>(which));
				eager.give(reinterpret_cast<FakeBlock *>(eagerBlob.data() + index * rawBlockSize));
				lazy.give(reinterpret_cast<FakeBlock *>(lazyBlob.data() + index * rawBlockSize));
			}
		}
	}
}
