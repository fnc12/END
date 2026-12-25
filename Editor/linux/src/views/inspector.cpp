#include "views/inspector.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"

#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace end_editor::client {

    namespace {
        const std::array<std::pair<const char*, const char*>, 6> flags = {
            std::pair{"objectEnabled", "Enabled"},
            std::pair{"objectIndestructible", "Indestructible"},
            std::pair{"objectUnsellable", "Unsellable"},
            std::pair{"objectPowered", "Powered"},
            std::pair{"objectTargetable", "Targetable"},
            std::pair{"objectRecruitableAI", "Recruitable by AI"}};

        std::string degrees(double radians) {
            return NumberText{}.format(radians * 180 / M_PI);
        }

        std::string decimal(std::string_view text) {
            std::string result(text);
            std::replace(result.begin(), result.end(), ',', '.');
            return result;
        }

        std::string playerLabel(const MapPlayerRow& mapPlayerRow) {
            if (mapPlayerRow.neutral) {
                return "Neutral";
            }
            if (mapPlayerRow.start > 0) {
                return "Start " + std::to_string(mapPlayerRow.start);
            }
            if (mapPlayerRow.displayName.empty() || mapPlayerRow.displayName == mapPlayerRow.name) {
                return mapPlayerRow.name;
            }
            return mapPlayerRow.displayName + " (" + mapPlayerRow.name + ")";
        }
    }

    Inspector::Inspector(EditorModel& editorModel) : Gtk::Box(Gtk::Orientation::VERTICAL, 6), editorModel(editorModel) {
        this->set_name("inspector");
        this->set_margin(10);
        this->set_size_request(310, -1);
    }

    void Inspector::field(std::string_view label, Gtk::Widget& widget) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
        text->set_xalign(0);
        text->set_size_request(110, -1);
        text->add_css_class("dim-label");
        text->set_ellipsize(Pango::EllipsizeMode::END);
        text->set_tooltip_text(std::string(label));
        row->append(*text);
        widget.set_hexpand(true);
        row->append(widget);
        this->append(*row);
    }

    void Inspector::refresh(const ChangeSet&) {
        while (auto* child = this->get_first_child()) {
            this->remove(*child);
        }
        std::vector<const MapObjectRow*> objects;
        for (const auto id: this->editorModel.selection) {
            for (const auto& object: this->editorModel.mapScene.objects) {
                if (object.id == id) {
                    objects.push_back(&object);
                    break;
                }
            }
        }
        if (objects.empty()) {
            auto* none = Gtk::make_managed<Gtk::Label>("No object selected");
            none->add_css_class("dim-label");
            this->append(*none);
            return;
        }
        const auto& first = *objects.front();
        const bool single = objects.size() == 1;
        const auto properties = this->editorModel.mapObjectProperties(first.id);
        std::vector<std::vector<MapPropertyRow>> others;
        for (std::size_t index = 1; index < objects.size(); ++index) {
            others.push_back(this->editorModel.mapObjectProperties(objects.at(index)->id));
        }
        const auto shared = [&properties, &others](std::string_view key) -> const MapPropertyRow* {
            const auto mine = std::find_if(properties.begin(), properties.end(), [key](const auto& property) {
                return property.key == key;
            });
            if (mine == properties.end()) {
                return nullptr;
            }
            for (const auto& list: others) {
                const bool same = std::any_of(list.begin(), list.end(), [&mine](const auto& property) {
                    return property.key == mine->key && property.type == mine->type && property.value == mine->value;
                });
                if (!same) {
                    return nullptr;
                }
            }
            return &*mine;
        };
        const auto set = [this](std::string_view key, std::string_view type, std::string_view value) {
            this->editorModel.send(
                CommandText("selection.property").argument(key).argument(type).argument(value).text());
        };
        auto* title =
            Gtk::make_managed<Gtk::Label>(single ? first.templateName : std::to_string(objects.size()) + " objects");
        title->add_css_class("title-4");
        title->set_xalign(0);
        title->set_name("inspector.title");
        title->set_ellipsize(Pango::EllipsizeMode::END);
        this->append(*title);
        const NumberText numberText;
        if (single) {
            if (first.start > 0) {
                // A start waypoint: which start position it is, in its label's color.
                auto* start = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
                auto* dot = Gtk::make_managed<Gtk::DrawingArea>();
                dot->set_content_width(12);
                dot->set_content_height(12);
                dot->set_valign(Gtk::Align::CENTER);
                const int color = first.color;
                dot->set_draw_func([color](const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height) {
                    cairo->arc(width / 2.0, height / 2.0, std::min(width, height) / 2.0 - 0.5, 0, 2 * M_PI);
                    cairo->set_source_rgb(((color >> 16) & 0xFF) / 255.0,
                                          ((color >> 8) & 0xFF) / 255.0,
                                          (color & 0xFF) / 255.0);
                    cairo->fill_preserve();
                    cairo->set_source_rgb(0, 0, 0);
                    cairo->set_line_width(1);
                    cairo->stroke();
                });
                start->append(*dot);
                auto* text = Gtk::make_managed<Gtk::Label>("Start " + std::to_string(first.start));
                text->add_css_class("heading");
                start->append(*text);
                start->set_name("inspector.start");
                start->set_tooltip_text("Player_" + std::to_string(first.start) +
                                        "_Start: whoever starts at start position " + std::to_string(first.start) +
                                        " begins here and owns the objects of Start " + std::to_string(first.start));
                this->field("Start position", *start);
            }
            this->field("Kind",
                        *Gtk::make_managed<Gtk::Label>(
                            first.start > 0 ? "waypoint, Start " + std::to_string(first.start) : first.kind));
            auto* position =
                Gtk::make_managed<Gtk::Label>(numberText.format(first.x) + ", " + numberText.format(first.y) +
                                              " (ground + " + numberText.format(first.height) + ")");
            position->set_xalign(0);
            this->field("Position", *position);
            for (const auto& model: this->editorModel.mapModels) {
                if (model.mapModelRow.id == first.modelId) {
                    const auto& row = model.mapModelRow;
                    auto* text = Gtk::make_managed<Gtk::Label>(
                        row.state == "ready" ? row.name : row.name + " (" + row.message + ")");
                    text->set_xalign(0);
                    text->set_ellipsize(Pango::EllipsizeMode::END);
                    this->field("Model", *text);
                    break;
                }
            }
            if (first.flags != 0) {
                std::array<char, 16> hexadecimal{};
                std::snprintf(hexadecimal.data(), hexadecimal.size(), "0x%X", unsigned(first.flags));
                this->field("Flags", *Gtk::make_managed<Gtk::Label>(hexadecimal.data()));
            }
        }
        const bool sameAngle = std::all_of(objects.begin(), objects.end(), [&first](const auto* object) {
            return object->angle == first.angle;
        });
        auto* angleRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        auto* angle = Gtk::make_managed<CommitEntry>(
            sameAngle ? degrees(first.angle) : "",
            [this](std::string_view text) {
                this->editorModel.send(CommandText("selection.angle").argument(decimal(text)).text());
            },
            6);
        angle->set_name("inspector.angle");
        angleRow->append(*angle);
        angleRow->append(*Gtk::make_managed<Gtk::Label>("°"));
        auto* down = Gtk::make_managed<Gtk::Button>("−");
        down->signal_clicked().connect([this] {
            this->editorModel.send("edit.rotate\t-15");
        });
        auto* up = Gtk::make_managed<Gtk::Button>("+");
        up->signal_clicked().connect([this] {
            this->editorModel.send("edit.rotate\t15");
        });
        angleRow->append(*down);
        angleRow->append(*up);
        this->field("Angle", *angleRow);
        const bool sameHeight = std::all_of(objects.begin(), objects.end(), [&first](const auto* object) {
            return object->height == first.height;
        });
        auto* height = Gtk::make_managed<CommitEntry>(
            sameHeight ? numberText.format(first.height) : "",
            [this](std::string_view text) {
                this->editorModel.send(CommandText("selection.height").argument(decimal(text)).text());
            },
            8);
        height->set_name("inspector.height");
        height->set_hexpand(false);
        this->field("Height", *height);
        const bool sameOwner = std::all_of(objects.begin(), objects.end(), [&first](const auto* object) {
            return object->owner == first.owner;
        });
        std::vector<std::pair<std::string, std::string>> owners;
        if (!sameOwner) {
            owners.emplace_back("Several", "");
        }
        bool knownOwner = false;
        for (const auto& player: this->editorModel.mapPlayers) {
            owners.emplace_back(playerLabel(player), player.team);
            knownOwner = knownOwner || player.team == first.owner;
        }
        if (!first.owner.empty() && !knownOwner) {
            owners.emplace_back(first.owner, first.owner);
        }
        auto* owner =
            Gtk::make_managed<ChoiceDropDown>(owners, sameOwner ? first.owner : "", [this](std::string_view team) {
                this->editorModel.send(CommandText("selection.owner").argument(team).text());
            });
        owner->set_name("inspector.owner");
        this->field("Owner", *owner);
        // objectForSide: an object of a start position is made in the game only for a player of that side.
        const bool sameSide = std::all_of(objects.begin(), objects.end(), [&first](const auto* object) {
            return object->side == first.side;
        });
        const std::string severalSides = "\x01several";
        std::vector<std::pair<std::string, std::string>> sides;
        if (!sameSide) {
            sides.emplace_back("Several", severalSides);
        }
        sides.emplace_back("Every side", "");
        for (const auto& side: this->editorModel.sideChoices()) {
            sides.emplace_back(side, side);
        }
        auto* forSide = Gtk::make_managed<ChoiceDropDown>(
            sides,
            sameSide ? first.side : severalSides,
            [this, set, severalSides](std::string_view side) {
                if (side.empty()) {
                    this->editorModel.send(CommandText("selection.unset").argument("objectForSide").text());
                } else if (side != severalSides) {
                    set("objectForSide", "string", side);
                }
            });
        forSide->set_name("inspector.forSide");
        forSide->set_tooltip_text("An object of a start position is made in the game only when the player who starts "
                                  "there is of this side; Every side: always");
        this->field("For side", *forSide);
        const auto* name = shared("objectName");
        const std::string nameType = name && name->type == "unicode" ? "unicode" : "string";
        auto* nameEntry =
            Gtk::make_managed<CommitEntry>(name ? name->value : "", [set, nameType](std::string_view text) {
                set("objectName", nameType, text);
            });
        nameEntry->set_name("inspector.name");
        this->field("Name", *nameEntry);
        const auto* script = shared("objectScriptAttachment");
        auto* scriptEntry = Gtk::make_managed<CommitEntry>(script ? script->value : "", [set](std::string_view text) {
            set("objectScriptAttachment", "string", text);
        });
        scriptEntry->set_name("inspector.script");
        this->field("Script", *scriptEntry);
        const auto* health = shared("objectInitialHealth");
        auto* healthEntry = Gtk::make_managed<CommitEntry>(
            health ? health->value : "",
            [set](std::string_view text) {
                set("objectInitialHealth", "int", text);
            },
            6);
        healthEntry->set_name("inspector.health");
        healthEntry->set_hexpand(false);
        this->field("Health %", *healthEntry);
        for (const auto& [key, label]: flags) {
            const auto* flag = shared(key);
            auto* check = Gtk::make_managed<Gtk::CheckButton>(label);
            check->set_active(flag && flag->value == "true");
            check->set_name(std::string("inspector.flag.") + key);
            const std::string flagKey = key;
            check->signal_toggled().connect([set, check, flagKey] {
                set(flagKey, "bool", check->get_active() ? "true" : "false");
            });
            this->append(*check);
        }
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_margin_top(6);
        const bool twoWaypoints =
            objects.size() == 2 && std::all_of(objects.begin(), objects.end(), [](const auto* object) {
                return object->kind == "waypoint";
            });
        if (twoWaypoints) {
            auto* link = Gtk::make_managed<Gtk::Button>("Link Waypoints");
            link->set_name("inspector.link");
            link->signal_clicked().connect([this] {
                this->editorModel.send("waypoint.link");
            });
            buttons->append(*link);
        }
        auto* remove = Gtk::make_managed<Gtk::Button>("Delete");
        remove->add_css_class("destructive-action");
        remove->set_name("inspector.delete");
        remove->signal_clicked().connect([this] {
            this->editorModel.send("edit.delete");
        });
        buttons->append(*remove);
        this->append(*buttons);
        auto* propertiesTitle =
            Gtk::make_managed<Gtk::Label>(single ? "Properties" : "Properties of " + first.templateName);
        propertiesTitle->add_css_class("heading");
        propertiesTitle->set_xalign(0);
        propertiesTitle->set_margin_top(8);
        this->append(*propertiesTitle);
        for (const auto& property: properties) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            const std::string key = property.key;
            const std::string type = property.type;
            auto* value = Gtk::make_managed<CommitEntry>(property.value, [set, key, type](std::string_view text) {
                set(key, type, text);
            });
            value->set_tooltip_text(type);
            value->set_hexpand(true);
            value->set_name("inspector.property." + key);
            row->append(*value);
            auto* unset = Gtk::make_managed<Gtk::Button>("−");
            unset->set_tooltip_text("Remove " + key);
            unset->signal_clicked().connect([this, key] {
                this->editorModel.send(CommandText("selection.unset").argument(key).text());
            });
            row->append(*unset);
            this->field(key, *row);
        }
        auto* addRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        auto* keyEntry = Gtk::make_managed<Gtk::Entry>();
        keyEntry->set_placeholder_text("key");
        keyEntry->set_text(this->newKey);
        keyEntry->set_width_chars(10);
        keyEntry->signal_changed().connect([this, keyEntry] {
            this->newKey = keyEntry->get_text();
        });
        auto* typeChoice =
            Gtk::make_managed<ChoiceDropDown>(std::vector<std::pair<std::string, std::string>>{{"string", "string"},
                                                                                               {"int", "int"},
                                                                                               {"real", "real"},
                                                                                               {"bool", "bool"},
                                                                                               {"unicode", "unicode"}},
                                              this->newType,
                                              [this](std::string_view type) {
                                                  this->newType = type;
                                              });
        auto* valueEntry = Gtk::make_managed<Gtk::Entry>();
        valueEntry->set_placeholder_text("value");
        valueEntry->set_text(this->newValue);
        valueEntry->set_width_chars(8);
        valueEntry->signal_changed().connect([this, valueEntry] {
            this->newValue = valueEntry->get_text();
        });
        auto* add = Gtk::make_managed<Gtk::Button>("Add");
        add->set_name("inspector.add");
        add->signal_clicked().connect([this, set] {
            if (this->newKey.empty()) {
                return;
            }
            const auto key = std::exchange(this->newKey, "");
            const auto value = std::exchange(this->newValue, "");
            set(key, this->newType, value);
        });
        addRow->append(*keyEntry);
        addRow->append(*typeChoice);
        addRow->append(*valueEntry);
        addRow->append(*add);
        this->append(*addRow);
    }
}
