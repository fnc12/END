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

// GeneralsX @feature fnc12 08/12/2026 -shellClicks: menu buttons pressed one after another (GameClient/ShellClicks.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/ShellClicks.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#include "Common/NameKeyGenerator.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetPushButton.h"

ShellClicks TheShellClicks;

bool ShellClicks::parse(std::string_view clicksText)
{
	this->clicks.clear();
	while (!clicksText.empty())
	{
		const size_t end = clicksText.find(';');
		const std::string_view entry = clicksText.substr(0, end);
		clicksText.remove_prefix(end == std::string_view::npos ? clicksText.size() : end + 1);
		if (entry.empty())
		{
			continue;
		}
		const size_t comma = entry.rfind(',');
		ShellClick shellClick;
		shellClick.windowName = std::string(entry.substr(0, comma));
		if (comma != std::string_view::npos)
		{
			const std::string seconds(entry.substr(comma + 1));
			char *parsedEnd = nullptr;
			shellClick.seconds = std::strtod(seconds.c_str(), &parsedEnd);
			if (parsedEnd == seconds.c_str() || shellClick.seconds < 0.0)
			{
				return false;
			}
		}
		if (shellClick.windowName.empty())
		{
			return false;
		}
		this->clicks.push_back(std::move(shellClick));
	}
	return true;
}

void ShellClicks::update()
{
	if (this->next >= this->clicks.size() || TheWindowManager == nullptr || TheNameKeyGenerator == nullptr)
	{
		return;
	}
	const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	if (!this->started)
	{
		this->started = true;
		this->lastTime = now;
	}
	const ShellClick &shellClick = this->clicks.at(this->next);
	if (std::chrono::duration<double>(now - this->lastTime).count() < shellClick.seconds)
	{
		return;
	}
	++this->next;
	this->lastTime = now;
	const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellClick.windowName.c_str());
	GameWindow *window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
	const bool found = window != nullptr && !window->winIsHidden() && window->winGetInstanceData() != nullptr;
	std::fprintf(stderr, "SHELL_CLICK window=%s found=%s\n", shellClick.windowName.c_str(), found ? "yes" : "no");
	std::fflush(stderr);
	if (!found)
	{
		return;
	}
	TheWindowManager->winSendSystemMsg(window->winGetInstanceData()->getOwner(), GBM_SELECTED, (WindowMsgData)window, windowId);
}
