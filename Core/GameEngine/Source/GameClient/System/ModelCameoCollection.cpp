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

#include "GameClient/ModelCameoCollection.h"

#include "Common/GameModelFiles.h"
#include "Common/INI.h"
#include "GameClient/Image.h"
#include "PlatformCacheDirectory.h"

#include "end_model/cameo_cache.h"
#include "end_model/cameo_renderer.h"

#include <system_error>

namespace {
    end_model::CameoRequest& requestOf(void* instance) {
        return *static_cast<end_model::CameoRequest*>(instance);
    }

    // "Model = <name>", optionally followed by "X:<x> Y:<y> Z:<z>" (where it stands) and "Scale:<factor>" (how much
    // larger it is drawn), as a Draw module's Offset and ModelScale: one more model of the picture.
    void parseModel(INI* ini, void* instance, void*, const void*) {
        end_model::CameoModel cameoModel;
        cameoModel.name = ini->getNextToken();
        const char* field = ini->getNextTokenOrNull(INI::getSepsColon());
        if (field != nullptr && stricmp(field, "X") == 0) {
            cameoModel.offset.at(0) = INI::scanReal(ini->getNextToken(INI::getSepsColon()));
            cameoModel.offset.at(1) = INI::scanReal(ini->getNextSubToken("Y"));
            cameoModel.offset.at(2) = INI::scanReal(ini->getNextSubToken("Z"));
            field = ini->getNextTokenOrNull(INI::getSepsColon());
        }
        if (field != nullptr) {
            if (stricmp(field, "Scale") != 0) {
                throw INI_INVALID_DATA;
            }
            cameoModel.scale = INI::scanReal(ini->getNextToken(INI::getSepsColon()));
            if (cameoModel.scale <= 0.0f) {
                throw INI_INVALID_DATA;
            }
        }
        requestOf(instance).cameoModels.push_back(std::move(cameoModel));
    }

    void parseHiddenSubObjects(INI* ini, void* instance, void*, const void*) {
        std::string& hidden = requestOf(instance).hiddenSubObjects;
        for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull()) {
            if (!hidden.empty()) {
                hidden += ' ';
            }
            hidden += token;
        }
    }

    void parseSize(INI* ini, void* instance, void*, const void*) {
        const Int width = INI::scanInt(ini->getNextSubToken("X"));
        const Int height = INI::scanInt(ini->getNextSubToken("Y"));
        if (width < 1 || width > 512 || height < 1 || height > 512) {
            throw INI_INVALID_DATA;
        }
        requestOf(instance).width = std::uint32_t(width);
        requestOf(instance).height = std::uint32_t(height);
    }

    void parseYaw(INI* ini, void* instance, void*, const void*) {
        requestOf(instance).yaw = INI::scanReal(ini->getNextToken());
    }

    void parsePitch(INI* ini, void* instance, void*, const void*) {
        requestOf(instance).pitch = INI::scanReal(ini->getNextToken());
    }

    void parseZoom(INI* ini, void* instance, void*, const void*) {
        const Real zoom = INI::scanReal(ini->getNextToken());
        if (zoom <= 0.0f) {
            throw INI_INVALID_DATA;
        }
        requestOf(instance).zoom = zoom;
    }

    void parsePan(INI* ini, void* instance, void*, const void*) {
        requestOf(instance).pan.at(0) = INI::scanReal(ini->getNextSubToken("X"));
        requestOf(instance).pan.at(1) = INI::scanReal(ini->getNextSubToken("Y"));
    }

    void parseBackground(INI* ini, void* instance, void*, const void*) {
        const char* token = ini->getNextToken();
        if (stricmp(token, "Water") == 0) {
            requestOf(instance).cameoBackground = end_model::CameoBackground::water;
        } else if (stricmp(token, "Ground") == 0) {
            requestOf(instance).cameoBackground = end_model::CameoBackground::ground;
        } else if (stricmp(token, "None") == 0) {
            requestOf(instance).cameoBackground = end_model::CameoBackground::none;
        } else {
            throw INI_INVALID_DATA;
        }
    }

    void parseGroundHeight(INI* ini, void* instance, void*, const void*) {
        requestOf(instance).groundHeight = INI::scanReal(ini->getNextToken());
    }

    void parseHouseColor(INI* ini, void* instance, void*, const void*) {
        auto& houseColor = requestOf(instance).houseColor;
        const char* names[] = {"R", "G", "B"};
        for (size_t component = 0; component < houseColor.size(); ++component) {
            const Int value = INI::scanInt(ini->getNextSubToken(names[component]));
            if (value < 0 || value > 255) {
                throw INI_INVALID_DATA;
            }
            houseColor.at(component) = std::uint8_t(value);
        }
    }

    const FieldParse modelCameoFieldParseTable[] = {{"Model", parseModel, nullptr, 0},
                                                    {"HideSubObject", parseHiddenSubObjects, nullptr, 0},
                                                    {"Size", parseSize, nullptr, 0},
                                                    {"Yaw", parseYaw, nullptr, 0},
                                                    {"Pitch", parsePitch, nullptr, 0},
                                                    {"Zoom", parseZoom, nullptr, 0},
                                                    {"Pan", parsePan, nullptr, 0},
                                                    {"Background", parseBackground, nullptr, 0},
                                                    {"GroundHeight", parseGroundHeight, nullptr, 0},
                                                    {"HouseColor", parseHouseColor, nullptr, 0},
                                                    {nullptr, nullptr, nullptr, 0}};

    // The smallest power of two the side fits in.
    std::uint32_t textureSide(std::uint32_t side) {
        std::uint32_t texture = 1;
        while (texture < side) {
            texture *= 2;
        }
        return texture;
    }
}

