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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapModelCameoReport.h"

#include "GameClient/Image.h"

#include <cstdint>
#include <format>
#include <iostream>
#include <string>

void TestMapModelCameoReport::print() const {
    if (TheMappedImageCollection == nullptr) {
        return;
    }
    TheMappedImageCollection->modelCameoCollection().forEach([](const ModelCameo& modelCameo) {
        std::string models;
        for (const end_model::CameoModel& cameoModel: modelCameo.cameoRequest.cameoModels) {
            if (!models.empty()) {
                models += ',';
            }
            models += cameoModel.name;
        }
        const end_model::Image& image = modelCameo.cameoPicture.image;
        // pixels_crc=: FNV-1a of the picture's pixels, to tell pictures apart and a cached one from the one drawn.
        UnsignedInt pixelsCrc = 2166136261u;
        for (const std::uint8_t component: image.rgba) {
            pixelsCrc = (pixelsCrc ^ component) * 16777619u;
        }
        std::cerr << std::format("TEST_MAP model_cameo image={} models={} size={:d}x{:d} picture={:d}x{:d} "
                                 "model_pixels={:d} pixels_crc={:08X} "
                                 "cached={} warnings={:d} cache_file={}\n",
                                 modelCameo.imageName.c_str(),
                                 models.c_str(),
                                 modelCameo.cameoRequest.width,
                                 modelCameo.cameoRequest.height,
                                 image.width,
                                 image.height,
                                 unsigned(modelCameo.cameoPicture.modelPixels),
                                 pixelsCrc,
                                 modelCameo.fromCache ? "yes" : "no",
                                 unsigned(modelCameo.cameoPicture.warnings.size()),
                                 modelCameo.cachePath.empty() ? "-" : modelCameo.cachePath.c_str());
        for (const std::string& warning: modelCameo.cameoPicture.warnings) {
            std::cerr << std::format("TEST_MAP model_cameo_warning image={} {}\n",
                                     modelCameo.imageName.c_str(),
                                     warning.c_str());
        }
    });
}
