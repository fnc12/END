// GeneralsX @feature fnc12 08/12/2026 A made-up system for the Zero Hour data tests (Common/GameDataSystem.h): its
// environment, registry, files and folders are maps the test fills in; files written land in the same map.

#pragma once

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Common/GameDataSystem.h"

class FakeGameDataSystem : public GameDataSystem {
  public:
    std::optional<std::string> environmentVariable(std::string_view name) const override {
        const auto found = this->environment.find(std::string(name));
        if (found == this->environment.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    std::optional<std::string> currentUserRegistryText(std::string_view keyPath,
                                                       std::string_view valueName) const override {
        return this->registryText(this->currentUserRegistry, keyPath, valueName);
    }

    std::optional<std::string> localMachineRegistryText(std::string_view keyPath,
                                                        std::string_view valueName) const override {
        return this->registryText(this->localMachineRegistry, keyPath, valueName);
    }

    bool fileExists(std::string_view path) const override {
        return this->files.count(std::string(path)) != 0;
    }

    std::optional<std::string> readTextFile(std::string_view path) const override {
        const auto found = this->files.find(std::string(path));
        if (found == this->files.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    std::vector<std::string> subdirectories(std::string_view path) const override {
        const auto found = this->folders.find(std::string(path));
        if (found == this->folders.end()) {
            return {};
        }
        return found->second;
    }

    std::string executableDirectory() const override {
        return this->executableFolder;
    }

    bool writeTextFile(std::string_view path, std::string_view text) const override {
        if (this->writesFail) {
            return false;
        }
        this->files[std::string(path)] = std::string(text);
        ++this->writeCount;
        return true;
    }

    // A folder with Zero Hour's data in it (as GameDataLocator knows it: INIZH.big).
    void addZeroHour(const std::string& folder) {
        this->files[folder + "/INIZH.big"] = "";
    }

    // A folder with every archive GameDataFolderCheck asks for, and the folder in the one it is in.
    void addWholeZeroHour(const std::string& folder) {
        for (const char* archive:
             {"INIZH.big", "W3DZH.big", "TexturesZH.big", "TerrainZH.big", "WindowZH.big", "MapsZH.big"}) {
            this->files[folder + "/" + archive] = "";
        }
        this->addFolder(folder);
    }

    // The folder is listed by subdirectories() of the folder it is in.
    void addFolder(const std::string& folder) {
        const size_t separator = folder.find_last_of('/');
        if (separator == std::string::npos || separator == 0) {
            return;
        }
        std::vector<std::string>& inside = this->folders[folder.substr(0, separator)];
        if (std::find(inside.begin(), inside.end(), folder) == inside.end()) {
            inside.push_back(folder);
        }
    }

    // Every file under the folder taken away (the player renamed or deleted it).
    void removeFolder(const std::string& folder) {
        for (auto iterator = this->files.begin(); iterator != this->files.end();) {
            iterator = iterator->first.rfind(folder + "/", 0) == 0 ? this->files.erase(iterator) : std::next(iterator);
        }
    }

    std::map<std::string, std::string> environment;
    std::map<std::string, std::string> currentUserRegistry;  // "key|value" -> text
    std::map<std::string, std::string> localMachineRegistry;
    mutable std::map<std::string, std::string> files;  // the files GameDataSystem::writeTextFile writes too
    std::map<std::string, std::vector<std::string>> folders;
    std::string executableFolder = "/apps/END";
    bool writesFail = false;
    mutable int writeCount = 0;

  private:
    std::optional<std::string> registryText(const std::map<std::string, std::string>& registry,
                                            std::string_view keyPath,
                                            std::string_view valueName) const {
        const auto found = registry.find(std::string(keyPath) + "|" + std::string(valueName));
        if (found == registry.end()) {
            return std::nullopt;
        }
        return found->second;
    }
};
