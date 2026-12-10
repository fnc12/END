// The Objects mode's logic: the preview model's pose, its camera and playback, and the model against the real core (a
// game of the core tests' fixtures: a two-bone W3D model with an animation, command sets, armors), a map's own object
// made with mapobj.* the way the map object panel sends it.
#include "core/command_text.h"
#include "model/editor_model.h"
#include "model/preview_model.h"
#include "render/preview_camera.h"
#include "render/preview_playback.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_map_writer.h"
#include "test_w3d_writer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <glibmm/init.h>

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace end_editor::client;
using namespace end_editor_tests;
using Catch::Approx;

namespace {
    // A model of two bones over two frames: bone 1 moved up by 10 in the first frame, by 20 in the second.
    PreviewModel twoFrames() {
        PreviewModel previewModel;
        previewModel.modelRow.boneCount = 2;
        previewModel.modelRow.frameCount = 2;
        previewModel.modelRow.frameRate = 10;
        previewModel.modelRow.minX = -1;
        previewModel.modelRow.minY = -1;
        previewModel.modelRow.minZ = 0;
        previewModel.modelRow.maxX = 1;
        previewModel.modelRow.maxY = 1;
        previewModel.modelRow.maxZ = 2;
        std::vector<float> pose;
        for (int frame = 0; frame < 2; ++frame) {
            for (int bone = 0; bone < 2; ++bone) {
                // Column-major: the translation is in the last column.
                const float up = bone == 1 ? float(10 * (frame + 1)) : 0;
                pose.insert(pose.end(), {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, up, 1});
            }
        }
        previewModel.modelRow.pose.resize(pose.size() * sizeof(float));
        std::memcpy(previewModel.modelRow.pose.data(), pose.data(), previewModel.modelRow.pose.size());
        previewModel.modelRow.visible = {1, 1, 1, 0};
        return previewModel;
    }

