// The Triggers pane's data: the model gets the open map's END triggers from the store after the triggers.* commands
// the pane sends, through the real core (headless), with the core tests' fixture game.
#include "core/command_text.h"
#include "model/editor_model.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_map_writer.h"

#include <catch2/catch_test_macros.hpp>
#include <glibmm/init.h>

#include <algorithm>

using namespace end_editor::client;
using namespace end_editor_tests;

namespace {
    class TriggerFixture {
      public:
        TriggerFixture() : gameFolder("linux-client-triggers"), homeFolder("linux-client-triggers-home") {
            Glib::init();
            writeBig(this->gameFolder.path() / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
            writeBig(this->gameFolder.path() / "INIZH.big",
                     {{"Data\\INI\\Object\\Rocks.ini", "Object TestRock\nEnd\nObject TestTank\nEnd\n"}});
            this->editorModel.emplace((this->gameFolder.path() / "store.sqlite").string(),
                                      Settings(this->homeFolder.path() / "settings.ini"),
                                      GameFolders(this->homeFolder.path(), this->homeFolder.path() / "data", false),
                                      false);
            this->editorModel->changed.connect([this](const ChangeSet& changeSet) {
                this->changes.add(changeSet);
            });
            this->editorModel->openGame(this->gameFolder.path().string());
            this->editorModel->drain();
            this->editorModel->openMap("maps/test map/test map.map");
            this->editorModel->drain();
        }

        void send(std::string_view command) {
            this->editorModel->send(command);
            this->editorModel->drain();
        }

        const end_editor::MapTriggerRow* trigger(std::string_view name) const {
            for (const auto& row: this->editorModel->mapTriggers.triggers) {
                if (row.name == name) {
                    return &row;
                }
            }
            return nullptr;
        }

        TemporaryFolder gameFolder;
        TemporaryFolder homeFolder;
        std::optional<EditorModel> editorModel;
        ChangeSet changes;
    };
}

TEST_CASE("the model takes the triggers, their lines and the function table", "[triggers]") {
    TriggerFixture fixture;
    auto& model = *fixture.editorModel;
    REQUIRE(model.mapState == "ready");
    // The function table comes with the map, before any trigger.
    CHECK_FALSE(model.mapTriggers.functions.empty());
    CHECK(model.mapTriggers.triggers.empty());

    fixture.changes = {};
    fixture.send(CommandText("triggers.category.add").argument("Strait").text());
    fixture.send(CommandText("triggers.add").argument("Strait").argument("Deaths").text());
    CHECK(fixture.changes.has(Change::triggers));
    REQUIRE(model.mapTriggers.categories.size() == 1);
    CHECK(model.mapTriggers.categories.front().name == "Strait");
    const auto* deaths = fixture.trigger("Deaths");
    REQUIRE(deaths);
    CHECK(deaths->category == "Strait");
    CHECK(deaths->position == 0);
    // An empty trigger shows its three section headers, each a header with its "+".
    const auto headers =
        std::count_if(model.mapTriggers.lines.begin(), model.mapTriggers.lines.end(), [&deaths](const auto& line) {
            return line.mapTriggerLineRow.triggerId == deaths->id && line.isHeader();
        });
    CHECK(headers == 3);

    // The text view's Apply: the lines and their parts come back, the Apply's answer too.
    const auto serial = model.mapTriggers.apply.serial;
    fixture.send(CommandText("triggers.variable.add").argument("Count").argument("integer").argument("0").text());
    fixture.send(CommandText("triggers.set_text")
                     .argument("Deaths")
                     .argument("trigger \"Deaths\" {\n  events {\n    object.did_die()\n  }\n  actions {\n    set "
                               "Count = Count + 1\n  }\n}\n")
                     .text());
    CHECK(model.mapTriggers.apply.serial > serial);
    CHECK(model.mapTriggers.apply.ok);
    deaths = fixture.trigger("Deaths");
    REQUIRE(deaths);
    CHECK(model.mapTriggers.variables.size() == 1);
    const auto action =
        std::find_if(model.mapTriggers.lines.begin(), model.mapTriggers.lines.end(), [&deaths](const auto& line) {
            return line.mapTriggerLineRow.triggerId == deaths->id && line.mapTriggerLineRow.section == "actions" &&
                   !line.isHeader();
        });
    REQUIRE(action != model.mapTriggers.lines.end());
    CHECK_FALSE(action->parts.empty());
    CHECK(std::any_of(action->parts.begin(), action->parts.end(), [](const auto& part) {
        return !part.path.empty();
    }));

    // A text that does not parse: refused, the answer says where.
    fixture.send(CommandText("triggers.set_text")
                     .argument("Deaths")
                     .argument("trigger \"Deaths\" {\n  events {\n    nonsense(\n")
                     .text());
    CHECK_FALSE(model.mapTriggers.apply.ok);
    CHECK(model.mapTriggers.apply.line > 0);

    // The flags and the run order.
    fixture.send(CommandText("triggers.add").argument("").argument("Second").text());
    fixture.send(CommandText("triggers.flags").argument("Second").raw("0").raw("1").text());
    const auto* second = fixture.trigger("Second");
    REQUIRE(second);
    CHECK_FALSE(second->enabled);
    CHECK(second->position == 1);
    fixture.send(CommandText("triggers.run_order").argument("Second").integer(0).text());
    CHECK(fixture.trigger("Second")->position == 0);
    fixture.send(CommandText("triggers.delete").argument("Second").text());
    CHECK_FALSE(fixture.trigger("Second"));
}
