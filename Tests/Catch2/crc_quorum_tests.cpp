// GeneralsX @feature fnc12 13/12/2026 Whether a frame's CRCs are enough to compare (GameLogic/CRCQuorum.h): a dedicated
// host need not send one, everybody else must.
#include <catch2/catch_all.hpp>

#include "GameLogic/CRCQuorum.h"

TEST_CASE("crc quorum: an ordinary game needs a CRC from every connected slot")
{
	const CRCQuorum quorum;
	CHECK(quorum.isMet(2, 2, false, false));
	CHECK_FALSE(quorum.isMet(2, 1, false, false));
	CHECK_FALSE(quorum.isMet(4, 3, false, false));
	CHECK(quorum.required(4, false, false) == 4);
}

TEST_CASE("crc quorum: a dedicated host that sends no CRC is not waited for")
{
	const CRCQuorum quorum;
	// the host and one person: the person's CRC alone is enough
	CHECK(quorum.isMet(2, 1, true, false));
	CHECK(quorum.required(2, true, false) == 1);
	// the host and three people: all three still needed
	CHECK(quorum.isMet(4, 3, true, false));
	CHECK_FALSE(quorum.isMet(4, 2, true, false));
}

TEST_CASE("crc quorum: a dedicated host that sends its CRC is counted like anybody")
{
	const CRCQuorum quorum;
	CHECK(quorum.isMet(2, 2, true, true));
	CHECK(quorum.required(3, true, true) == 3);
	// the host's CRC does not stand in for a person's missing one
	CHECK_FALSE(quorum.isMet(3, 2, true, true));
}
