#include "views/new_map_dialog.h"

#include "core/number_text.h"
#include "model/new_map_sizes.h"
#include "views/help_mark.h"

#include <algorithm>
#include <charconv>

namespace end_editor::client {

    namespace {
        std::vector<std::pair<std::string, std::string>> textureChoices(const EditorModel& editorModel) {
            std::vector<std::pair<std::string, std::string>> choices;
            for (const auto& row: editorModel.terrainTextures) {
                if (row.available) {
                    choices.emplace_back(row.name + "  (" + row.terrainClass +
                                             (row.restrictConstruction ? ", no building" : "") + ")",
                                         row.name);
                }
            }
            return choices;
        }

        std::vector<std::pair<std::string, std::string>> startChoices() {
            std::vector<std::pair<std::string, std::string>> choices;
            for (int count = 2; count <= 8; ++count) {
                choices.emplace_back(std::to_string(count), std::to_string(count));
            }
            return choices;
        }

        std::string trimmed(std::string text) {
            const auto first = text.find_first_not_of(" \t");
            const auto last = text.find_last_not_of(" \t");
            return first == std::string::npos ? "" : text.substr(first, last - first + 1);
        }
    }

    NewMapDialog::NewMapDialog(EditorModel& editorModel, Gtk::Window& parent, std::function<void()> created) :
        editorModel(editorModel), created(std::move(created)),
        texture(textureChoices(editorModel), editorModel.newMapRow.texture, {}),
        startPositions(startChoices(), std::to_string(editorModel.newMapRow.startPositions), {}) {
        const auto& defaults = editorModel.newMapRow;
        this->set_title("New Map");
        this->set_name("newMap.sheet");
        this->set_transient_for(parent);
        this->set_modal(true);
        this->set_resizable(false);
        this->content.set_margin(16);
        this->content.set_size_request(560, -1);
        auto* title = Gtk::make_managed<Gtk::Label>("New Map");
        title->add_css_class("title-4");
        title->set_xalign(0);
        this->content.append(*title);
        this->name.set_text("New Map");
        this->name.set_name("newMap.name");
        this->name.signal_changed().connect(sigc::mem_fun(*this, &NewMapDialog::update));
        this->name.signal_activate().connect(sigc::mem_fun(*this, &NewMapDialog::create));
        this->content.append(this->name);
        const auto small = [](Gtk::Entry& entry, std::string_view text, const char* entryName) {
            entry.set_text(std::string(text));
            entry.set_name(entryName);
            entry.set_width_chars(6);
            entry.set_max_width_chars(6);
            entry.set_hexpand(false);
        };
        small(this->width, std::to_string(defaults.width), "newMap.width");
        small(this->height, std::to_string(defaults.height), "newMap.height");
        auto* sizeRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        sizeRow->append(this->width);
        sizeRow->append(*Gtk::make_managed<Gtk::Label>("×"));
        sizeRow->append(this->height);
        sizeRow->append(this->sizesBox);
        sizeRow->append(this->help("size"));
        this->field("Size (cells)", *sizeRow);
        small(this->border, std::to_string(defaults.border), "newMap.border");
        this->border.signal_changed().connect(sigc::mem_fun(*this, &NewMapDialog::fillSizes));
        auto* borderRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        borderRow->append(this->border);
        borderRow->append(this->help("border"));
        this->field("Border (cells)", *borderRow);
        this->fillSizes();
        small(this->baseHeight, NumberText{}.format(defaults.baseHeight), "newMap.baseHeight");
        auto* heightRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        heightRow->append(this->baseHeight);
        auto* heightNote = Gtk::make_managed<Gtk::Label>("world units (0 to 159.375)");
        heightNote->add_css_class("dim-label");
        heightRow->append(*heightNote);
        heightRow->append(this->help("base_height"));
        this->field("Base height", *heightRow);
        this->texture.set_name("newMap.texture");
        auto* textureRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        this->texture.set_hexpand(true);
        textureRow->append(this->texture);
        textureRow->append(this->help("texture"));
        this->field("Texture", *textureRow);
        this->startPositions.set_name("newMap.startPositions");
        auto* startRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        startRow->append(this->startPositions);
        startRow->append(this->help("start_positions"));
        this->field("Start positions", *startRow);
        const auto noteRow = [this](const std::string& text, std::string_view term) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* label = Gtk::make_managed<Gtk::Label>(text);
            label->add_css_class("dim-label");
            label->add_css_class("caption");
            label->set_xalign(0);
            label->set_wrap(true);
            row->append(*label);
            row->append(this->help(term));
            this->content.append(*row);
        };
        noteRow("Default Water at " + std::to_string(defaults.waterHeight) + " world units over the whole map",
                "default_water");
        noteRow(std::to_string(defaults.sides) +
                    " sides: neutral, PlyrCivilian and a Skirmish side per playable faction",
                "sides");
        noteRow("Lighting and time of day from the game's GameData.ini", "lighting");
        this->targetText.set_wrap(true);
        this->targetText.set_xalign(0);
        this->targetText.set_selectable(true);
        this->targetText.add_css_class("dim-label");
        this->targetText.add_css_class("caption");
        this->content.append(this->targetText);
        this->conflictText.set_name("newMap.conflict");
        this->conflictText.add_css_class("warning");
        this->conflictText.set_xalign(0);
        this->conflictText.set_wrap(true);
        this->content.append(this->conflictText);
        this->errorText.set_name("newMap.error");
        this->errorText.add_css_class("error");
        this->errorText.set_xalign(0);
        this->errorText.set_wrap(true);
        this->content.append(this->errorText);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        buttons->set_margin_top(12);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->set_name("newMap.cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        buttons->append(*cancel);
        this->createAction.set_name("newMap.create");
        this->createAction.add_css_class("suggested-action");
        this->createAction.signal_clicked().connect(sigc::mem_fun(*this, &NewMapDialog::create));
        buttons->append(this->createAction);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->set_default_widget(this->createAction);
        this->connection = editorModel.changed.connect(sigc::mem_fun(*this, &NewMapDialog::changed));
        this->update();
        this->name.grab_focus();
    }

