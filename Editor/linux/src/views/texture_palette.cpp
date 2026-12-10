#include "views/texture_palette.h"

#include "core/command_text.h"
#include "views/help_mark.h"
#include "views/texture_swatch.h"

#include <gtkmm/button.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/label.h>
#include <gtkmm/levelbar.h>
#include <gtkmm/overlay.h>

#include <algorithm>

namespace end_editor::client {

    namespace {
        constexpr auto restrictMark = "⊘";
    }

    TexturePalette::TexturePalette(EditorModel& editorModel) : editorModel(editorModel) {
        this->set_name("textures.palette");
        this->content.set_margin(8);
        this->scroll.set_child(this->content);
        this->scroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        this->scroll.set_size_request(660, 480);
        this->set_child(this->scroll);
        this->signal_show().connect([this] {
            this->refresh();
        });
    }

    void TexturePalette::refresh() {
        const auto& texture = this->editorModel.mapEditorRow.texture;
        // A changed texture list (its swatches came) shows as another count or the swatch revision in the status.
        const std::size_t textures = this->editorModel.terrainTextures.size() * 1000003 +
                                     std::size_t(this->editorModel.statusRow.textureSwatchRevision);
        if (this->built && textures == this->builtTextures && texture == this->builtTexture &&
            this->editorModel.textureUsage.revision == this->builtUsage) {
            return;
        }
        this->built = true;
        this->builtTextures = textures;
        this->builtTexture = texture;
        this->builtUsage = this->editorModel.textureUsage.revision;
        ++this->builds;
        while (auto* child = this->content.get_first_child()) {
            this->content.remove(*child);
        }
        // The terms of the palette, each with its "?".
        auto* legend = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        const auto term = [this, legend](const std::string& label, const std::string& key) {
            auto* text = Gtk::make_managed<Gtk::Label>(label);
            text->add_css_class("dim-label");
            legend->append(*text);
            if (const auto* found = this->editorModel.editorTerm("terrain/" + key)) {
                legend->append(*Gtk::make_managed<HelpMark>(found->title, found->help));
            }
            legend->append(*Gtk::make_managed<Gtk::Label>("  "));
        };
        term("Class", "texture_class");
        term(std::string(restrictMark) + " RestrictConstruction", "restrict_construction");
        term("BlendEdges", "blend_edges");
        term("Blend tile", "blend_tile");
        term("Limits", "texture_limits");
        term("Optimize", "optimize");
        this->content.append(*legend);
        this->content.append(this->usageLine());
        if (this->editorModel.terrainTextures.empty()) {
            auto* none = Gtk::make_managed<Gtk::Label>("No Terrain.ini types: open a game folder");
            none->add_css_class("dim-label");
            this->content.append(*none);
            return;
        }
        // Grouped by Class in the order the classes first come in Terrain.ini.
        std::vector<std::string> classes;
        for (const auto& row: this->editorModel.terrainTextures) {
            if (std::find(classes.begin(), classes.end(), row.terrainClass) == classes.end()) {
                classes.push_back(row.terrainClass);
            }
        }
        for (const auto& terrainClass: classes) {
            auto* header = Gtk::make_managed<Gtk::Label>(terrainClass.empty() ? "(no Class)" : terrainClass);
            header->add_css_class("heading");
            header->set_xalign(0);
            header->set_margin_top(6);
            this->content.append(*header);
            auto* tiles = Gtk::make_managed<Gtk::FlowBox>();
            tiles->set_selection_mode(Gtk::SelectionMode::NONE);
            tiles->set_max_children_per_line(30);
            tiles->set_homogeneous(true);
            for (const auto& row: this->editorModel.terrainTextures) {
                if (row.terrainClass != terrainClass) {
                    continue;
                }
                const auto refusal = this->editorModel.textureRefusals.find(row.name);
                tiles->append(
                    this->tile(row,
                               row.name == texture,
                               refusal == this->editorModel.textureRefusals.end() ? nullptr : &refusal->second));
            }
            this->content.append(*tiles);
        }
    }

