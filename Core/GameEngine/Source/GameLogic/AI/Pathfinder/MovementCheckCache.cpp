/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// Standalone (no PreRTS.h, no engine objects), so the unit tests build it too (Tests/Catch2/movement_check_cache_tests.cpp).
#include "GameLogic/Pathfinder/MovementCheckCache.h"

#include <algorithm>

void MovementCheckCache::reset()
{
	std::vector<MovementCheckCacheEntry>().swap(this->entries);
	this->extent = {};
	this->generation = 0;
}

void MovementCheckCache::beginSearch(const IRegion2D& extent)
{
	const Bool sameExtent = this->extent.lo.x == extent.lo.x && this->extent.lo.y == extent.lo.y &&
		this->extent.hi.x == extent.hi.x && this->extent.hi.y == extent.hi.y;
	if (!sameExtent || this->entries.empty()) {
		this->extent = extent;
		const Int width = extent.hi.x - extent.lo.x + 1;
		const Int height = extent.hi.y - extent.lo.y + 1;
		this->entries.assign(width > 0 && height > 0 ? static_cast<size_t>(width) * static_cast<size_t>(height) : 0, MovementCheckCacheEntry{});
		this->generation = 0;
	}
	this->endSearch();
}

void MovementCheckCache::endSearch()
{
	++this->generation;
	if (this->generation == 0) {
		// The counter went round: an old entry could carry the new generation.
		this->forgetAll();
	}
}

Bool MovementCheckCache::lookUp(ObjectID objectID, ObjectID ignoredObstacleID, TCheckMovementInfo& movementInfo, Bool& canMove) const
{
	const Int index = this->entryIndex(movementInfo.cell);
	if (index < 0) {
		return false;
	}
	const MovementCheckCacheEntry& entry = this->entries.at(static_cast<size_t>(index));
	const TCheckMovementInfo& asked = entry.movementInfo;
	if (entry.generation != this->generation || entry.objectID != objectID || entry.ignoredObstacleID != ignoredObstacleID ||
		asked.cell.x != movementInfo.cell.x || asked.cell.y != movementInfo.cell.y || asked.layer != movementInfo.layer ||
		asked.radius != movementInfo.radius || asked.centerInCell != movementInfo.centerInCell ||
		asked.considerTransient != movementInfo.considerTransient || asked.acceptableSurfaces != movementInfo.acceptableSurfaces) {
		return false;
	}
	movementInfo.allyFixedCount = asked.allyFixedCount;
	movementInfo.enemyFixed = asked.enemyFixed;
	movementInfo.allyMoving = asked.allyMoving;
	movementInfo.allyGoal = asked.allyGoal;
	canMove = entry.canMove;
	return true;
}

void MovementCheckCache::remember(ObjectID objectID, ObjectID ignoredObstacleID, const TCheckMovementInfo& movementInfo, Bool canMove)
{
	const Int index = this->entryIndex(movementInfo.cell);
	if (index < 0) {
		return;
	}
	MovementCheckCacheEntry& entry = this->entries.at(static_cast<size_t>(index));
	entry.generation = this->generation;
	entry.objectID = objectID;
	entry.ignoredObstacleID = ignoredObstacleID;
	entry.movementInfo = movementInfo;
	entry.canMove = canMove;
}

Int MovementCheckCache::entryIndex(const ICoord2D& cell) const
{
	if (this->entries.empty() || cell.x < this->extent.lo.x || cell.x > this->extent.hi.x ||
		cell.y < this->extent.lo.y || cell.y > this->extent.hi.y) {
		return -1;
	}
	const Int height = this->extent.hi.y - this->extent.lo.y + 1;
	return (cell.x - this->extent.lo.x) * height + (cell.y - this->extent.lo.y);
}

void MovementCheckCache::forgetAll()
{
	std::fill(this->entries.begin(), this->entries.end(), MovementCheckCacheEntry{});
	this->generation = 1;
}
