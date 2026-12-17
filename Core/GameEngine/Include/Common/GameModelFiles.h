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

#pragma once

#include "end_model/model_files.h"

// GeneralsX @feature fnc12 07/12/2026 The game's files as the model reader of EndModel (Core/Libraries/Source/EndModel)
// sees them: through TheFileSystem, so the files the game itself loads its models from (loose files first, then the
// archives, a patch's over the game's) are the ones a ModelCameo picture is drawn from.
class GameModelFiles : public end_model::ModelFiles {
  public:
    bool exists(std::string_view path) const override;

    bool read(std::string_view path, std::string& out) const override;

    bool readPrefix(std::string_view path, std::uint32_t maxBytes, std::string& out) const override;

    void visitModelPaths(const std::function<void(std::string_view)>& visit) const override;
};
