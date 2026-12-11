// The cameo renderer and its cache (Core/Libraries/Source/EndModel), the editor's reader of ModelCameo blocks and
// its agent answers (END-SHIPYARD-DESIGN.md 11): pictures drawn from models, without game data (made-up models).
#include "agent/base64_encoder.h"
#include "cameos/model_cameo_reader.h"
#include "end_model/cameo_cache.h"
#include "end_model/cameo_renderer.h"
#include "end_model/image_encoder.h"
#include "end_model/texture.h"
#include "game_files.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_w3d_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    // A flat square model ("TBOX", 1 x 1 at z 0) with a red texture, and a house colour square ("HBOX").
    void makeCameoFolder(const std::filesystem::path& folder, const std::string& texture = "TBox.tga") {
        writeBig(folder / "W3D.big",
                 {{"Art\\W3D\\TBox.w3d", squareMesh("PLATE", "TBOX", texture) + hlod("TBOX", "", {{0, "TBOX.PLATE"}})},
                  {"Art\\W3D\\HBox.w3d",
                   squareMesh("HOUSECOLOR01", "HBOX", "") + hlod("HBOX", "", {{0, "HBOX.HOUSECOLOR01"}})}});
        writeBig(folder / "Textures.big", {{"Art\\Textures\\TBox.tga", tga(1, 1, {0, 0, 255, 255})}});
    }

    end_model::CameoRequest topView(std::string model) {
        end_model::CameoRequest cameoRequest;
        cameoRequest.cameoModels.push_back(end_model::CameoModel{std::move(model)});
        cameoRequest.pitch = 89.0f;
        cameoRequest.cameoBackground = end_model::CameoBackground::none;
        return cameoRequest;
    }

    // The colour at the picture's middle.
    std::array<std::uint8_t, 4> middle(const end_model::Image& image) {
        const std::size_t index = ((image.height / 2) * image.width + image.width / 2) * 4;
        return {image.rgba.at(index), image.rgba.at(index + 1), image.rgba.at(index + 2), image.rgba.at(index + 3)};
    }
}

TEST_CASE("A cameo is drawn from a model: its size, the model on it, the files it read") {
    const TemporaryFolder temporaryFolder("cameo-draw");
    makeCameoFolder(temporaryFolder.path());
    GameFiles files;
    std::vector<std::string> warnings;
    std::string error;
    REQUIRE(files.mount({temporaryFolder.path()}, warnings, error));

    const auto cameoPicture = end_model::CameoRenderer(files).render(topView("TBox"));
    CHECK(cameoPicture.warnings.empty());
    CHECK(cameoPicture.image.width == 60);
    CHECK(cameoPicture.image.height == 48);
    CHECK(cameoPicture.image.rgba.size() == 60 * 48 * 4);
    // Zoom 1 fits the square to 90 % of the picture's height: most of the picture shows it.
    CHECK(cameoPicture.modelPixels > 60 * 48 / 3);
    const auto colour = middle(cameoPicture.image);
    CHECK(colour.at(0) > 100);  // the red texture, lit
    CHECK(colour.at(1) < 40);
    CHECK(colour.at(3) == 255);
    CHECK(std::find(cameoPicture.sourcePaths.begin(), cameoPicture.sourcePaths.end(), "art/w3d/tbox.w3d") !=
          cameoPicture.sourcePaths.end());

    // The house colour parts take the request's colour.
    auto houseRequest = topView("HBox");
    houseRequest.houseColor = {0, 200, 0};
    const auto housePicture = end_model::CameoRenderer(files).render(houseRequest);
    const auto houseColour = middle(housePicture.image);
    CHECK(houseColour.at(1) > 100);
    CHECK(houseColour.at(0) < 40);

    // Two models side by side, the second moved and larger: the whole picture is framed around both.
    auto twoRequest = topView("TBox");
    twoRequest.cameoModels.push_back(end_model::CameoModel{"HBox", {3, 0, 0}, 2.0f});
    const auto twoPicture = end_model::CameoRenderer(files).render(twoRequest);
    CHECK(twoPicture.warnings.empty());
    CHECK(twoPicture.modelPixels > 0);
    CHECK(twoPicture.image.rgba != cameoPicture.image.rgba);

    // The same request draws the same picture.
    CHECK(end_model::CameoRenderer(files).render(topView("TBox")).image.rgba == cameoPicture.image.rgba);
}

TEST_CASE("A cameo of a missing model is only its background, with a warning") {
    const TemporaryFolder temporaryFolder("cameo-missing");
    makeCameoFolder(temporaryFolder.path());
    GameFiles files;
    std::vector<std::string> warnings;
    std::string error;
    REQUIRE(files.mount({temporaryFolder.path()}, warnings, error));
    auto cameoRequest = topView("NoSuchModel");
    cameoRequest.cameoBackground = end_model::CameoBackground::water;
    const auto cameoPicture = end_model::CameoRenderer(files).render(cameoRequest);
    CHECK(cameoPicture.modelPixels == 0);
    CHECK(!cameoPicture.warnings.empty());
    CHECK(cameoPicture.image.width == 60);
    CHECK(cameoPicture.image.height == 48);
}

