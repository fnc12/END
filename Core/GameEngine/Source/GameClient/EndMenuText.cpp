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

// GeneralsX @feature fnc12 09/12/2026 The text of END's own main menu buttons (GameClient/EndMenuText.h).

#include "GameClient/EndMenuText.h"

std::wstring_view EndMenuText::onlineLobby(bool russian) const
{
	// The owner's wording: "Online Lobby", "Онлайн лобби".
	return russian ? std::wstring_view(L"\x041E\x041D\x041B\x0410\x0419\x041D \x041B\x041E\x0411\x0411\x0418") : std::wstring_view(L"ONLINE LOBBY");
}

bool EndMenuText::isMenuCase(std::wstring_view text) const
{
	for (const wchar_t character : text)
	{
		const bool latinLower = character >= L'a' && character <= L'z';
		const bool cyrillicLower = (character >= 0x0430 && character <= 0x044F) || (character >= 0x0450 && character <= 0x045F);
		if (latinLower || cyrillicLower)
			return false;
	}
	return true;
}

bool EndMenuText::isRussianText(std::wstring_view text) const
{
	for (const wchar_t character : text)
	{
		if (character >= 0x0400 && character <= 0x04FF)
			return true;
	}
	return false;
}