    // The core tests' tank-like model: a chassis on the root, a turret on bone 1, an animation of three frames.
    void writeModelGame(const std::filesystem::path& folder) {
        const std::vector<TestPivot> pivots = {TestPivot{"ROOTTRANSFORM", 0xFFFFFFFFu, {0, 0, 0}, {0, 0, 0, 1}},
                                               TestPivot{"TURRET", 0, {0, 0, 10}, {0, 0, 0, 1}}};
        const std::string modelFile = squareMesh("CHASSIS", "TBOX", "TBox.tga") +
                                      squareMesh("TURRET", "TBOX", "TBox.tga") + hierarchy("TBOX_SKL", pivots) +
                                      hlod("TBOX", "TBOX_SKL", {{0, "TBOX.CHASSIS"}, {1, "TBOX.TURRET"}});
        const std::string animationFile =
            container(0x200,
                      {animationHeader("TBOX_TURN", "TBOX_SKL", 3, false), rawChannel(0, 1, 0, 2, 1, {0, 1, 2})});
        writeBig(folder / "W3D.big", {{"Art\\W3D\\TBox.w3d", modelFile}, {"Art\\W3D\\TBox_Turn.w3d", animationFile}});
        writeBig(folder / "Textures.big", {{"Art\\Textures\\TBox.tga", tga(1, 1, {0, 0, 255, 255})}});
        writeBig(folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
        writeBig(folder / "INIZH.big",
                 {{"Data\\INI\\Object\\Box.ini",
                   "Object Box\n  Side = America\n  CommandSet = BoxCommandSet\n  Draw = W3DModelDraw M\n"
                   "    DefaultConditionState\n      Model = TBox\n    End\n  End\nEnd\n"
                   "Object Rock\n  Side = Civilian\nEnd\n"},
                  {"Data\\INI\\CommandButton.ini",
                   "CommandButton Command_Stop\n  Command = STOP\n  TextLabel = CONTROLBAR:Stop\nEnd\n"},
                  {"Data\\INI\\CommandSet.ini", "CommandSet BoxCommandSet\n  1 = Command_Stop\nEnd\n"},
                  {"Data\\INI\\Armor.ini", "Armor TankArmor\nEnd\nArmor HumanArmor\nEnd\n"}});
    }
}

TEST_CASE("the preview's pose gives each bone's matrix and visibility per frame", "[preview]") {
    const auto previewModel = twoFrames();
    CHECK(previewModel.frameCount() == 2);
    CHECK(previewModel.hasPose(0));
    CHECK(previewModel.hasPose(1));
    CHECK_FALSE(previewModel.hasPose(2));
    CHECK(previewModel.boneMatrix(0, 1)[3][2] == 10);
    CHECK(previewModel.boneMatrix(1, 1)[3][2] == 20);
    CHECK(previewModel.boneMatrix(1, 0)[3][2] == 0);
    // Outside the pose: identity.
    CHECK(previewModel.boneMatrix(5, 1) == glm::mat4(1));
    CHECK(previewModel.visible(0, 1));
    CHECK_FALSE(previewModel.visible(1, 1));
    CHECK(previewModel.visible(9, 9));
    CHECK(PreviewModel{}.frameCount() == 1);
}

TEST_CASE("the preview's camera frames the model's bounds and playback pauses on its frame", "[preview]") {
    const auto previewModel = twoFrames();
    PreviewPlayback previewPlayback;
    const PreviewCamera previewCamera;
    const auto center = glm::vec3(0, 0, 1);
    const auto viewProjection = previewCamera.viewProjection(previewModel, previewPlayback, 1.5f);
    const auto clip = viewProjection * glm::vec4(center, 1);
    // The bounds' middle in the middle of the view.
    CHECK(clip.x / clip.w == Approx(0).margin(1e-4));
    CHECK(clip.y / clip.w == Approx(0).margin(1e-4));
    const float near = glm::distance(previewCamera.eye(previewModel, previewPlayback), center);
    previewPlayback.zoom = 2;
    CHECK(glm::distance(previewCamera.eye(previewModel, previewPlayback), center) == Approx(near * 2));
    CHECK(previewPlayback.frame(1, 30) == 0);
    previewPlayback.toggle(2, 10);
    CHECK_FALSE(previewPlayback.playing);
    const int paused = previewPlayback.frame(2, 10);
    CHECK(paused == previewPlayback.pausedFrame);
    previewPlayback.toggle(2, 10);
    CHECK(previewPlayback.playing);
}

TEST_CASE("the model takes the objects, the command sets and the preview from the store", "[preview][model]") {
    Glib::init();
    const TemporaryFolder gameFolder("linux-objects");
    const TemporaryFolder homeFolder("linux-objects-home");
    writeModelGame(gameFolder.path());
    EditorModel model((gameFolder.path() / "store.sqlite").string(),
                      Settings(homeFolder.path() / "settings.ini"),
                      GameFolders(homeFolder.path(), homeFolder.path() / "data", false),
                      false);
    ChangeSet changes;
    model.changed.connect([&changes](const ChangeSet& changeSet) {
        changes.add(changeSet);
    });
    model.openGame(gameFolder.path().string());
    model.drain();
    REQUIRE(model.statusRow.state == "ready");
    const auto box = std::find_if(model.objects.begin(), model.objects.end(), [](const auto& row) {
        return row.name == "Box";
    });
    REQUIRE(box != model.objects.end());
    CHECK(box->model == "TBox");
    CHECK(model.slots(*box).at(0) == "Command_Stop");
    REQUIRE(model.commandButton("Command_Stop"));
    CHECK(model.commandButton("Command_Stop")->command == "STOP");
    CHECK_FALSE(model.commandButton("Command_Nothing"));
    CHECK(std::find(model.armors.begin(), model.armors.end(), "TankArmor") != model.armors.end());

    // The preview: the model with its geometry, then an animation brings only a new pose.
    changes = {};
    model.showModel(*box);
    model.drain();
    CHECK(changes.has(Change::preview));
    CHECK(model.modelState == "ready");
    CHECK(model.previewModel.modelRow.name == "TBox");
    CHECK(model.previewModel.modelRow.boneCount == 2);
    CHECK(model.previewModel.parts.size() == 2);
    CHECK(model.previewModel.textures.size() == 1);
    CHECK(model.animations == std::vector<std::string>{"TBOX_TURN"});
    const auto geometryKey = model.previewModel.geometryKey;
    model.playAnimation("TBOX_TURN");
    model.drain();
    CHECK(model.previewModel.frameCount() == 3);
    CHECK(model.previewModel.hasPose(2));
    CHECK(model.previewModel.geometryKey == geometryKey);
    CHECK(model.previewModel.parts.size() == 2);

    // An object without a model says so at once.
    const auto rock = std::find_if(model.objects.begin(), model.objects.end(), [](const auto& row) {
        return row.name == "Rock";
    });
    REQUIRE(rock != model.objects.end());
    model.showModel(*rock);
    CHECK(model.modelState == "error");
    CHECK(model.modelMessage == "This object has no model");

    // A map's own copy (Copy to This Map), then a field changed on it: purple in the panel (map_changed).
    model.openMap("maps/test map/test map.map");
    model.drain();
    REQUIRE(model.canEditMap());
    model.send(CommandText("mapobj.copy").argument("Box").argument("BoxCopy").text());
    model.drain();
    const auto copy = std::find_if(model.objects.begin(), model.objects.end(), [](const auto& row) {
        return row.name == "BoxCopy";
    });
    REQUIRE(copy != model.objects.end());
    CHECK(copy->layer == "copy");
    CHECK(copy->parent == "Box");
    model.send(CommandText("mapobj.set").argument("BoxCopy").argument("build_cost").argument("900").text());
    model.drain();
    const auto changed = std::find_if(model.objects.begin(), model.objects.end(), [](const auto& row) {
        return row.name == "BoxCopy";
    });
    REQUIRE(changed != model.objects.end());
    CHECK(changed->buildCost == 900);
    CHECK(changed->mapChanged.find("build_cost") != std::string::npos);
    CHECK(model.layerRow.objectCount >= 1);
    CHECK(model.layerRow.iniText.find("BoxCopy") != std::string::npos);
}
