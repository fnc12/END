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

#include "Common/GameEngine.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/Display.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetStaticText.h"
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
		const std::string_view step = entry.substr(0, comma);
		ShellClick shellClick;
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
		const size_t equals = step.find('=');
		if (step == "@screenshot")
		{
			shellClick.action = ShellScreenshot{};
		}
		else if (step == "@display")
		{
			shellClick.action = ShellDisplayReport{};
		}
		else if (step == "@quit")
		{
			shellClick.action = ShellQuit{};
		}
		else if (step.empty() || step.front() == '@')
		{
			return false;
		}
		else if (equals != std::string_view::npos)
		{
			if (equals == 0)
			{
				return false;
			}
			shellClick.action = ShellComboBoxSelection{ std::string(step.substr(0, equals)), std::string(step.substr(equals + 1)) };
		}
		else
		{
			shellClick.action = ShellButtonPress{ std::string(step) };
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
	std::visit([this](const auto &action) { this->perform(action); }, shellClick.action);
	std::fflush(stderr);
}

void ShellClicks::perform(const ShellButtonPress &shellButtonPress)
{
	const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellButtonPress.windowName.c_str());
	GameWindow *window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
	const bool found = window != nullptr && !window->winIsHidden() && window->winGetInstanceData() != nullptr;
	std::fprintf(stderr, "SHELL_CLICK window=%s found=%s\n", shellButtonPress.windowName.c_str(), found ? "yes" : "no");
	if (!found)
	{
		return;
	}
	TheWindowManager->winSendSystemMsg(window->winGetInstanceData()->getOwner(), GBM_SELECTED, (WindowMsgData)window, windowId);
}

void ShellClicks::perform(const ShellComboBoxSelection &shellComboBoxSelection)
{
	const NameKeyType windowId = TheNameKeyGenerator->nameToKey(shellComboBoxSelection.windowName.c_str());
	GameWindow *window = TheWindowManager->winGetWindowFromId(nullptr, windowId);
	bool found = false;
	if (window != nullptr && !window->winIsHidden() && window->winGetEnabled())
	{
		Int selectedIndex = -1;
		GadgetComboBoxGetSelectedPos(window, &selectedIndex);
		const Int length = GadgetComboBoxGetLength(window);
		for (Int index = 0; index < length && !found; ++index)
		{
			GadgetComboBoxSetSelectedPos(window, index, TRUE);
			AsciiString entryText;
			entryText.translate(GadgetComboBoxGetText(window));
			found = shellComboBoxSelection.entryText == entryText.str();
		}
		if (!found)
		{
			GadgetComboBoxSetSelectedPos(window, selectedIndex, TRUE);
		}
	}
	std::fprintf(stderr, "SHELL_CLICK window=%s entry='%s' found=%s\n", shellComboBoxSelection.windowName.c_str(),
		shellComboBoxSelection.entryText.c_str(), found ? "yes" : "no");
}

void ShellClicks::perform(const ShellScreenshot &)
{
	if (TheDisplay == nullptr)
	{
		return;
	}
	TheDisplay->takeScreenShot(SCREENSHOT_PNG);
	std::fprintf(stderr, "SHELL_SCREENSHOT\n");
}

void ShellClicks::perform(const ShellDisplayReport &)
{
	if (TheDisplay == nullptr)
	{
		return;
	}
	const unsigned int presentedFrames = TheDisplay->getPresentedFrameCount();
	const unsigned int failedPresents = TheDisplay->getFailedPresentCount();
	AsciiString message;
	const NameKeyType messageId = TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextMessage");
	GameWindow *messageWindow = TheWindowManager->winGetWindowFromId(nullptr, messageId);
	if (messageWindow != nullptr && !messageWindow->winIsHidden())
	{
		message.translate(GadgetStaticTextGetText(messageWindow));
	}
	std::string oneLineMessage = message.str();
	for (char &character : oneLineMessage)
	{
		if (character == '\n' || character == '\r')
		{
			character = ' ';
		}
	}
	std::fprintf(stderr, "SHELL_DISPLAY width=%u height=%u windowed=%d presented=%u failed=%u message='%s'\n", TheDisplay->getWidth(),
		TheDisplay->getHeight(), TheDisplay->getWindowed() ? 1 : 0, presentedFrames - this->reportedPresentedFrames,
		failedPresents - this->reportedFailedPresents, oneLineMessage.c_str());
	this->reportedPresentedFrames = presentedFrames;
	this->reportedFailedPresents = failedPresents;
}

void ShellClicks::perform(const ShellQuit &)
{
	std::fprintf(stderr, "SHELL_QUIT\n");
	if (TheGameEngine != nullptr)
	{
		TheGameEngine->setQuitting(TRUE);
	}
}
