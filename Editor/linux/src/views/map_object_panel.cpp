#include "views/map_object_panel.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"

#include <glibmm/main.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/expander.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/scale.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/textview.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>

namespace end_editor::client {

    namespace {
        bool changedField(const ObjectRow& objectRow, std::string_view field) {
            std::istringstream fields(objectRow.mapChanged);
            std::string word;
            while (fields >> word) {
                if (word == field) {
                    return true;
                }
            }
            return false;
        }

        bool changedSlot(const ObjectRow& objectRow, int slot) {
            std::istringstream slots(objectRow.changedSlots);
            std::string word;
            while (slots >> word) {
                if (word == std::to_string(slot)) {
                    return true;
                }
            }
            return false;
        }

        std::string layerLabel(std::string_view layer) {
            if (layer == "copy") {
                return "Map copy";
            }
            if (layer == "override") {
                return "Map edit";
            }
            if (layer == "map") {
                return "Map";
            }
            return "";
        }

        // What a slot shows: the label's string (without the hotkey's &), else the button's name.
        std::string buttonLabel(const CommandButtonRow* commandButtonRow, std::string_view name) {
            if (commandButtonRow && !commandButtonRow->text.empty()) {
                std::string text = commandButtonRow->text;
                text.erase(std::remove(text.begin(), text.end(), '&'), text.end());
                return text;
            }
            return std::string(name);
        }
    }

