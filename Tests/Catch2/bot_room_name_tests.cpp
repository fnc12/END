// GeneralsX @feature fnc12 12/12/2026 The END bot host's lobby name, "[BOT] <map> <difficulty>" within the lobby's
// player name length (Common/BotRoomName.h).
#include <catch2/catch_all.hpp>

#include "Common/BotRoomName.h"

TEST_CASE("bot room name: the map and the difficulty after the bot mark")
{
	const BotRoomName botRoomName;
	CHECK(botRoomName.make("Tournament Desert", "hard", 40) == "[BOT] Tournament Desert hard");
	CHECK(botRoomName.make("Alpine Assault", "easy;hard", 40) == "[BOT] Alpine Assault easy+hard");
	CHECK(botRoomName.make("Alpine Assault", "", 40) == "[BOT] Alpine Assault");
	CHECK(botRoomName.make("", "medium", 40) == "[BOT] medium");
}

TEST_CASE("bot room name: a long map name keeps its last words that fit, not a joining word")
{
	const BotRoomName botRoomName;
	// The lobby's player name is 20 characters.
	CHECK(botRoomName.make("Straight to Hormuz", "hard", 20) == "[BOT] Hormuz hard");
	CHECK(botRoomName.make("Straight to Hormuz", "medium", 20) == "[BOT] Hormuz medium");
	CHECK(botRoomName.make("Tournament Desert", "hard", 20) == "[BOT] Desert hard");
	CHECK(botRoomName.make("Straight to Hormuz", "hard", 40) == "[BOT] Straight to Hormuz hard");
}

TEST_CASE("bot room name: the map list's player count after the name is dropped")
{
	const BotRoomName botRoomName;
	// MapCache::mapDisplayName gives "Straight to Hormuz (4)".
	CHECK(botRoomName.make("Straight to Hormuz (4)", "hard", 20) == "[BOT] Hormuz hard");
	CHECK(botRoomName.make("Tournament Desert (2)", "easy", 40) == "[BOT] Tournament Desert easy");
	CHECK(botRoomName.isPlayerCount("(8)"));
	CHECK(botRoomName.isPlayerCount("(12)"));
	CHECK_FALSE(botRoomName.isPlayerCount("()"));
	CHECK_FALSE(botRoomName.isPlayerCount("(x)"));
	CHECK_FALSE(botRoomName.isPlayerCount("Desert"));
	// A name that is only a number in brackets stays.
	CHECK(botRoomName.make("(2)", "hard", 20) == "[BOT] (2) hard");
}

TEST_CASE("bot room name: a single word too long is cut, never past the limit")
{
	const BotRoomName botRoomName;
	CHECK(botRoomName.make("Supercalifragilistic", "hard", 20) == "[BOT] Supercali hard");
	CHECK(botRoomName.make("Desert", "easy;medium;hard;hard", 20) == "[BOT] easy+medium+ha");
	for (const char* mapName : {"A", "Straight to Hormuz", "Supercalifragilisticexpialidocious", "a b c d e f g h i j k"})
		CHECK(botRoomName.characterCount(botRoomName.make(mapName, "medium", 20)) <= 20);
}

TEST_CASE("bot room name: characters, not bytes (Cyrillic map names)")
{
	const BotRoomName botRoomName;
	// "Пролив Ормуз": 12 characters, 23 bytes.
	CHECK(botRoomName.characterCount("Пролив Ормуз") == 12);
	CHECK(botRoomName.make("Пролив Ормуз", "hard", 20) == "[BOT] Ормуз hard");
	CHECK(botRoomName.firstCharacters("Ормуз", 2) == "Ор");
	CHECK(botRoomName.make("Ормуззззззззззззззз", "hard", 20) == "[BOT] Ормуззззз hard");
}