    NewMapDialog::~NewMapDialog() {
        this->connection.disconnect();
    }

    Gtk::Entry& NewMapDialog::nameEntry() {
        return this->name;
    }

    Gtk::Button& NewMapDialog::createButton() {
        return this->createAction;
    }

    Gtk::Widget& NewMapDialog::help(std::string_view term) {
        // The "?" of a New Map term (subject new_map: the texture tools have a "texture" of their own).
        const auto* found = this->editorModel.editorTerm("new_map/" + std::string(term));
        if (!found) {
            found = this->editorModel.editorTerm(term);
        }
        if (found) {
            return *Gtk::make_managed<HelpMark>(found->title, found->help);
        }
        return *Gtk::make_managed<Gtk::Box>();
    }

    void NewMapDialog::field(std::string_view label, Gtk::Widget& widget) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
        text->set_size_request(130, -1);
        text->set_xalign(0);
        text->add_css_class("dim-label");
        row->append(*text);
        row->append(widget);
        this->content.append(*row);
    }

    void NewMapDialog::fillSizes() {
        while (auto* child = this->sizesBox.get_first_child()) {
            this->sizesBox.remove(*child);
        }
        int border = this->editorModel.newMapRow.border;
        const std::string typed = trimmed(this->border.get_text());
        std::from_chars(typed.data(), typed.data() + typed.size(), border);
        const auto offered = NewMapSizes{}.sizes(this->editorModel.newMapRow, border);
        std::vector<std::pair<std::string, std::string>> choices;
        for (const int side: offered) {
            const auto text = std::to_string(side) + " × " + std::to_string(side);
            choices.emplace_back(side == offered.back() ? text + " (the largest)" : text, std::to_string(side));
        }
        auto* presets = Gtk::make_managed<ChoiceDropDown>(choices, "", [this](std::string_view side) {
            this->width.set_text(std::string(side));
            this->height.set_text(std::string(side));
        });
        presets->set_name("newMap.sizes");
        presets->set_tooltip_text("The sizes that fit this border");
        this->sizesBox.append(*presets);
    }

    std::string NewMapDialog::mapName() const {
        return trimmed(this->name.get_text());
    }

    std::filesystem::path NewMapDialog::target() const {
        const auto mapName = this->mapName();
        return this->editorModel.userMapsFolder() / mapName / (mapName + ".endmap");
    }

    bool NewMapDialog::exists() const {
        std::error_code error;
        return !this->mapName().empty() && std::filesystem::exists(this->target(), error);
    }

    void NewMapDialog::update() {
        const auto mapName = this->mapName();
        this->targetText.set_text("Saved in the game's Maps folder: " + this->target().string());
        const bool exists = this->exists();
        this->conflictText.set_text(exists ? mapName + " already exists in the Maps folder. Replace it?" : "");
        this->conflictText.set_visible(exists);
        this->createAction.set_label(exists ? "Replace" : "Create");
        this->createAction.set_sensitive(!mapName.empty());
        const auto& editorRow = this->editorModel.mapEditorRow;
        const std::string error = this->sent && editorRow.noteKind == "error" ? editorRow.note : "";
        this->errorText.set_text(error);
        this->errorText.set_visible(!error.empty());
    }

    void NewMapDialog::changed(const ChangeSet& changeSet) {
        if (!changeSet.any({Change::editor, Change::mapEdit, Change::map})) {
            return;
        }
        this->update();
        // Made and opened: the map's saved path is the target.
        if (this->sent && this->editorModel.mapEditState.savedPath == this->target().string() &&
            this->editorModel.canEditMap()) {
            this->sent = false;
            if (this->created) {
                this->created();
            }
            this->close();
        }
    }

    void NewMapDialog::create() {
        const auto mapName = this->mapName();
        const auto textureName = this->texture.selectedValue();
        const auto starts = this->startPositions.selectedValue();
        if (mapName.empty() || textureName.empty() || starts.empty()) {
            return;
        }
        this->sent = true;
        // The numbers as typed (a comma read as the decimal point): the core checks them and says why not.
        std::string baseHeight = trimmed(this->baseHeight.get_text());
        std::replace(baseHeight.begin(), baseHeight.end(), ',', '.');
        this->editorModel.createMap(mapName,
                                    trimmed(this->width.get_text()),
                                    trimmed(this->height.get_text()),
                                    trimmed(this->border.get_text()),
                                    baseHeight,
                                    textureName,
                                    std::stoi(starts),
                                    this->exists());
    }
}