    MapObjectPanel::MapObjectPanel(EditorModel& editorModel, Gtk::Window& window) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 4), editorModel(editorModel), window(window) {
        this->set_name("mapobj");
    }

    NamePrompt* MapObjectPanel::namePrompt() {
        return this->namePromptDialog ? &*this->namePromptDialog : nullptr;
    }

    ObjectChoiceDialog* MapObjectPanel::objectChoice() {
        return this->objectChoiceDialog ? &*this->objectChoiceDialog : nullptr;
    }

    ButtonChoiceDialog* MapObjectPanel::buttonChoice() {
        return this->buttonChoiceDialog ? &*this->buttonChoiceDialog : nullptr;
    }

    void MapObjectPanel::askName(std::string_view title,
                                 std::string_view question,
                                 std::string_view value,
                                 NamePrompt::Accepted accepted) {
        if (this->namePromptDialog) {
            return;
        }
        this->namePromptDialog.emplace(this->window, title, question, value, "Copy", std::move(accepted));
        this->namePromptDialog->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->namePromptDialog.reset();
                });
                return false;
            },
            false);
        this->namePromptDialog->present();
    }

    void MapObjectPanel::askObject(std::string_view title, bool withButtons, ObjectChoiceDialog::Chosen chosen) {
        if (this->objectChoiceDialog) {
            return;
        }
        this->objectChoiceDialog.emplace(this->window, this->editorModel, title, withButtons, std::move(chosen));
        this->objectChoiceDialog->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->objectChoiceDialog.reset();
                });
                return false;
            },
            false);
        this->objectChoiceDialog->present();
    }

    void MapObjectPanel::askButton(std::string_view title, ButtonChoiceDialog::Chosen chosen) {
        if (this->buttonChoiceDialog) {
            return;
        }
        this->buttonChoiceDialog.emplace(this->window, this->editorModel, title, std::move(chosen));
        this->buttonChoiceDialog->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->buttonChoiceDialog.reset();
                });
                return false;
            },
            false);
        this->buttonChoiceDialog->present();
    }

    void MapObjectPanel::header(std::string_view text, bool changed) {
        auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
        label->add_css_class("heading");
        label->set_xalign(0);
        label->set_margin_top(8);
        if (changed) {
            label->add_css_class("changed-in-session");
        }
        this->append(*label);
    }

    void MapObjectPanel::field(std::string_view label, Gtk::Widget& widget, bool changed) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
        text->set_xalign(0);
        text->set_size_request(110, -1);
        text->add_css_class(changed ? "changed-in-session" : "dim-label");
        row->append(*text);
        if (changed) {
            widget.add_css_class("changed-in-session");
        }
        row->append(widget);
        this->append(*row);
    }

    void MapObjectPanel::wrapped(std::string_view text, std::string_view cssClass) {
        auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
        label->set_wrap(true);
        label->set_xalign(0);
        label->add_css_class(std::string(cssClass));
        this->append(*label);
    }

    Gtk::Widget& MapObjectPanel::numberField(std::string_view value,
                                             std::function<void(double)> commit,
                                             std::string_view name,
                                             int width) {
        auto* entry = Gtk::make_managed<CommitEntry>(
            value,
            [commit = std::move(commit)](std::string_view text) {
                if (const auto number = NumberText{}.parse(text)) {
                    commit(*number);
                }
            },
            width);
        entry->set_name(std::string(name));
        entry->set_halign(Gtk::Align::START);
        return *entry;
    }

    void MapObjectPanel::gameValues(const ObjectRow& objectRow) {
        const NumberText numberText;
        this->header("Game values");
        const auto value = [this](std::string_view label, std::string_view text, std::string_view name) {
            auto* shown = Gtk::make_managed<Gtk::Label>(std::string(text));
            shown->set_xalign(0);
            shown->set_selectable(true);
            shown->set_name(std::string(name));
            this->field(label, *shown);
        };
        std::string displayText = objectRow.displayText;
        displayText.erase(std::remove(displayText.begin(), displayText.end(), '&'), displayText.end());
        value("Name in game", displayText.empty() ? "-" : displayText, "game.displayName");
        value("Scale", numberText.format(objectRow.scale), "game.scale");
        const bool tinted = objectRow.tintR != 1 || objectRow.tintG != 1 || objectRow.tintB != 1;
        value("Color tint",
              tinted ? "R " + numberText.format(objectRow.tintR) + "  G " + numberText.format(objectRow.tintG) +
                           "  B " + numberText.format(objectRow.tintB)
                     : "none",
              "game.tint");
        value("Build cost", std::to_string(objectRow.buildCost), "game.buildCost");
        value("Build time (s)", numberText.format(objectRow.buildTime), "game.buildTime");
        value("Health", numberText.format(objectRow.maxHealth), "game.maxHealth");
        value("Armor", objectRow.armor.empty() ? "-" : objectRow.armor, "game.armor");
        this->header("Weapons");
        const std::array<std::string, 3> slotNames = {"PRIMARY", "SECONDARY", "TERTIARY"};
        const std::array<const std::string*, 3> weapons = {&objectRow.weaponPrimary,
                                                           &objectRow.weaponSecondary,
                                                           &objectRow.weaponTertiary};
        const std::array<double, 3> damages = {objectRow.damagePrimary,
                                               objectRow.damageSecondary,
                                               objectRow.damageTertiary};
        bool any = false;
        for (std::size_t index = 0; index < 3; ++index) {
            if (weapons.at(index)->empty()) {
                continue;
            }
            any = true;
            value(slotNames.at(index),
                  *weapons.at(index) +
                      (damages.at(index) >= 0 ? "   damage " + numberText.format(damages.at(index)) : ""),
                  "game.weapon." + slotNames.at(index));
        }
        if (!any) {
            this->wrapped("No weapons");
        }
        this->header("Command set  " + objectRow.commandSet);
        this->append(this->commandGrid(objectRow, true));
        this->wrapped("As the game has it. Copy to This Map or Edit for This Map to change it for a map.");
    }

    void MapObjectPanel::build(const ObjectRow& objectRow) {
        while (auto* child = this->get_first_child()) {
            this->remove(*child);
        }
        const NumberText numberText;
        this->header("This map");
        if (!this->editorModel.canEditMap()) {
            this->wrapped("Open a map in the Maps mode to give it objects of its own");
            this->gameValues(objectRow);
            return;
        }
        const std::string name = objectRow.name;
        // Undo and Redo of the map's one history, here too: a field just typed keeps Ctrl+Z for its own text.
        auto* history = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* undo = Gtk::make_managed<Gtk::Button>("Undo");
        undo->set_name("mapobj.undo");
        undo->set_tooltip_text("Undo the last edit of the map (Ctrl+Z)");
        undo->set_sensitive(this->editorModel.mapEditState.undoCount > 0);
        undo->signal_clicked().connect([this] {
            this->editorModel.undo();
        });
        auto* redo = Gtk::make_managed<Gtk::Button>("Redo");
        redo->set_name("mapobj.redo");
        redo->set_tooltip_text("Redo (Ctrl+Y)");
        redo->set_sensitive(this->editorModel.mapEditState.redoCount > 0);
        redo->signal_clicked().connect([this] {
            this->editorModel.redo();
        });
        history->append(*undo);
        history->append(*redo);
        this->append(*history);
        if (objectRow.layer.empty()) {
            this->wrapped(name + " is the game's. A copy is a new object of " + this->editorModel.mapScene.name +
                          " only; Edit for This Map changes the game's object on this map.");
            auto* actions = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* copy = Gtk::make_managed<Gtk::Button>("Copy to This Map…");
            copy->set_name("mapobj.copy");
            copy->signal_clicked().connect([this, name] {
                this->askName("Copy to This Map",
                              "A new object of this map, made from " + name + ":",
                              name + "Copy",
                              [this, name](std::string_view copyName) {
                                  this->editorModel.send(
                                      CommandText("mapobj.copy").argument(name).argument(copyName).text());
                              });
            });
            auto* override = Gtk::make_managed<Gtk::Button>("Edit for This Map");
            override->set_name("mapobj.override");
            override->signal_clicked().connect([this, name] {
                this->editorModel.send(CommandText("mapobj.override").argument(name).text());
            });
            actions->append(*copy);
            actions->append(*override);
            this->append(*actions);
            this->gameValues(objectRow);
            return;
        }
        auto* kind = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* badge = Gtk::make_managed<Gtk::Label>(layerLabel(objectRow.layer));
        badge->set_name("mapobj.badge");
        badge->add_css_class("map-object-badge");
        badge->set_valign(Gtk::Align::CENTER);
        kind->append(*badge);
        std::string kindText = "an object only this map's map.ini defines";
        if (objectRow.layer == "copy") {
            kindText = "a new object of this map, made from " + objectRow.parent;
        } else if (objectRow.layer == "override") {
            kindText = "the game's object, changed on this map";
        }
        auto* kindLabel = Gtk::make_managed<Gtk::Label>(kindText);
        kindLabel->add_css_class("dim-label");
        kindLabel->set_wrap(true);
        kindLabel->set_xalign(0);
        kind->append(*kindLabel);
        this->append(*kind);
        const auto set = [this, name](std::string_view field, std::string_view value) {
            this->editorModel.send(CommandText("mapobj.set").argument(name).argument(field).argument(value).text());
        };
        auto* displayName = Gtk::make_managed<CommitEntry>(objectRow.displayText, [set](std::string_view text) {
            set("display_name", text);
        });
        displayName->set_name("mapobj.displayName");
        displayName->set_hexpand(true);
        this->field("Name in game", *displayName, changedField(objectRow, "display_name"));
        this->field("Scale",
                    this->numberField(
                        numberText.format(objectRow.scale),
                        [set](double value) {
                            set("scale", NumberText{}.format(value));
                        },
                        "mapobj.scale"),
                    changedField(objectRow, "scale"));
        this->field("Color tint", this->tintEditor(objectRow), changedField(objectRow, "tint"));
        this->field("Build cost",
                    this->numberField(
                        std::to_string(objectRow.buildCost),
                        [set](double value) {
                            set("build_cost", std::to_string(std::lround(value)));
                        },
                        "mapobj.buildCost"),
                    changedField(objectRow, "build_cost"));
        this->field("Build time (s)",
                    this->numberField(
                        numberText.format(objectRow.buildTime),
                        [set](double value) {
                            set("build_time", NumberText{}.format(value));
                        },
                        "mapobj.buildTime"),
                    changedField(objectRow, "build_time"));
        this->field("Health",
                    this->numberField(
                        numberText.format(objectRow.maxHealth),
                        [set](double value) {
                            set("max_health", NumberText{}.format(value));
                        },
                        "mapobj.maxHealth"),
                    changedField(objectRow, "max_health"));
        std::vector<std::pair<std::string, std::string>> armors;
        for (const auto& armor: this->editorModel.armors) {
            armors.emplace_back(armor, armor);
        }
        auto* armor = Gtk::make_managed<ChoiceDropDown>(armors, objectRow.armor, [set](std::string_view chosen) {
            set("armor", chosen);
        });
        armor->set_name("mapobj.armor");
        this->field("Armor", *armor, changedField(objectRow, "armor"));
        this->header("Weapons");
        bool anyWeapon = false;
        for (const auto& weapon: this->editorModel.layerWeapons) {
            if (weapon.object != name) {
                continue;
            }
            anyWeapon = true;
            auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* weaponName =
                Gtk::make_managed<Gtk::Label>(weapon.weapon + (weapon.mapWeapon ? "  (this map's copy)" : ""));
            weaponName->set_xalign(0);
            weaponName->set_hexpand(true);
            weaponName->set_ellipsize(Pango::EllipsizeMode::END);
            if (weapon.mapWeapon) {
                weaponName->add_css_class("changed-in-session");
            }
            line->append(*weaponName);
            auto* damageLabel = Gtk::make_managed<Gtk::Label>("Damage");
            damageLabel->add_css_class("dim-label");
            line->append(*damageLabel);
            const std::string slot = weapon.slot;
            auto& damage = this->numberField(
                weapon.hasDamage ? numberText.format(weapon.damage) : "",
                [this, name, slot](double value) {
                    this->editorModel.send(
                        CommandText("mapobj.damage").argument(name).argument(slot).number(value).text());
                },
                "mapobj.damage." + slot,
                7);
            damage.set_tooltip_text("PrimaryDamage; changing it makes the map's own copy of the weapon");
            if (weapon.mapWeapon) {
                damage.add_css_class("changed-in-session");
            }
            line->append(damage);
            this->field(weapon.slot, *line);
        }
        if (!anyWeapon) {
            this->wrapped("No weapons");
        }
        this->header("Command set  " + objectRow.commandSet, changedField(objectRow, "command_set"));
        this->append(this->commandGrid(objectRow, false));
        // "+": a button into the next free slot (1-12, then 13-14; the core says when the set is full).
        auto* addRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* add = Gtk::make_managed<Gtk::MenuButton>();
        add->set_label("+ Add Button");
        add->set_name("mapobj.add");
        add->set_tooltip_text("A button into the next free slot of the command set");
        auto* addMenu = Gtk::make_managed<Gtk::Popover>();
        auto* addItems = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        const auto addItem = [addItems,
                              addMenu](std::string_view label, std::string_view itemName, std::function<void()> click) {
            auto* item = Gtk::make_managed<Gtk::Button>(std::string(label));
            item->add_css_class("flat");
            item->set_name(std::string(itemName));
            item->signal_clicked().connect([addMenu, click = std::move(click)] {
                addMenu->popdown();
                click();
            });
            addItems->append(*item);
        };
        addItem("Build Unit…", "mapobj.add.build", [this, name] {
            this->askObject("What " + name + " builds (into the next free slot)",
                            false,
                            [this, name](std::string_view unit, std::string_view) {
                                this->editorModel.send(
                                    CommandText("mapobj.train").argument(name).argument(unit).text());
                            });
        });
        addItem("Ability from Another Object…", "mapobj.add.ability", [this, name] {
            this->askObject(
                "An ability for " + name + ": an object, then one of its buttons",
                true,
                [this, name](std::string_view source, std::string_view button) {
                    this->editorModel.send(
                        CommandText("mapobj.ability").argument(name).argument(source).argument(button).text());
                });
        });
        addItem("Command Button…", "mapobj.add.button", [this, name] {
            this->askButton("A command button for the next free slot of " + name,
                            [this, name](std::string_view button) {
                                this->editorModel.send(
                                    CommandText("mapobj.add").argument(name).argument(button).text());
                            });
        });
        addMenu->set_child(*addItems);
        add->set_popover(*addMenu);
        addRow->append(*add);
        if (this->editorModel.mapEditorRow.noteKind == "error") {
            auto* addNote = Gtk::make_managed<Gtk::Label>(this->editorModel.mapEditorRow.note);
            addNote->set_name("mapobj.add.note");
            addNote->add_css_class("error");
            addNote->set_wrap(true);
            addNote->set_xalign(0);
            addRow->append(*addNote);
        }
        this->append(*addRow);
        const auto slots = this->editorModel.slots(objectRow);
        std::string extra;
        for (int slot = 15; slot <= 18; ++slot) {
            const auto& button = slots.at(std::size_t(slot - 1));
            if (button.empty()) {
                continue;
            }
            extra += (extra.empty() ? "" : ", ") + std::to_string(slot) + ": " +
                     buttonLabel(this->editorModel.commandButton(button), button);
        }
        if (!extra.empty()) {
            this->wrapped("Not shown in the game (slots 15-18): " + extra, "warning");
        }
        auto* actions = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        if (objectRow.layer == "override") {
            auto* revert = Gtk::make_managed<Gtk::Button>("Revert to Game");
            revert->set_name("mapobj.revert");
            revert->signal_clicked().connect([this, name] {
                this->editorModel.send(CommandText("mapobj.revert").argument(name).text());
            });
            actions->append(*revert);
        } else {
            auto* remove = Gtk::make_managed<Gtk::Button>("Delete from Map");
            remove->set_name("mapobj.delete");
            remove->add_css_class("destructive-action");
            remove->signal_clicked().connect([this, name] {
                this->editorModel.send(CommandText("mapobj.delete").argument(name).text());
            });
            actions->append(*remove);
        }
        // Its button image and portrait drawn from its models by the game (ModelCameo), from the default view.
        auto* cameo = Gtk::make_managed<Gtk::Button>("Cameo from Model");
        cameo->set_name("mapobj.cameo");
        cameo->set_tooltip_text(
            "The button image and portrait drawn by the game from the object's models (ModelCameo blocks " + name +
            "Button and " + name + "Portrait)");
        cameo->signal_clicked().connect([this, name] {
            this->editorModel.send(CommandText("mapobj.cameo").argument(name).text());
        });
        actions->append(*cameo);
        this->append(*actions);
        for (const auto& note: this->editorModel.layerNotes) {
            if (note.object == name) {
                this->wrapped(note.text, note.level == "error" ? "error" : "warning");
            }
        }
    }

    Gtk::Widget& MapObjectPanel::tintEditor(const ObjectRow& objectRow) {
        // R, G, B multipliers (0..2 sliders and fields) and a swatch of the result on a mid gray.
        auto tint = std::make_shared<std::array<double, 3>>(
            std::array<double, 3>{objectRow.tintR, objectRow.tintG, objectRow.tintB});
        auto* editor = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* rows = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        auto* swatch = Gtk::make_managed<Gtk::DrawingArea>();
        swatch->set_name("mapobj.tint.swatch");
        swatch->set_content_width(28);
        swatch->set_content_height(18);
        swatch->set_valign(Gtk::Align::CENTER);
        swatch->set_draw_func([tint](const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height) {
            cairo->set_source_rgb(std::clamp(tint->at(0) * 160 / 255, 0.0, 1.0),
                                  std::clamp(tint->at(1) * 160 / 255, 0.0, 1.0),
                                  std::clamp(tint->at(2) * 160 / 255, 0.0, 1.0));
            cairo->paint();
            cairo->rectangle(0.5, 0.5, width - 1, height - 1);
            cairo->set_source_rgb(0.5, 0.5, 0.5);
            cairo->set_line_width(1);
            cairo->stroke();
        });
        const std::string name = objectRow.name;
        const auto send = [this, name, tint] {
            this->editorModel.send(CommandText("mapobj.tint")
                                       .argument(name)
                                       .number(tint->at(0))
                                       .number(tint->at(1))
                                       .number(tint->at(2))
                                       .text());
        };
        const std::array<std::string, 3> channels = {"R", "G", "B"};
        for (std::size_t channel = 0; channel < 3; ++channel) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            auto* label = Gtk::make_managed<Gtk::Label>(channels.at(channel));
            label->add_css_class("dim-label");
            row->append(*label);
            auto* slider = Gtk::make_managed<Gtk::Scale>(Gtk::Orientation::HORIZONTAL);
            slider->set_range(0, 2);
            slider->set_increments(0.05, 0.1);
            slider->set_round_digits(2);
            slider->set_value(tint->at(channel));
            slider->set_size_request(150, -1);
            slider->set_name("mapobj.tint." + channels.at(channel));
            auto* value = Gtk::make_managed<CommitEntry>(
                NumberText{}.format(tint->at(channel)),
                [tint, channel, send](std::string_view text) {
                    if (const auto number = NumberText{}.parse(text)) {
                        tint->at(channel) = std::clamp(*number, 0.0, 10.0);
                        send();
                    }
                },
                5);
            value->set_name("mapobj.tint." + channels.at(channel) + ".value");
            slider->signal_value_changed().connect([slider, value, tint, channel, swatch] {
                tint->at(channel) = slider->get_value();
                value->set_text(NumberText{}.format(slider->get_value()));
                swatch->queue_draw();
            });
            // Sent when the user lets go (a drag would be a command per pixel).
            auto release = Gtk::GestureClick::create();
            release->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
            release->signal_released().connect([send](int, double, double) {
                send();
            });
            slider->add_controller(release);
            auto keys = Gtk::EventControllerKey::create();
            keys->signal_key_released().connect([send](guint, guint, Gdk::ModifierType) {
                send();
            });
            slider->add_controller(keys);
            row->append(*slider);
            row->append(*value);
            rows->append(*row);
        }
        editor->append(*rows);
        editor->append(*swatch);
        auto* none = Gtk::make_managed<Gtk::Button>("None");
        none->set_name("mapobj.tint.none");
        none->set_valign(Gtk::Align::CENTER);
        none->signal_clicked().connect([tint, send] {
            *tint = {1, 1, 1};
            send();
        });
        editor->append(*none);
        return *editor;
    }

    Gtk::Widget& MapObjectPanel::commandGrid(const ObjectRow& objectRow, bool readOnly) {
        // Slots 1-14 as the game's control bar has them: two rows of seven.
        auto* grid = Gtk::make_managed<Gtk::Grid>();
        grid->set_name("mapobj.slots");
        grid->set_row_spacing(2);
        grid->set_column_spacing(2);
        grid->set_halign(Gtk::Align::START);
        grid->set_margin_top(2);
        grid->set_margin_bottom(4);
        const auto slots = this->editorModel.slots(objectRow);
        const std::string name = objectRow.name;
        for (int slot = 1; slot <= 14; ++slot) {
            const auto& buttonName = slots.at(std::size_t(slot - 1));
            const auto* button = this->editorModel.commandButton(buttonName);
            const std::string text = buttonName.empty() ? "" : buttonLabel(button, buttonName);
            auto* cell = Gtk::make_managed<Gtk::MenuButton>();
            auto* label = Gtk::make_managed<Gtk::Label>(text.empty() ? std::to_string(slot) : text);
            label->set_wrap(true);
            label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
            label->set_justify(Gtk::Justification::CENTER);
            label->set_max_width_chars(7);
            label->add_css_class("command-slot-text");
            cell->set_child(*label);
            cell->set_size_request(62, 48);
            cell->set_name("mapobj.slot." + std::to_string(slot));
            cell->add_css_class(text.empty() ? "command-slot-empty" : "command-slot");
            if (changedSlot(objectRow, slot)) {
                cell->add_css_class("command-slot-changed");
            }
            cell->set_tooltip_text(text.empty() ? "Slot " + std::to_string(slot) + " is empty"
                                                : std::to_string(slot) + ": " + buttonName +
                                                      (button ? " (" + button->command + ")" : ""));
            if (readOnly) {
                cell->set_sensitive(!text.empty());
                cell->set_can_target(false);
            } else {
                auto* menu = Gtk::make_managed<Gtk::Popover>();
                auto* items = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
                const auto item = [items, menu, slot](std::string_view itemLabel,
                                                      std::string_view itemName,
                                                      bool enabled,
                                                      std::function<void()> click) {
                    auto* entry = Gtk::make_managed<Gtk::Button>(std::string(itemLabel));
                    entry->add_css_class("flat");
                    entry->set_name("mapobj.slot." + std::to_string(slot) + "." + std::string(itemName));
                    entry->set_sensitive(enabled);
                    entry->signal_clicked().connect([menu, click = std::move(click)] {
                        menu->popdown();
                        click();
                    });
                    items->append(*entry);
                };
                item("Ability from Another Object…", "ability", true, [this, name, slot] {
                    this->askObject("An ability for " + name + ": an object, then one of its buttons",
                                    true,
                                    [this, name, slot](std::string_view source, std::string_view chosen) {
                                        this->editorModel.send(CommandText("mapobj.ability")
                                                                   .argument(name)
                                                                   .argument(source)
                                                                   .argument(chosen)
                                                                   .integer(slot)
                                                                   .text());
                                    });
                });
                item("Build Unit…", "build", true, [this, name, slot] {
                    this->askObject(
                        "What " + name + " builds in slot " + std::to_string(slot),
                        false,
                        [this, name, slot](std::string_view unit, std::string_view) {
                            this->editorModel.send(
                                CommandText("mapobj.build").argument(name).argument(unit).integer(slot).text());
                        });
                });
                item("Move Left", "left", slot > 1, [this, name, slot] {
                    this->editorModel.send(
                        CommandText("mapobj.swap").argument(name).integer(slot).integer(slot - 1).text());
                });
                item("Move Right", "right", slot < 14, [this, name, slot] {
                    this->editorModel.send(
                        CommandText("mapobj.swap").argument(name).integer(slot).integer(slot + 1).text());
                });
                item("Empty Slot", "empty", !buttonName.empty(), [this, name, slot] {
                    this->editorModel.send(CommandText("mapobj.button").argument(name).integer(slot).text());
                });
                menu->set_child(*items);
                cell->set_popover(*menu);
            }
            grid->attach(*cell, (slot - 1) % 7, (slot - 1) / 7);
        }
        return *grid;
    }

    Gtk::Widget& MapObjectPanel::fileView() {
        auto* content = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
        for (const auto& note: this->editorModel.layerNotes) {
            if (!note.object.empty()) {
                continue;
            }
            auto* text = Gtk::make_managed<Gtk::Label>(note.text);
            text->set_wrap(true);
            text->set_xalign(0);
            text->add_css_class(note.level == "error" ? "error" : "warning");
            content->append(*text);
        }
        const auto& layer = this->editorModel.layerRow;
        auto* text = Gtk::make_managed<Gtk::TextView>();
        text->set_name("mapobj.iniText");
        text->set_editable(false);
        text->set_monospace(true);
        text->get_buffer()->set_text(layer.iniText.empty() ? "(no map.ini: the map has no objects of its own)"
                                                           : layer.iniText);
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(*text);
        scroll->set_max_content_height(320);
        scroll->set_propagate_natural_height(true);
        content->append(*scroll);
        std::string counts;
        if (layer.errorCount + layer.warningCount > 0) {
            counts = "  (" + std::to_string(layer.errorCount) + " errors, " + std::to_string(layer.warningCount) +
                     " warnings)";
        }
        auto* expander = Gtk::make_managed<Gtk::Expander>("map.ini" + counts);
        expander->set_name("mapobj.file");
        expander->set_child(*content);
        expander->set_margin_top(10);
        return *expander;
    }
}
