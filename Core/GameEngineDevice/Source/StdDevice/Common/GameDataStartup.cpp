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

// GeneralsX @feature fnc12 08/12/2026 Before the engine starts: finds the player's Zero Hour data
// (StdDevice/Common/GameDataStartup.h).

#include "StdDevice/Common/GameDataStartup.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include "Common/GameDataLocator.h"
#include "StdDevice/Common/HostGameDataSystem.h"

namespace
{
	GameDataPlatform hostPlatform()
	{
#ifdef _WIN32
		return GameDataPlatform::windowsSystem;
#elif defined(__APPLE__)
		return GameDataPlatform::macOSSystem;
#else
		return GameDataPlatform::linuxSystem;
#endif
	}

	void setEnvironmentVariable(const char *name, const std::string &value)
	{
#ifdef _WIN32
		_putenv_s(name, value.c_str());
#else
		setenv(name, value.c_str(), 1);
#endif
	}
}

bool GameDataStartup::prepare(std::string_view assetPathArgument) const
{
	const HostGameDataSystem hostGameDataSystem;
	const GameDataLocator gameDataLocator(hostGameDataSystem, hostPlatform());
	if (gameDataLocator.isChosenByPlayer(assetPathArgument))
	{
		std::fprintf(stderr, "[END] Zero Hour data: the folder the player chose (-assetPath, CNC_GENERALS_ZH_PATH or Options.ini)\n");
		return true;
	}
	const std::optional<GameDataLocation> gameDataLocation = gameDataLocator.locate();
	if (!gameDataLocation)
	{
		std::fprintf(stderr, "[END] Zero Hour data not found. Looked in:\n");
		for (const GameDataLocation &candidate : gameDataLocator.candidates())
		{
			std::fprintf(stderr, "[END]   %s (%s)\n", candidate.zeroHourPath.c_str(), candidate.source.c_str());
		}
		std::fflush(stderr);
		return false;
	}
	std::fprintf(stderr, "[END] Zero Hour data: %s (%s)\n", gameDataLocation->zeroHourPath.c_str(), gameDataLocation->source.c_str());
	setEnvironmentVariable("CNC_GENERALS_ZH_PATH", gameDataLocation->zeroHourPath);
#ifndef _WIN32
	// The game reads loose files of its data relative to the working folder, as from the launchers' "cd".
	std::error_code errorCode;
	std::filesystem::current_path(std::filesystem::path(gameDataLocation->zeroHourPath), errorCode);
#endif
	std::fflush(stderr);
	return true;
}

std::string GameDataStartup::failureMessage() const
{
	return "END could not find Command & Conquer Generals Zero Hour on this computer.\n\n"
		"END plays with your own copy of Zero Hour (Steam, the EA App or a disc). Install it, then start END again.\n\n"
		"Zero Hour is installed already? Start it once from Steam, or tell END where it is: start END with "
		"-assetPath \"<the game folder>\", or set the environment variable CNC_GENERALS_ZH_PATH to the game folder "
		"(the folder that holds INIZH.big).";
}