TEST_CASE("The cameo cache keeps a picture until a file it was drawn from changes") {
    const TemporaryFolder gameFolder("cameo-cache-game");
    const TemporaryFolder cacheFolder("cameo-cache");
    makeCameoFolder(gameFolder.path());
    std::vector<std::string> warnings;
    std::string error;
    const auto cameoRequest = topView("TBox");
    // The first mount is closed before its archive is replaced: Windows does not delete a file that is still open.
    {
        GameFiles files;
        REQUIRE(files.mount({gameFolder.path()}, warnings, error));
        const end_model::CameoRenderer cameoRenderer(files);
        const end_model::CameoCache cameoCache(cacheFolder.path() / "cameos", files);
        CHECK(!cameoCache.find(cameoRequest, cameoRenderer));
        const auto drawn = cameoRenderer.render(cameoRequest);
        cameoCache.store(cameoRequest, cameoRenderer, drawn);
        CHECK(std::filesystem::is_regular_file(cameoCache.picturePath(cameoRequest, cameoRenderer)));
        const auto cached = cameoCache.find(cameoRequest, cameoRenderer);
        REQUIRE(cached);
        CHECK(cached->image.rgba == drawn.image.rgba);
        CHECK(cached->modelPixels == drawn.modelPixels);
        CHECK(cached->sourcePaths == drawn.sourcePaths);
        // Another request is another entry.
        auto closer = cameoRequest;
        closer.zoom = 2.0f;
        CHECK(!cameoCache.find(closer, cameoRenderer));
    }
    // The model's texture changed (a patch, a mod): the entry is not used.
    std::filesystem::remove(gameFolder.path() / "Textures.big");
    writeBig(gameFolder.path() / "Textures.big", {{"Art\\Textures\\TBox.tga", tga(1, 1, {255, 0, 0, 255})}});
    GameFiles changedFiles;
    REQUIRE(changedFiles.mount({gameFolder.path()}, warnings, error));
    const end_model::CameoRenderer changedRenderer(changedFiles);
    const end_model::CameoCache changedCache(cacheFolder.path() / "cameos", changedFiles);
    CHECK(!changedCache.find(cameoRequest, changedRenderer));
}

TEST_CASE("Images are written as TGA and PNG") {
    end_model::Image image;
    image.width = 3;
    image.height = 2;
    for (std::uint8_t k = 0; k < 24; ++k) {
        image.rgba.push_back(std::uint8_t(k * 10));
    }
    const end_model::ImageEncoder imageEncoder;
    end_model::Image back;
    std::string error;
    REQUIRE(end_model::decodeTga(imageEncoder.tga(image), back, error));
    CHECK(back.width == 3);
    CHECK(back.height == 2);
    CHECK(back.rgba == image.rgba);
    const auto png = imageEncoder.png(image);
    CHECK(png.substr(0, 8) == std::string("\x89PNG\r\n\x1a\n", 8));
    CHECK(png.find("IHDR") == 12);
    CHECK(png.substr(png.size() - 8, 4) == "IEND");
}

TEST_CASE("ModelCameo blocks are read like the game reads them") {
    const std::string iniText = "Object Ship\nEnd\n"
                                "ModelCameo ShipButton\n"
                                "  Model = AVPTBoat\n"
                                "  Model = EndHouseFlag X:-30 Y:0 Z:8 Scale:1.3 ; the flag\n"
                                "  HideSubObject = GUNNER RADAR\n"
                                "  Size = X:120 Y:96\n"
                                "  Yaw = 45\n"
                                "  Pitch = 20\n"
                                "  Zoom = 1.5\n"
                                "  Pan = X:0.1 Y:-0.2\n"
                                "  Background = Ground\n"
                                "  GroundHeight = -8\n"
                                "  HouseColor = R:200 G:10 B:20\n"
                                "End\n"
                                "ModelCameo Empty\nEnd\n"
                                "ModelCameo Wrong\n  Model = A\n  Background = Lava\nEnd\n";
    const ModelCameoReader modelCameoReader;
    CHECK(modelCameoReader.imageNames(iniText) == std::vector<std::string>{"ShipButton", "Empty", "Wrong"});
    std::string error;
    const auto cameoRequest = modelCameoReader.read(iniText, "ShipButton", error);
    REQUIRE(cameoRequest);
    REQUIRE(cameoRequest->cameoModels.size() == 2);
    CHECK(cameoRequest->cameoModels.at(0) == end_model::CameoModel{"AVPTBoat"});
    CHECK(cameoRequest->cameoModels.at(1) == end_model::CameoModel{"EndHouseFlag", {-30, 0, 8}, 1.3f});
    CHECK(cameoRequest->hiddenSubObjects == "GUNNER RADAR");
    CHECK(cameoRequest->width == 120);
    CHECK(cameoRequest->height == 96);
    CHECK(cameoRequest->yaw == 45);
    CHECK(cameoRequest->pitch == 20);
    CHECK(cameoRequest->zoom == 1.5f);
    CHECK(cameoRequest->pan == std::array<float, 2>{0.1f, -0.2f});
    CHECK(cameoRequest->cameoBackground == end_model::CameoBackground::ground);
    CHECK(cameoRequest->groundHeight == -8);
    CHECK(cameoRequest->houseColor == std::array<std::uint8_t, 3>{200, 10, 20});
    CHECK(!modelCameoReader.read(iniText, "Empty", error));
    CHECK(error.find("names no Model") != std::string::npos);
    CHECK(!modelCameoReader.read(iniText, "Wrong", error));
    CHECK(error.find("Background") != std::string::npos);
    CHECK(!modelCameoReader.read(iniText, "Missing", error));
}

TEST_CASE("Base64 for pictures in the agent's answers") {
    const agent::Base64Encoder base64Encoder;
    CHECK(base64Encoder.encode("") == "");
    CHECK(base64Encoder.encode("M") == "TQ==");
    CHECK(base64Encoder.encode("Ma") == "TWE=");
    CHECK(base64Encoder.encode("Man") == "TWFu");
    CHECK(base64Encoder.encode(std::string("\xff\x00\x10", 3)) == "/wAQ");
}