    Gtk::Widget& TexturePalette::usageLine() {
        const auto& usage = this->editorModel.textureUsage;
        auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        line->set_margin_bottom(6);
        const bool open = this->editorModel.canEditMap();
        auto* text =
            Gtk::make_managed<Gtk::Label>(open ? "Terrain texture: " + std::to_string(usage.atlasPercent) + "% used"
                                               : "Terrain texture: no map open");
        text->set_name("textures.usage");
        line->append(*text);
        auto* bar = Gtk::make_managed<Gtk::LevelBar>();
        bar->set_min_value(0);
        bar->set_max_value(100);
        bar->set_value(std::clamp(usage.atlasPercent, 0, 100));
        bar->set_size_request(120, -1);
        bar->set_valign(Gtk::Align::CENTER);
        bar->add_offset_value("full", 85);
        line->append(*bar);
        std::string help;
        if (const auto* term = this->editorModel.editorTerm("terrain/texture_usage")) {
            help = term->help;
        }
        if (!usage.closestNote.empty()) {
            help += "\n\n" + usage.closestNote;
        }
        line->append(*Gtk::make_managed<HelpMark>("Terrain texture", help));
        return *line;
    }

    Gtk::Widget&
    TexturePalette::tile(const TerrainTextureRow& terrainTextureRow, bool chosen, const std::string* refusal) {
        const bool paintable = terrainTextureRow.available && !terrainTextureRow.blendEdges;
        auto* stack = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        stack->append(*Gtk::make_managed<TextureSwatch>(terrainTextureRow, 56));
        auto* name = Gtk::make_managed<Gtk::Label>(terrainTextureRow.name);
        name->set_ellipsize(Pango::EllipsizeMode::END);
        name->set_max_width_chars(11);
        name->add_css_class("caption");
        stack->append(*name);
        auto* button = Gtk::make_managed<Gtk::Button>();
        button->set_child(*stack);
        button->set_name("textures.palette." + terrainTextureRow.name);
        button->set_sensitive(paintable);
        std::string tip = terrainTextureRow.texture;
        if (!terrainTextureRow.available) {
            tip += " (not in the game's files)";
        }
        if (terrainTextureRow.blendEdges) {
            tip += " (BlendEdges)";
        }
        if (refusal && paintable) {
            tip += "\n" + *refusal;
        }
        button->set_tooltip_text(tip);
        if (chosen) {
            button->add_css_class("suggested-action");
        } else {
            button->add_css_class("flat");
        }
        if (!paintable || refusal) {
            button->set_opacity(0.45);
        }
        const std::string textureName = terrainTextureRow.name;
        button->signal_clicked().connect([this, textureName] {
            this->editorModel.send(CommandText("terrain.texture").argument(textureName).text());
            this->popdown();
        });
        auto* tile = Gtk::make_managed<Gtk::Overlay>();
        tile->set_child(*button);
        if (terrainTextureRow.restrictConstruction) {
            auto* mark = Gtk::make_managed<Gtk::Label>(restrictMark);
            mark->add_css_class("error");
            mark->set_halign(Gtk::Align::START);
            mark->set_valign(Gtk::Align::START);
            mark->set_margin_start(6);
            mark->set_margin_top(4);
            mark->set_can_target(false);
            tile->add_overlay(*mark);
        }
        if (!terrainTextureRow.help.empty()) {
            auto* help = Gtk::make_managed<HelpMark>(terrainTextureRow.name,
                                                     refusal ? terrainTextureRow.help + "\n\n" + *refusal
                                                             : terrainTextureRow.help);
            help->set_halign(Gtk::Align::END);
            help->set_valign(Gtk::Align::START);
            tile->add_overlay(*help);
        }
        return *tile;
    }
}
