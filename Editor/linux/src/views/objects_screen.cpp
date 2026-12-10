#include "views/objects_screen.h"

#include "core/command_text.h"

#include <gtk/gtk.h>
#include <gtkmm/columnviewcolumn.h>
#include <gtkmm/signallistitemfactory.h>
#include <glibmm/main.h>
#include <gtkmm/textview.h>

#include <algorithm>
#include <cctype>
#include <map>

namespace end_editor::client {

    namespace {
        constexpr auto mapLayerSide = "\x01map";

        bool containsWithoutCase(std::string_view text, std::string_view part) {
            const auto found =
                std::search(text.begin(), text.end(), part.begin(), part.end(), [](char left, char right) {
                    return std::tolower(static_cast<unsigned char>(left)) ==
                           std::tolower(static_cast<unsigned char>(right));
                });
            return part.empty() || found != text.end();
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

        const ObjectRow* rowOf(const Glib::RefPtr<const Glib::ObjectBase>& item) {
            const auto objectListItem = std::dynamic_pointer_cast<const ObjectListItem>(item);
            return objectListItem ? &objectListItem->objectRow : nullptr;
        }

        // The C object of a list item, back to its row (the wrapper glibmm keeps on it).
        const ObjectRow* rowOf(gpointer item) {
            auto* objectBase = Glib::ObjectBase::_get_current_wrapper(static_cast<GObject*>(item));
            const auto* objectListItem = dynamic_cast<const ObjectListItem*>(objectBase);
            return objectListItem ? &objectListItem->objectRow : nullptr;
        }

        gboolean filterItem(gpointer item, gpointer screen) {
            const auto* objectRow = rowOf(item);
            return objectRow != nullptr && static_cast<const ObjectsScreen*>(screen)->showsRow(*objectRow);
        }

        int compareItems(gconstpointer left, gconstpointer right, gpointer comparer) {
            const auto* leftRow = rowOf(const_cast<gpointer>(left));
            const auto* rightRow = rowOf(const_cast<gpointer>(right));
            if (leftRow == nullptr || rightRow == nullptr) {
                return 0;
            }
            return (*static_cast<std::function<int(const ObjectRow&, const ObjectRow&)>*>(comparer))(*leftRow,
                                                                                                     *rightRow);
        }
    }

    ObjectsScreen::ObjectsScreen(EditorModel& editorModel, Gtk::Window& window) :
        Gtk::Box(Gtk::Orientation::HORIZONTAL, 0), editorModel(editorModel), modelPreview(editorModel),
        panel(editorModel, window) {
        this->set_name("objects");
        this->sideList.set_name("objects.sides");
        this->sideList.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
            if (this->fillingSides || row == nullptr) {
                return;
            }
            const std::string name = row->get_name();
            if (name == "objects.side.all") {
                this->side.reset();
            } else {
                this->side = name.substr(std::string("objects.side.").size());
            }
            this->fillTable();
        });
        this->sidesScroll.set_child(this->sideList);
        this->sidesScroll.set_size_request(220, -1);
        this->sidesScroll.set_margin(6);
        this->append(this->sidesScroll);

        this->searchEntry.set_name("objects.search");
        this->searchEntry.set_placeholder_text("Name, model or KindOf");
        this->searchEntry.set_tooltip_text("Name, model or KindOf");
        this->searchEntry.signal_search_changed().connect([this] {
            gtk_filter_changed(this->filter->gobj(), GTK_FILTER_CHANGE_DIFFERENT);
        });
        this->center.append(this->searchEntry);
        this->store = Gio::ListStore<ObjectListItem>::create();
        this->filter = Glib::wrap(GTK_FILTER(gtk_custom_filter_new(&filterItem, this, nullptr)));
        this->filtered = Gtk::FilterListModel::create(this->store, this->filter);
        this->sorted = Gtk::SortListModel::create(this->filtered, this->table.get_sorter());
        this->selection = Gtk::SingleSelection::create(this->sorted);
        this->selection->set_autoselect(false);
        this->selection->set_can_unselect(true);
        this->selection->property_selected().signal_changed().connect([this] {
            this->showSelected();
        });
        this->table.set_model(this->selection);
        this->table.set_name("objects.table");
        this->table.set_show_column_separators(false);
        this->addColumn(
            "Layer",
            [](const ObjectRow& objectRow) {
                return layerLabel(objectRow.layer);
            },
            82,
            false);
        this->addColumn(
            "Name",
            [](const ObjectRow& objectRow) {
                return objectRow.name;
            },
            0,
            false);
        this->addColumn(
            "Name in game",
            [](const ObjectRow& objectRow) {
                std::string text = objectRow.displayText;
                text.erase(std::remove(text.begin(), text.end(), '&'), text.end());
                return text;
            },
            140,
            false);
        this->addColumn(
            "Side",
            [](const ObjectRow& objectRow) {
                return objectRow.side;
            },
            90,
            false);
        this->addColumn(
            "Sorting",
            [](const ObjectRow& objectRow) {
                return objectRow.editorSorting;
            },
            90,
            false);
        this->addColumn(
            "Cost",
            [](const ObjectRow& objectRow) {
                return std::to_string(objectRow.buildCost);
            },
            50,
            true);
        this->addColumn(
            "Model",
            [](const ObjectRow& objectRow) {
                return objectRow.model;
            },
            110,
            false);
        this->tableScroll.set_child(this->table);
        this->tableScroll.set_vexpand(true);
        this->center.append(this->tableScroll);
        this->center.set_hexpand(true);
        this->center.set_margin_top(6);
        this->center.set_margin_bottom(6);
        this->append(this->center);

