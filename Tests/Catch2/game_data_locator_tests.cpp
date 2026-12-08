// GeneralsX @feature fnc12 08/12/2026 Finding the player's Zero Hour data (Common/GameDataLocator.h): Steam's
// libraryfolders.vdf in both of its formats, the app manifest's install folder, the registry, Wine bottles and the
// player's own choice. The system is a fake one: made-up Steam installs, no game data needed.

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <set>

#include "Common/GameDataLocator.h"
#include "Common/ValveDataReader.h"

namespace
{
	class FakeGameDataSystem : public GameDataSystem
	{
	public:
		std::optional<std::string> environmentVariable(std::string_view name) const override
		{
			const auto found = this->environment.find(std::string(name));
			if (found == this->environment.end())
			{
				return std::nullopt;
			}
			return found->second;
		}

		std::optional<std::string> currentUserRegistryText(std::string_view keyPath, std::string_view valueName) const override
		{
			return this->registryText(this->currentUserRegistry, keyPath, valueName);
		}

		std::optional<std::string> localMachineRegistryText(std::string_view keyPath, std::string_view valueName) const override
		{
			return this->registryText(this->localMachineRegistry, keyPath, valueName);
		}

		bool fileExists(std::string_view path) const override
		{
			return this->files.count(std::string(path)) != 0;
		}

		std::optional<std::string> readTextFile(std::string_view path) const override
		{
			const auto found = this->files.find(std::string(path));
			if (found == this->files.end())
			{
				return std::nullopt;
			}
			return found->second;
		}

		std::vector<std::string> subdirectories(std::string_view path) const override
		{
			const auto found = this->folders.find(std::string(path));
			if (found == this->folders.end())
			{
				return {};
			}
			return found->second;
		}

		std::string executableDirectory() const override
		{
			return this->executableFolder;
		}

		// A folder with Zero Hour's data in it.
		void addZeroHour(const std::string &folder)
		{
			this->files[folder + "/INIZH.big"] = "";
		}

		std::map<std::string, std::string> environment;
		std::map<std::string, std::string> currentUserRegistry; // "key|value" -> text
		std::map<std::string, std::string> localMachineRegistry;
		std::map<std::string, std::string> files;
		std::map<std::string, std::vector<std::string>> folders;
		std::string executableFolder = "/apps/END";

	private:
		std::optional<std::string> registryText(const std::map<std::string, std::string> &registry, std::string_view keyPath,
			std::string_view valueName) const
		{
			const auto found = registry.find(std::string(keyPath) + "|" + std::string(valueName));
			if (found == registry.end())
			{
				return std::nullopt;
			}
			return found->second;
		}
	};

	// Steam's libraryfolders.vdf since 2021 (a library is a block with its path and apps).
	const char *const newLibraryFolders = R"("libraryfolders"
{
	"0"
	{
		"path"		"C:\\Program Files (x86)\\Steam"
		"label"		""
		"apps"
		{
			"228980"		"0"
		}
	}
	"1"
	{
		"path"		"D:\\SteamLibrary"
		"label"		""
		"apps"
		{
			"2732960"		"2852115906"
		}
	}
}
)";

	// The format before 2021: numbered entries are the libraries' paths.
	const char *const oldLibraryFolders = R"("LibraryFolders"
{
	"TimeNextStatsReport"		"1612345678"
	"ContentStatsID"		"-1234567890"
	"1"		"/mnt/games/SteamLibrary"
}
)";

	const char *const zeroHourManifest = R"("AppState"
{
	"appid"		"2732960"
	"name"		"Command & Conquer Generals - Zero Hour"
	"installdir"		"Command & Conquer Generals - Zero Hour"
	// a comment Steam does not write, but KeyValues allows
	"UserConfig"
	{
		"language"		"english"
	}
}
)";
}

