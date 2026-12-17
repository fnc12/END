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

#include "GameClient/ModelCameo.h"

#include <map>
#include <string>
#include <string_view>

class INI;
class ImageCollection;

// GeneralsX @feature fnc12 07/12/2026 The ModelCameo blocks read so far (docs/WORKDIR/planning/END-SHIPYARD-DESIGN.md 11).
// A ModelCameo block defines a MappedImage whose picture is drawn from the game's 3D models on the player's machine,
// from the game data the player owns, instead of being cut out of one of the game's interface textures:
//
//   ModelCameo EndShipGunboatButton     ; the MappedImage's name (ButtonImage, SelectPortrait... name it)
//     Model = AVPTBoat                  ; a W3D model; more Model lines add more: "<name> X:<x> Y:<y> Z:<z> Scale:<s>"
//     HideSubObject = GUNNER            ; optional: sub-objects left out, as W3DModelDraw's HideSubObject
//     Size = X:60 Y:48                  ; pixels (the game's build buttons are 60 x 48, its portraits 120 x 96)
//     Yaw = 30                          ; degrees: where the camera stands around the model, 0 in front of it (+X)
//     Pitch = 25                        ; degrees above the horizon
//     Zoom = 1.2                        ; 1: the whole model fits; more: closer
//     Pan = X:0.0 Y:0.0                 ; the picture's middle moved, in fractions of its width and height
//     Background = Water                ; Water, Ground or None (transparent)
//     GroundHeight = 0                  ; the water's or ground's height in the models' space
//     HouseColor = R:40 G:90 B:200      ; the colour of the models' house colour parts in the picture
//   End
//
// The picture is drawn by EndModel's CameoRenderer in software (the same without a window, a headless game draws it
// too) and kept in the user's cache folder (<cache>/cameos/, EndModel's CameoCache); nothing of it is shipped. Client
// only: no logic reads it, and defining it keys only the image's name, like a MappedImage block, on every machine.
class ModelCameoCollection {
  public:
    // Reads the block after its "ModelCameo" keyword and defines (or redefines) the image of its name in
    // `imageCollection`, with the picture drawn or taken from the cache.
    void parseDefinition(INI& ini, ImageCollection& imageCollection);

    const ModelCameo* find(std::string_view imageName) const;

    // Calls visit(const ModelCameo&) for every block read, in name order.
    template<class Visit>
    void forEach(Visit&& visit) const {
        for (const auto& item: this->modelCameos) {
            visit(item.second);
        }
    }

  private:
    void draw(ModelCameo& modelCameo) const;

    std::map<std::string, ModelCameo, std::less<>> modelCameos;
    std::uint32_t revisions = 0;
};
