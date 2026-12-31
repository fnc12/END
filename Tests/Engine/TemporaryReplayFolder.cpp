/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "TemporaryReplayFolder.h"

#include <fstream>
#include <iterator>
#include <system_error>

TemporaryReplayFolder::TemporaryReplayFolder() :
    folderPath(std::filesystem::temp_directory_path() / "end_replay_files_impl_tests") {
    this->remove();
    std::filesystem::create_directories(this->folderPath);
}

TemporaryReplayFolder::~TemporaryReplayFolder() {
    this->remove();
}

std::string TemporaryReplayFolder::getDirectory() const {
    return (this->folderPath / "").string();
}

void TemporaryReplayFolder::write(std::string_view fileName, std::string_view contents) const {
    std::ofstream stream(this->folderPath / fileName, std::ios::binary);
    stream << contents;
}

std::string TemporaryReplayFolder::read(std::string_view fileName) const {
    std::ifstream stream(this->folderPath / fileName, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

bool TemporaryReplayFolder::exists(std::string_view fileName) const {
    return std::filesystem::exists(this->folderPath / fileName);
}

void TemporaryReplayFolder::createFolder(std::string_view folderName) const {
    std::filesystem::create_directories(this->folderPath / folderName);
}

void TemporaryReplayFolder::remove() const {
    std::error_code errorCode;
    std::filesystem::remove_all(this->folderPath, errorCode);
}