        this->right.set_margin(8);
        this->right.set_size_request(440, -1);
        this->right.set_hexpand(false);
        this->right.append(this->modelPreview);
        this->title.add_css_class("title-4");
        this->title.set_xalign(0);
        this->title.set_wrap(true);
        this->title.set_name("objects.title");
        this->details.append(this->title);
        this->details.append(this->panel);
        this->details.append(this->definition);
        this->details.set_margin_end(10);
        this->detailsScroll.set_child(this->details);
        this->detailsScroll.set_vexpand(true);
        // EXTERNAL: the details take the column's width, they do not widen it.
        this->detailsScroll.set_policy(Gtk::PolicyType::EXTERNAL, Gtk::PolicyType::AUTOMATIC);
        this->right.append(this->detailsScroll);
        this->note.set_name("objects.note");
        this->note.set_wrap(true);
        this->note.set_xalign(0);
        this->note.add_css_class("dim-label");
        this->right.append(this->note);
        this->append(this->right);
        this->refresh(ChangeSet{Change::objects, Change::editor, Change::preview});
    }

    void ObjectsScreen::scrollTo(guint position) {
        // Once laid out: the adjustment knows the list's height then.
        Glib::signal_idle().connect_once([this, position] {
            const auto adjustment = this->tableScroll.get_vadjustment();
            const auto count = this->sorted->get_n_items();
            if (!adjustment || count == 0) {
                return;
            }
            const double rowHeight = adjustment->get_upper() / double(count);
            adjustment->set_value(std::clamp(rowHeight * position - adjustment->get_page_size() / 3,
                                             adjustment->get_lower(),
                                             adjustment->get_upper() - adjustment->get_page_size()));
        });
    }

    bool ObjectsScreen::showsRow(const ObjectRow& objectRow) const {
        if (this->side) {
            const bool sideMatches =
                *this->side == mapLayerSide ? !objectRow.layer.empty() : objectRow.side == *this->side;
            if (!sideMatches) {
                return false;
            }
        }
        const std::string search = this->searchEntry.get_text();
        return containsWithoutCase(objectRow.name, search) || containsWithoutCase(objectRow.model, search) ||
               containsWithoutCase(objectRow.kindOf, search);
    }

    void ObjectsScreen::addColumn(const char* title,
                                  std::function<std::string(const ObjectRow&)> text,
                                  int width,
                                  bool numeric) {
        auto factory = Gtk::SignalListItemFactory::create();
        factory->signal_setup().connect([numeric](const Glib::RefPtr<Gtk::ListItem>& listItem) {
            auto* label = Gtk::make_managed<Gtk::Label>();
            label->set_xalign(numeric ? 1 : 0);
            label->set_ellipsize(Pango::EllipsizeMode::END);
            listItem->set_child(*label);
        });
        factory->signal_bind().connect([text](const Glib::RefPtr<Gtk::ListItem>& listItem) {
            auto* label = dynamic_cast<Gtk::Label*>(listItem->get_child());
            const auto* objectRow = rowOf(listItem->get_item());
            if (label == nullptr || objectRow == nullptr) {
                return;
            }
            label->set_text(text(*objectRow));
            // Objects of the open map (copies, changed, its own) in purple, like Warcraft III's object editor.
            if (objectRow->layer.empty()) {
                label->remove_css_class("changed-in-session");
            } else {
                label->add_css_class("changed-in-session");
            }
        });
        auto column = Gtk::ColumnViewColumn::create(title, factory);
        // 0: the column takes what the fixed ones leave.
        if (width > 0) {
            column->set_fixed_width(width);
        } else {
            column->set_expand(true);
        }
        column->set_resizable(true);
        auto& comparer = this->comparers.emplace_back([text, numeric](const ObjectRow& left, const ObjectRow& right) {
            if (numeric) {
                return left.buildCost < right.buildCost ? -1 : (left.buildCost > right.buildCost ? 1 : 0);
            }
            const auto leftText = text(left);
            const auto rightText = text(right);
            return leftText < rightText ? -1 : (leftText > rightText ? 1 : 0);
        });
        column->set_sorter(Glib::wrap(GTK_SORTER(gtk_custom_sorter_new(&compareItems, &comparer, nullptr))));
        this->table.append_column(column);
    }

    ModelPreview& ObjectsScreen::preview() {
        return this->modelPreview;
    }

    MapObjectPanel& ObjectsScreen::mapObjectPanel() {
        return this->panel;
    }

    Gtk::SearchEntry& ObjectsScreen::search() {
        return this->searchEntry;
    }

    Gtk::ListBox& ObjectsScreen::sides() {
        return this->sideList;
    }

    std::optional<ObjectRow> ObjectsScreen::selected() const {
        const auto item = std::dynamic_pointer_cast<ObjectListItem>(this->selection->get_selected_item());
        if (!item) {
            return std::nullopt;
        }
        return item->objectRow;
    }

    bool ObjectsScreen::select(std::string_view name) {
        for (int pass = 0; pass < 2; ++pass) {
            for (guint position = 0; position < this->sorted->get_n_items(); ++position) {
                const auto item = std::dynamic_pointer_cast<ObjectListItem>(this->sorted->get_object(position));
                if (item && item->objectRow.name == name) {
                    this->selection->set_selected(position);
                    this->scrollTo(position);
                    return true;
                }
            }
            this->searchEntry.set_text("");
            this->side.reset();
            gtk_filter_changed(this->filter->gobj(), GTK_FILTER_CHANGE_LESS_STRICT);
        }
        return false;
    }

    void ObjectsScreen::fillSides() {
        this->fillingSides = true;
        while (auto* child = this->sideList.get_first_child()) {
            this->sideList.remove(*child);
        }
        const auto add = [this](std::string_view name, std::string_view label) {
            auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
            text->set_xalign(0);
            text->set_ellipsize(Pango::EllipsizeMode::END);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*text);
            row->set_name("objects.side." + std::string(name));
            this->sideList.append(*row);
            return row;
        };
        auto* all = add("all", "All objects (" + std::to_string(this->editorModel.objects.size()) + ")");
        Gtk::ListBoxRow* chosen = this->side ? nullptr : all;
        if (this->editorModel.canEditMap()) {
            const auto own =
                std::count_if(this->editorModel.objects.begin(), this->editorModel.objects.end(), [](const auto& row) {
                    return !row.layer.empty();
                });
            auto* map =
                add(mapLayerSide, "This map: " + this->editorModel.mapScene.name + " (" + std::to_string(own) + ")");
            if (this->side == mapLayerSide) {
                chosen = map;
            }
        }
        std::map<std::string, int> counts;
        for (const auto& objectRow: this->editorModel.objects) {
            ++counts[objectRow.side];
        }
        std::vector<std::pair<std::string, int>> ordered(counts.begin(), counts.end());
        std::stable_sort(ordered.begin(), ordered.end(), [](const auto& left, const auto& right) {
            return left.second > right.second;
        });
        for (const auto& [sideName, count]: ordered) {
            auto* row =
                add(sideName,
                    (sideName.empty() ? std::string("(no side)") : sideName) + " (" + std::to_string(count) + ")");
            if (this->side == sideName) {
                chosen = row;
            }
        }
        if (chosen == nullptr) {
            this->side.reset();
            chosen = all;
        }
        this->sideList.select_row(*chosen);
        this->fillingSides = false;
    }

    void ObjectsScreen::fillTable() {
        const auto before = this->selected();
        std::vector<Glib::RefPtr<ObjectListItem>> items;
        items.reserve(this->editorModel.objects.size());
        for (const auto& objectRow: this->editorModel.objects) {
            items.push_back(ObjectListItem::create(objectRow));
        }
        this->store->splice(0, this->store->get_n_items(), items);
        gtk_filter_changed(this->filter->gobj(), GTK_FILTER_CHANGE_DIFFERENT);
        if (before) {
            for (guint position = 0; position < this->sorted->get_n_items(); ++position) {
                const auto item = std::dynamic_pointer_cast<ObjectListItem>(this->sorted->get_object(position));
                if (item && item->objectRow.name == before->name) {
                    this->selection->set_selected(position);
                    break;
                }
            }
        }
        this->showSelected();
    }

    void ObjectsScreen::showSelected() {
        const auto current = this->selected();
        // Rebuilt only when what it shows changed (a store read after every command would take a field's focus).
        std::string key;
        if (current) {
            const auto& row = *current;
            key = row.name + "|" + row.layer + "|" + row.displayText + "|" + row.mapChanged + "|" + row.changedSlots +
                  "|" + std::to_string(row.buildCost) + "|" + std::to_string(row.buildTime) + "|" +
                  std::to_string(row.scale) + "|" + std::to_string(row.tintR) + std::to_string(row.tintG) +
                  std::to_string(row.tintB) + "|" + std::to_string(row.maxHealth) + "|" + row.armor + "|" +
                  row.commandSet + "|" + (this->editorModel.canEditMap() ? "map" : "") + "|" +
                  std::to_string(this->editorModel.layerRow.revision) + "|" +
                  std::to_string(this->editorModel.mapEditState.undoCount) + "/" +
                  std::to_string(this->editorModel.mapEditState.redoCount) + "|" +
                  this->editorModel.mapEditorRow.noteKind + "|" + std::to_string(this->editorModel.armors.size());
            for (const auto& slot: this->editorModel.slots(row)) {
                key += "," + slot;
            }
        }
        if (key == this->shownDetails && !key.empty()) {
            return;
        }
        this->shownDetails = key;
        while (auto* child = this->definition.get_first_child()) {
            this->definition.remove(*child);
        }
        if (!current) {
            this->title.set_text("Select an object");
            this->title.add_css_class("dim-label");
            this->panel.set_visible(false);
            this->modelPreview.set_visible(false);
            return;
        }
        const auto& row = *current;
        this->title.remove_css_class("dim-label");
        this->panel.set_visible(true);
        this->modelPreview.set_visible(true);
        // Its Scale and ColorTint on the open map, as the game draws it.
        auto& playback = this->modelPreview.renderer().previewPlayback;
        playback.scale = row.scale > 0 ? float(row.scale) : 1.0f;
        playback.tint = glm::vec3(row.tintR, row.tintG, row.tintB);
        this->editorModel.showModel(row);
        // What a right click on a map places.
        this->editorModel.send(CommandText("placement.template").argument(row.name).text());
        std::string displayText = row.displayText;
        displayText.erase(std::remove(displayText.begin(), displayText.end(), '&'), displayText.end());
        this->title.set_text(displayText.empty() ? row.name : row.name + "  ·  " + displayText);
        this->panel.build(row);
        const auto heading = [this](std::string_view text) {
            auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
            label->add_css_class("heading");
            label->set_xalign(0);
            label->set_margin_top(8);
            this->definition.append(*label);
        };
        const auto field = [this](std::string_view label, std::string_view value, std::string_view name = {}) {
            auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
            text->set_xalign(0);
            text->set_size_request(110, -1);
            text->add_css_class("dim-label");
            line->append(*text);
            auto* shown = Gtk::make_managed<Gtk::Label>(value.empty() ? std::string("-") : std::string(value));
            shown->set_xalign(0);
            shown->set_selectable(true);
            shown->set_wrap(true);
            if (!name.empty()) {
                shown->set_name(std::string(name));
            }
            line->append(*shown);
            this->definition.append(*line);
        };
        heading("Definition");
        field("Definition", row.definition);
        if (!row.parent.empty()) {
            field("Copies", row.parent);
        }
        field("Side", row.side);
        field("Editor sorting", row.editorSorting);
        field("Buildable", row.buildable);
        field("Model", row.model, "objects.model");
        heading("KindOf");
        auto* kindOf = Gtk::make_managed<Gtk::Label>(row.kindOf.empty() ? "-" : row.kindOf);
        kindOf->set_wrap(true);
        kindOf->set_xalign(0);
        kindOf->set_selectable(true);
        this->definition.append(*kindOf);
        heading("Source");
        auto* source = Gtk::make_managed<Gtk::Label>(row.sourceFile + ":" + std::to_string(row.line));
        source->set_name("objects.source");
        source->set_xalign(0);
        source->set_selectable(true);
        source->add_css_class("monospace");
        source->set_wrap(true);
        this->definition.append(*source);
        if (this->editorModel.canEditMap()) {
            this->definition.append(this->panel.fileView());
        }
    }

    void ObjectsScreen::refresh(const ChangeSet& changeSet) {
        if (changeSet.any({Change::objects, Change::map, Change::mapEdit, Change::layer})) {
            if (changeSet.any({Change::objects, Change::map, Change::layer})) {
                this->fillSides();
                this->fillTable();
            }
            this->showSelected();
        }
        if (changeSet.has(Change::editor)) {
            const auto& row = this->editorModel.mapEditorRow;
            this->note.set_text(row.note);
            if (row.noteKind == "error") {
                this->note.add_css_class("error");
            } else {
                this->note.remove_css_class("error");
            }
            this->showSelected();
        }
        this->modelPreview.refresh(changeSet);
    }
}