void ModelCameoCollection::parseDefinition(INI& ini, ImageCollection& imageCollection) {
    const std::string imageName = ini.getNextToken();
    end_model::CameoRequest cameoRequest;
    ini.initFromINI(&cameoRequest, modelCameoFieldParseTable);
    if (cameoRequest.cameoModels.empty()) {
        DEBUG_CRASH(("ModelCameo %s names no Model", imageName.c_str()));
        throw INI_INVALID_DATA;
    }

    auto found = this->modelCameos.find(imageName);
    if (found == this->modelCameos.end()) {
        found = this->modelCameos.emplace(imageName, ModelCameo{}).first;
    }
    ModelCameo& modelCameo = found->second;
    // The same block read again (the map loaded again) keeps its picture.
    if (modelCameo.revision == 0 || !(modelCameo.cameoRequest == cameoRequest)) {
        modelCameo.imageName = imageName;
        modelCameo.cameoRequest = cameoRequest;
        this->draw(modelCameo);
        modelCameo.revision = ++this->revisions;
        modelCameo.textureWidth = textureSide(cameoRequest.width);
        modelCameo.textureHeight = textureSide(cameoRequest.height);
    }

    Image* image = const_cast<Image*>(imageCollection.findImageByName(imageName.c_str()));
    if (image == nullptr) {
        image = newInstance(Image);
        image->setName(imageName.c_str());
        imageCollection.addImage(image);
    }
    Region2D uv;
    uv.lo.x = 0.0f;
    uv.lo.y = 0.0f;
    uv.hi.x = Real(cameoRequest.width) / Real(modelCameo.textureWidth);
    uv.hi.y = Real(cameoRequest.height) / Real(modelCameo.textureHeight);
    image->setUV(&uv);
    image->setTextureWidth(Int(modelCameo.textureWidth));
    image->setTextureHeight(Int(modelCameo.textureHeight));
    ICoord2D size;
    size.x = Int(cameoRequest.width);
    size.y = Int(cameoRequest.height);
    image->setImageSize(&size);
    image->clearStatus(IMAGE_STATUS_ROTATED_90_CLOCKWISE);
    image->setModelCameo(&modelCameo);
}

const ModelCameo* ModelCameoCollection::find(std::string_view imageName) const {
    const auto found = this->modelCameos.find(imageName);
    return found == this->modelCameos.end() ? nullptr : &found->second;
}

void ModelCameoCollection::draw(ModelCameo& modelCameo) const {
    const GameModelFiles gameModelFiles;
    const end_model::CameoRenderer cameoRenderer(gameModelFiles);
    modelCameo.cachePath.clear();
    modelCameo.fromCache = false;
    const std::optional<std::filesystem::path> userCacheDirectory = Platform::GetUserCacheDirectory();
    if (!userCacheDirectory) {
        modelCameo.cameoPicture = cameoRenderer.render(modelCameo.cameoRequest);
        return;
    }
    const end_model::CameoCache cameoCache(*userCacheDirectory / "cameos", gameModelFiles);
    modelCameo.cachePath = cameoCache.picturePath(modelCameo.cameoRequest, cameoRenderer).string();
    if (std::optional<end_model::CameoPicture> cached = cameoCache.find(modelCameo.cameoRequest, cameoRenderer)) {
        modelCameo.cameoPicture = std::move(*cached);
        modelCameo.fromCache = true;
        return;
    }
    modelCameo.cameoPicture = cameoRenderer.render(modelCameo.cameoRequest);
    cameoCache.store(modelCameo.cameoRequest, cameoRenderer, modelCameo.cameoPicture);
}