TEST_CASE("ValveDataReader reads Steam's files", "[game_data]")
{
	const ValveDataReader valveDataReader;

	SECTION("blocks, texts, escapes and comments")
	{
		const std::optional<ValveDataNode> root = valveDataReader.read(newLibraryFolders);
		REQUIRE(root);
		const ValveDataNode *libraryFolders = root->child("LIBRARYFOLDERS");
		REQUIRE(libraryFolders != nullptr);
		REQUIRE(libraryFolders->children().size() == 2);
		const ValveDataNode *second = libraryFolders->child("1");
		REQUIRE(second != nullptr);
		REQUIRE(second->child("path")->text() == std::optional<std::string_view>("D:\\SteamLibrary"));
		REQUIRE(second->child("apps")->child("2732960") != nullptr);
		REQUIRE_FALSE(second->text());

		const std::optional<ValveDataNode> manifest = valveDataReader.read(zeroHourManifest);
		REQUIRE(manifest);
		REQUIRE(manifest->child("AppState")->child("installdir")->text() == std::optional<std::string_view>("Command & Conquer Generals - Zero Hour"));
		REQUIRE(manifest->child("AppState")->child("UserConfig")->child("language")->text() == std::optional<std::string_view>("english"));

		const std::optional<ValveDataNode> escapes = valveDataReader.read(R"("a" "say \"hi\"\n" "b" bare)");
		REQUIRE(escapes);
		REQUIRE(escapes->child("a")->text() == std::optional<std::string_view>("say \"hi\"\n"));
		REQUIRE(escapes->child("b")->text() == std::optional<std::string_view>("bare"));
	}

	SECTION("malformed text is refused")
	{
		REQUIRE_FALSE(valveDataReader.read(R"("a" { "b" "c")"));
		REQUIRE_FALSE(valveDataReader.read(R"("a" "unclosed)"));
		REQUIRE_FALSE(valveDataReader.read(R"("a" "b" })"));
		REQUIRE_FALSE(valveDataReader.read(R"("a")"));
		REQUIRE(valveDataReader.read("")->children().empty());
	}
}

TEST_CASE("GameDataLocator finds Zero Hour in a Steam library on Windows", "[game_data]")
{
	FakeGameDataSystem fakeGameDataSystem;
	fakeGameDataSystem.executableFolder = "C:\\Games\\END";
	fakeGameDataSystem.currentUserRegistry["Software\\Valve\\Steam|SteamPath"] = "c:/program files (x86)/steam";
	fakeGameDataSystem.files["c:/program files (x86)/steam/steamapps/libraryfolders.vdf"] = newLibraryFolders;
	fakeGameDataSystem.files["D:\\SteamLibrary/steamapps/appmanifest_2732960.acf"] = zeroHourManifest;
	fakeGameDataSystem.addZeroHour("D:\\SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");
	const GameDataLocator gameDataLocator(fakeGameDataSystem, GameDataPlatform::windowsSystem);

	const std::optional<GameDataLocation> location = gameDataLocator.locate();
	REQUIRE(location);
	REQUIRE(location->zeroHourPath == "D:\\SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");
	REQUIRE(location->source == "Steam library");

	// Steam's own folder and the library listed for it are one library, looked in once.
	const std::vector<GameDataLocation> candidates = gameDataLocator.candidates();
	REQUIRE(candidates.size() == 3);
	REQUIRE(candidates.at(0).zeroHourPath == "C:\\Games\\END");
	REQUIRE(candidates.at(1).zeroHourPath == "c:/program files (x86)/steam/steamapps/common/Command & Conquer Generals - Zero Hour");
}

TEST_CASE("GameDataLocator prefers the folder of END and the registry key of the game's installers", "[game_data]")
{
	FakeGameDataSystem fakeGameDataSystem;
	fakeGameDataSystem.executableFolder = "C:\\Games\\END";
	const std::string installPath = "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Command & Conquer Generals - Zero Hour\\";
	fakeGameDataSystem.localMachineRegistry["SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour|InstallPath"] = installPath;
	fakeGameDataSystem.addZeroHour("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Command & Conquer Generals - Zero Hour");
	const GameDataLocator gameDataLocator(fakeGameDataSystem, GameDataPlatform::windowsSystem);

	std::optional<GameDataLocation> location = gameDataLocator.locate();
	REQUIRE(location);
	REQUIRE(location->source == "registry");
	// The installers' trailing "\" is not part of the folder.
	REQUIRE(location->zeroHourPath == "C:\\Program Files (x86)\\Steam\\steamapps\\common\\Command & Conquer Generals - Zero Hour");

	fakeGameDataSystem.addZeroHour("C:\\Games\\END");
	location = gameDataLocator.locate();
	REQUIRE(location);
	REQUIRE(location->source == "the folder of END");
}

TEST_CASE("GameDataLocator reads the old libraryfolders.vdf and Linux Steam folders", "[game_data]")
{
	FakeGameDataSystem fakeGameDataSystem;
	fakeGameDataSystem.environment["HOME"] = "/home/player";
	fakeGameDataSystem.files["/home/player/.local/share/Steam/steamapps/libraryfolders.vdf"] = oldLibraryFolders;
	// No manifest: the folder Steam names the app's by default.
	fakeGameDataSystem.addZeroHour("/mnt/games/SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");
	const GameDataLocator gameDataLocator(fakeGameDataSystem, GameDataPlatform::linuxSystem);

	const std::optional<GameDataLocation> location = gameDataLocator.locate();
	REQUIRE(location);
	REQUIRE(location->zeroHourPath == "/mnt/games/SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");

	SECTION("the Steam Flatpak's folder")
	{
		FakeGameDataSystem flatpakSystem;
		flatpakSystem.environment["HOME"] = "/home/player";
		flatpakSystem.addZeroHour("/home/player/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Command & Conquer Generals - Zero Hour");
		const GameDataLocator flatpakLocator(flatpakSystem, GameDataPlatform::linuxSystem);
		REQUIRE(flatpakLocator.locate());
	}

	SECTION("the folder get-assets.sh downloads into")
	{
		FakeGameDataSystem assetsSystem;
		assetsSystem.environment["HOME"] = "/home/player";
		assetsSystem.addZeroHour("/home/player/GeneralsX/GeneralsZH");
		const GameDataLocator assetsLocator(assetsSystem, GameDataPlatform::linuxSystem);
		const std::optional<GameDataLocation> assetsLocation = assetsLocator.locate();
		REQUIRE(assetsLocation);
		REQUIRE(assetsLocation->source == "get-assets.sh folder");
	}
}

TEST_CASE("GameDataLocator finds Zero Hour in a CrossOver bottle on macOS", "[game_data]")
{
	FakeGameDataSystem fakeGameDataSystem;
	fakeGameDataSystem.environment["HOME"] = "/Users/player";
	const std::string bottles = "/Users/player/Library/Application Support/CrossOver/Bottles";
	const std::string bottle = bottles + "/Steam";
	fakeGameDataSystem.folders[bottles] = { bottle };
	fakeGameDataSystem.files[bottle + "/drive_c/Program Files (x86)/Steam/steamapps/libraryfolders.vdf"] = newLibraryFolders;
	// D: of the bottle is its dosdevices/d: link.
	fakeGameDataSystem.addZeroHour(bottle + "/dosdevices/d:/SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");
	const GameDataLocator gameDataLocator(fakeGameDataSystem, GameDataPlatform::macOSSystem);

	REQUIRE(gameDataLocator.bottlePath(bottle, "C:\\Program Files (x86)\\Steam") == bottle + "/drive_c/Program Files (x86)/Steam");
	const std::optional<GameDataLocation> location = gameDataLocator.locate();
	REQUIRE(location);
	REQUIRE(location->source == "CrossOver bottle");
	REQUIRE(location->zeroHourPath == bottle + "/dosdevices/d:/SteamLibrary/steamapps/common/Command & Conquer Generals - Zero Hour");
}

TEST_CASE("GameDataLocator finds nothing without the data and leaves the player's choice alone", "[game_data]")
{
	FakeGameDataSystem fakeGameDataSystem;
	fakeGameDataSystem.environment["HOME"] = "/Users/player";
	const GameDataLocator gameDataLocator(fakeGameDataSystem, GameDataPlatform::macOSSystem);
	REQUIRE_FALSE(gameDataLocator.locate());
	REQUIRE_FALSE(gameDataLocator.isChosenByPlayer(""));

	REQUIRE(gameDataLocator.isChosenByPlayer("/Games/ZH"));

	fakeGameDataSystem.environment["CNC_GENERALS_ZH_PATH"] = "/Games/ZH";
	REQUIRE(gameDataLocator.isChosenByPlayer(""));
	fakeGameDataSystem.environment.erase("CNC_GENERALS_ZH_PATH");

	fakeGameDataSystem.files["/apps/END/Options.ini"] = "Resolution = 800 600\n[Paths]\nAssetPath = \"D:\\Games\\ZH\"\n";
	REQUIRE(gameDataLocator.isChosenByPlayer(""));
	fakeGameDataSystem.files["/apps/END/Options.ini"] = "[Paths]\nGeneralsAssetPath = D:\\Games\\Generals\n";
	REQUIRE_FALSE(gameDataLocator.isChosenByPlayer(""));
}
