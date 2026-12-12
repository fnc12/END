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

#include "Common/BotRoomName.h"

#include <vector>

namespace
{
constexpr std::string_view botMark = "[BOT] ";
}

std::string BotRoomName::make(std::string_view mapName, std::string_view computerPlayers, std::size_t maximumCharacters) const
{
	// The difficulties as "hard" or "easy+hard".
	std::string difficulties;
	while (!computerPlayers.empty())
	{
		const std::size_t separator = computerPlayers.find(';');
		const std::string_view difficulty = computerPlayers.substr(0, separator);
		if (!difficulty.empty())
		{
			if (!difficulties.empty())
				difficulties.push_back('+');
			difficulties.append(difficulty);
		}
		computerPlayers.remove_prefix(separator == std::string_view::npos ? computerPlayers.size() : separator + 1);
	}

	std::vector<std::string_view> words;
	while (!mapName.empty())
	{
		const std::size_t space = mapName.find(' ');
		const std::string_view word = mapName.substr(0, space);
		if (!word.empty())
			words.push_back(word);
		mapName.remove_prefix(space == std::string_view::npos ? mapName.size() : space + 1);
	}
	// The map list's player count after the name (MapCache::mapDisplayName: "Straight to Hormuz (4)") is not a part
	// of the name.
	if (words.size() > 1 && isPlayerCount(words.back()))
		words.pop_back();

	std::string name(botMark);
	const std::size_t fixedCharacters = characterCount(name) + (difficulties.empty() ? 0 : characterCount(difficulties) + 1);
	const std::size_t mapCharacters = maximumCharacters > fixedCharacters ? maximumCharacters - fixedCharacters : 0;
	// The last words that fit, joined by single spaces.
	std::size_t firstWord = words.size();
	std::size_t usedCharacters = 0;
	while (firstWord > 0)
	{
		const std::size_t wordCharacters = characterCount(words.at(firstWord - 1)) + (usedCharacters > 0 ? 1 : 0);
		if (usedCharacters + wordCharacters > mapCharacters)
			break;
		usedCharacters += wordCharacters;
		--firstWord;
	}
	// A cut name does not start with a joining word ("to Hormuz" of "Straight to Hormuz"): the kept part starts
	// with a capital.
	while (firstWord > 0 && firstWord + 1 < words.size() && words.at(firstWord).front() >= 'a' && words.at(firstWord).front() <= 'z')
		++firstWord;
	std::string map;
	if (firstWord == words.size() && !words.empty())
	{
		map = std::string(firstCharacters(words.back(), mapCharacters));
	}
	else
	{
		for (std::size_t index = firstWord; index < words.size(); ++index)
		{
			if (!map.empty())
				map.push_back(' ');
			map.append(words.at(index));
		}
	}
	name.append(map);
	if (!difficulties.empty())
	{
		if (!map.empty())
			name.push_back(' ');
		name.append(difficulties);
	}
	return std::string(firstCharacters(name, maximumCharacters));
}

bool BotRoomName::isPlayerCount(std::string_view word) const
{
	if (word.size() < 3 || word.front() != '(' || word.back() != ')')
		return false;
	for (const char character : word.substr(1, word.size() - 2))
	{
		if (character < '0' || character > '9')
			return false;
	}
	return true;
}

std::size_t BotRoomName::characterCount(std::string_view text) const
{
	std::size_t characters = 0;
	for (const char byte : text)
	{
		// Every byte but a continuation byte (10xxxxxx) starts a character.
		if ((static_cast<unsigned char>(byte) & 0xC0) != 0x80)
			++characters;
	}
	return characters;
}

std::string_view BotRoomName::firstCharacters(std::string_view text, std::size_t characters) const
{
	std::size_t seen = 0;
	for (std::size_t index = 0; index < text.size(); ++index)
	{
		if ((static_cast<unsigned char>(text.at(index)) & 0xC0) != 0x80)
		{
			if (seen == characters)
				return text.substr(0, index);
			++seen;
		}
	}
	return text;
}
