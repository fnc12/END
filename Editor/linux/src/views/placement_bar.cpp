#include "views/placement_bar.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "model/tool_kinds.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"
#include "views/help_mark.h"
#include "views/texture_swatch.h"

#include <cmath>

namespace end_editor::client {

    namespace {
        std::string barTool(std::string_view tool) {
            if (isHeightTool(tool)) {
                return "heights";
            }
            if (isTextureTool(tool)) {
                return "textures";
            }
            return std::string(tool);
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

    PlacementBar::PlacementBar(EditorModel& editorModel, std::function<void()> saveAs) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 4), editorModel(editorModel),
        toolChoice({{"Object", "object"},
                    {"Waypoint", "waypoint"},
                    {"Road", "road"},
                    {"Bridge", "bridge"},
                    {"Polygon Trigger", "polygon"},
                    {"Water", "water"},
                    {"Heights", "heights"},
                    {"Textures", "textures"}},
                   "object",
                   [this](std::string_view tool) {
                       if (tool == "water") {
                           this->editorModel.send("terrain.tool\twater");
                       } else if (tool == "heights") {
                           this->editorModel.send("terrain.tool\t" + this->editorModel.lastHeightTool);
                       } else if (tool == "textures") {
                           this->editorModel.send("terrain.tool\t" + this->editorModel.lastTextureTool);
                       } else {
                           this->editorModel.send("placement." + std::string(tool));
                       }
                   }),
        objectPicker(editorModel), texturePalette(editorModel) {
        this->set_name("placement");
        this->set_margin_start(10);
        this->set_margin_end(10);
        this->set_margin_top(6);
        this->toolChoice.set_tooltip_text("What a right click on the map places");
        this->toolChoice.set_name("placement.tool");
        this->toolRow.append(this->toolChoice);
        // The note takes what the tools and the actions leave on their line; its tooltip has all of it.
        this->note.set_hexpand(true);
        this->note.set_xalign(1);
        this->note.set_ellipsize(Pango::EllipsizeMode::END);
        this->note.set_name("placement.note");
        this->note.add_css_class("dim-label");
        this->toolRow.append(this->note);
        this->undoButton.set_tooltip_text("Undo (Ctrl+Z)");
        this->undoButton.set_name("placement.undo");
        this->undoButton.signal_clicked().connect([this] {
            this->editorModel.undo();
        });
        this->redoButton.set_tooltip_text("Redo (Ctrl+Y)");
        this->redoButton.set_name("placement.redo");
        this->redoButton.signal_clicked().connect([this] {
            this->editorModel.redo();
        });
        this->saveAsButton.set_tooltip_text("Save the map with its edits and preview (Ctrl+Shift+S)");
        this->saveAsButton.set_name("placement.saveAs");
        this->saveAsButton.signal_clicked().connect(std::move(saveAs));
        this->edited.add_css_class("warning");
        this->actions.append(this->undoButton);
        this->actions.append(this->redoButton);
        this->actions.append(this->saveAsButton);
        this->actions.append(this->edited);
        this->append(this->toolRow);
        this->options.set_hexpand(true);
        this->optionsRow.set_margin_top(2);
        this->optionsRow.append(this->options);
        this->optionsRow.append(this->actions);
        this->append(this->optionsRow);
        this->objectPicker.set_parent(*this);
        this->texturePalette.set_parent(*this);
        this->objectPicker.set_position(Gtk::PositionType::TOP);
        this->texturePalette.set_position(Gtk::PositionType::TOP);
        this->refresh(ChangeSet{Change::editor, Change::mapEdit});
    }

    PlacementBar::~PlacementBar() {
        this->objectPicker.unparent();
        this->texturePalette.unparent();
    }

    Gdk::Rectangle PlacementBar::boundsOf(Gtk::Widget& widget) {
        graphene_rect_t bounds;
        if (!gtk_widget_compute_bounds(widget.gobj(), GTK_WIDGET(this->gobj()), &bounds)) {
            return Gdk::Rectangle(0, 0, 1, 1);
        }
        return Gdk::Rectangle(int(bounds.origin.x),
                              int(bounds.origin.y),
                              int(bounds.size.width),
                              int(bounds.size.height));
    }

    SegmentedChoice& PlacementBar::tools() {
        return this->toolChoice;
    }

    ObjectPicker& PlacementBar::picker() {
        return this->objectPicker;
    }

    TexturePalette& PlacementBar::palette() {
        return this->texturePalette;
    }

    void PlacementBar::pressedElsewhere() {
        if (this->texturePalette.is_visible()) {
            this->texturePalette.popdown();
        }
    }

    void PlacementBar::help(std::string_view key) {
        if (const auto* term = this->editorModel.editorTerm(key)) {
            this->options.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
    }

    void PlacementBar::helpOfPolygonTerm(std::string_view term) {
        if (const auto* found = this->editorModel.polygonTriggerTerm(term)) {
            this->options.append(*Gtk::make_managed<HelpMark>(found->title, found->help));
        }
    }

    void PlacementBar::label(std::string_view text) {
        auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
        label->add_css_class("dim-label");
        label->set_margin_start(8);
        this->options.append(*label);
    }

    void PlacementBar::hint(std::string_view text) {
        // The last of a tool's options: what the mouse does. It gets what the controls before it leave.
        auto* hint = Gtk::make_managed<Gtk::Label>(std::string(text));
        hint->add_css_class("dim-label");
        hint->set_ellipsize(Pango::EllipsizeMode::END);
        hint->set_hexpand(true);
        hint->set_xalign(0);
        hint->set_margin_start(6);
        hint->set_tooltip_text(std::string(text));
        this->options.append(*hint);
    }

    std::string PlacementBar::optionsKey() const {
        const auto& row = this->editorModel.mapEditorRow;
        const NumberText numberText;
        std::string key = row.tool + "|" + row.templateName + "|" + row.team + "|" + numberText.format(row.angle) +
                          "|" + row.roadType + "|" + (row.roadStart ? "1" : "0") + "|" + row.brushShape + "|" +
                          numberText.format(row.brushWidth) + "|" + numberText.format(row.brushFeather) + "|" +
                          numberText.format(row.heightStrength) + "|" + numberText.format(row.heightTarget) + "|" +
                          std::to_string(row.smoothRate) + "|" + std::to_string(row.smoothRadius) + "|" +
                          numberText.format(row.rampWidth) + "|" + row.texture + "|" + row.passabilityMode + "|" +
                          row.waterMode + "|" + std::to_string(row.waterHeight) + "|" +
                          std::to_string(this->editorModel.polygonDraft.size()) + "|" +
                          std::to_string(this->editorModel.mapPlayers.size()) + "|" +
                          std::to_string(this->editorModel.editorTerms.size()) + "|" +
                          std::to_string(this->editorModel.terrainTextures.size()) + "|" +
                          std::to_string(this->editorModel.statusRow.textureSwatchRevision);
        return key;
    }

    void PlacementBar::buildToolOptions() {
        ++this->optionBuilds;
        while (auto* child = this->options.get_first_child()) {
            this->options.remove(*child);
        }
        this->templateButton = nullptr;
        this->textureButton = nullptr;
        const auto& row = this->editorModel.mapEditorRow;
        const auto& tool = row.tool;
        if (tool == "object") {
            this->templateButton =
                Gtk::make_managed<Gtk::Button>(row.templateName.empty() ? "Choose an object…" : row.templateName);
            this->templateButton->set_name("placement.template");
            this->templateButton->signal_clicked().connect([this] {
                this->editorModel.send("placement.pick");
            });
            this->options.append(*this->templateButton);
            this->label("Owner");
            std::vector<std::pair<std::string, std::string>> owners;
            for (const auto& player: this->editorModel.mapPlayers) {
                owners.emplace_back(playerLabel(player), player.team);
            }
            auto* owner = Gtk::make_managed<ChoiceDropDown>(owners, row.team, [this](std::string_view team) {
                this->editorModel.send(CommandText("placement.owner").argument(team).text());
            });
            owner->set_name("placement.owner");
            owner->set_tooltip_text("Placed objects belong to this player's default team");
            this->options.append(*owner);
            const double angle = row.angle;
            auto* down = Gtk::make_managed<Gtk::Button>("−");
            down->signal_clicked().connect([this, angle] {
                this->editorModel.send(CommandText("placement.angle").number(angle - 15).text());
            });
            auto* up = Gtk::make_managed<Gtk::Button>("+");
            up->signal_clicked().connect([this, angle] {
                this->editorModel.send(CommandText("placement.angle").number(angle + 15).text());
            });
            auto* shown = Gtk::make_managed<Gtk::Label>(std::to_string(int(std::lround(angle))) + "°");
            shown->set_name("placement.angle");
            this->options.append(*down);
            this->options.append(*shown);
            this->options.append(*up);
        } else if (tool == "road" || tool == "bridge") {
            const bool bridge = tool == "bridge";
            std::vector<std::pair<std::string, std::string>> types;
            for (const auto& roadType: this->editorModel.roadTypes) {
                if (roadType.bridge == bridge) {
                    types.emplace_back(roadType.name, roadType.name);
                }
            }
            auto* type =
                Gtk::make_managed<ChoiceDropDown>(types, row.roadType, [this, bridge](std::string_view chosen) {
                    this->editorModel.send(
                        CommandText(bridge ? "placement.bridge" : "placement.road").argument(chosen).text());
                });
            type->set_name("placement.road");
            this->options.append(*type);
            this->hint(row.roadStart ? "Right-click the end, Esc cancels" : "Right-click the start, then the end");
        } else if (tool == "polygon") {
            const auto draft = this->editorModel.polygonDraft.size();
            this->helpOfPolygonTerm("polygon_trigger");
            auto* close = Gtk::make_managed<Gtk::Button>("Close");
            close->set_name("placement.polygonClose");
            close->set_sensitive(draft >= 3);
            close->signal_clicked().connect([this] {
                this->editorModel.send("polygon.close");
            });
            this->options.append(*close);
            this->hint(draft == 0
                           ? "Right-click the points of a new polygon trigger"
                           : std::to_string(draft) +
                                 " points: right-click the next, or the first one (Enter) to close it; Esc cancels");
        } else if (tool == "water") {
            this->helpOfPolygonTerm("water_tool");
            auto* mode = Gtk::make_managed<SegmentedChoice>(
                std::vector<std::pair<std::string, std::string>>{{"Area", "area"}, {"Fill", "fill"}},
                row.waterMode,
                [this](std::string_view chosen) {
                    this->editorModel.send("water.mode\t" + std::string(chosen));
                });
            mode->set_name("water.mode");
            this->options.append(*mode);
            if (row.waterMode == "fill") {
                this->helpOfPolygonTerm("water_fill");
            }
            this->label("Height");
            auto* height = Gtk::make_managed<CommitEntry>(
                std::to_string(row.waterHeight),
                [this](std::string_view text) {
                    this->editorModel.send(CommandText("water.tool_height").argument(text).text());
                },
                6);
            height->set_name("water.height");
            this->options.append(*height);
            this->helpOfPolygonTerm("water_height");
            if (row.waterMode == "fill") {
                this->hint("Right-click ground under that height: the water area is traced where the water meets it");
            } else {
                const auto draft = this->editorModel.polygonDraft.size();
                auto* close = Gtk::make_managed<Gtk::Button>("Close");
                close->set_name("water.close");
                close->set_sensitive(draft >= 3);
                close->signal_clicked().connect([this] {
                    this->editorModel.send("polygon.close");
                });
                this->options.append(*close);
                this->hint(
                    draft == 0
                        ? "Right-click the points of a new water area"
                        : std::to_string(draft) +
                              " points: right-click the next, or the first one (Enter) to close it; Esc cancels");
            }
        } else if (isHeightTool(tool)) {
            this->buildHeightToolOptions();
        } else if (isTextureTool(tool)) {
            this->buildTextureToolOptions();
        } else {
            this->hint("Right-click places a waypoint linked from the selected one; right-click a waypoint to link it");
        }
    }

    void PlacementBar::buildHeightToolOptions() {
        const auto& row = this->editorModel.mapEditorRow;
        const NumberText numberText;
        const auto field =
            [this](std::string_view value, std::function<void(std::string_view)> commit, const char* name, int width) {
                auto* entry = Gtk::make_managed<CommitEntry>(value, std::move(commit), width);
                entry->set_name(name);
                this->options.append(*entry);
            };
        auto* choice =
            Gtk::make_managed<SegmentedChoice>(std::vector<std::pair<std::string, std::string>>{{"Raise", "raise"},
                                                                                                {"Lower", "lower"},
                                                                                                {"Plateau", "plateau"},
                                                                                                {"Smooth", "smooth"},
                                                                                                {"Ramp", "ramp"}},
                                               row.tool,
                                               [this](std::string_view tool) {
                                                   this->editorModel.send("terrain.tool\t" + std::string(tool));
                                               });
        choice->set_name("heights.tool");
        this->options.append(*choice);
        this->help(row.tool);
        const std::string shape = row.brushShape;
        const std::string width = numberText.format(row.brushWidth);
        const std::string feather = numberText.format(row.brushFeather);
        if (row.tool == "ramp") {
            this->label("Width");
            field(
                numberText.format(row.rampWidth),
                [this](std::string_view text) {
                    this->editorModel.send(CommandText("terrain.ramp_width").argument(text).text());
                },
                "heights.rampWidth",
                5);
            this->help("ramp_width");
        } else {
            auto* brush = Gtk::make_managed<SegmentedChoice>(
                std::vector<std::pair<std::string, std::string>>{{"Round", "round"}, {"Square", "square"}},
                shape,
                [this, width, feather](std::string_view chosen) {
                    this->editorModel.send("terrain.brush\t" + std::string(chosen) + "\t" + width + "\t" + feather);
                });
            brush->set_name("heights.brushShape");
            this->options.append(*brush);
            this->label("Width");
            field(
                width,
                [this, shape, feather](std::string_view text) {
                    this->editorModel.send("terrain.brush\t" + shape + "\t" + std::string(text) + "\t" + feather);
                },
                "heights.width",
                5);
            this->help("brush");
            this->label("Feather");
            field(
                feather,
                [this, shape, width](std::string_view text) {
                    this->editorModel.send("terrain.brush\t" + shape + "\t" + width + "\t" + std::string(text));
                },
                "heights.feather",
                5);
            this->help("feather");
            if (row.tool == "raise" || row.tool == "lower") {
                this->label("Strength");
                field(
                    numberText.format(row.heightStrength),
                    [this](std::string_view text) {
                        this->editorModel.send(CommandText("terrain.strength").argument(text).text());
                    },
                    "heights.strength",
                    6);
                this->help("strength");
            } else if (row.tool == "plateau") {
                this->label("Height");
                field(
                    numberText.format(row.heightTarget),
                    [this](std::string_view text) {
                        this->editorModel.send(CommandText("terrain.target").argument(text).text());
                    },
                    "heights.target",
                    7);
                this->help("target");
            } else {
                const int rate = row.smoothRate;
                const int radius = row.smoothRadius;
                this->label("Rate");
                field(
                    std::to_string(rate),
                    [this, radius](std::string_view text) {
                        this->editorModel.send("terrain.smoothing\t" + std::string(text) + "\t" +
                                               std::to_string(radius));
                    },
                    "heights.rate",
                    3);
                this->label("Radius");
                field(
                    std::to_string(radius),
                    [this, rate](std::string_view text) {
                        this->editorModel.send("terrain.smoothing\t" + std::to_string(rate) + "\t" + std::string(text));
                    },
                    "heights.radius",
                    3);
                this->help("smoothing");
            }
        }
        this->help("passability");
        this->hint(row.tool == "ramp" ? "Press at one end of the ramp, release at the other"
                                      : "Press and drag on the ground; the whole stroke is one undo step");
    }

    void PlacementBar::buildTextureToolOptions() {
        const auto& row = this->editorModel.mapEditorRow;
        const NumberText numberText;
        auto* choice = Gtk::make_managed<SegmentedChoice>(
            std::vector<std::pair<std::string, std::string>>{{"Paint", "paint"},
                                                             {"Fill", "fill"},
                                                             {"Eyedropper", "eyedropper"},
                                                             {"Blend", "blend"},
                                                             {"Cliff texture", "cliff_texture"},
                                                             {"Passability", "passability"}},
            row.tool,
            [this](std::string_view tool) {
                this->editorModel.send("terrain.tool\t" + std::string(tool));
            });
        choice->set_name("textures.tool");
        this->options.append(*choice);
        // The Passability brush's "?" is its own term; "passability" explains the bit it paints.
        this->help("terrain/" + (row.tool == "passability" ? std::string("passability_brush") : row.tool));
        if (row.tool == "passability") {
            auto* mode = Gtk::make_managed<SegmentedChoice>(
                std::vector<std::pair<std::string, std::string>>{{"Impassable", "impassable"},
                                                                 {"Passable", "passable"}},
                row.passabilityMode,
                [this](std::string_view chosen) {
                    this->editorModel.send("terrain.passability_mode\t" + std::string(chosen));
                });
            mode->set_name("passability.mode");
            this->options.append(*mode);
            this->help("terrain/passability_mode");
        }
        if (row.tool == "paint" || row.tool == "passability") {
            const std::string shape = row.brushShape;
            const std::string width = numberText.format(row.brushWidth);
            const std::string feather = numberText.format(row.brushFeather);
            auto* brush = Gtk::make_managed<SegmentedChoice>(
                std::vector<std::pair<std::string, std::string>>{{"Round", "round"}, {"Square", "square"}},
                shape,
                [this, width, feather](std::string_view chosen) {
                    this->editorModel.send("terrain.brush\t" + std::string(chosen) + "\t" + width + "\t" + feather);
                });
            brush->set_name("textures.brushShape");
            this->options.append(*brush);
            this->label("Width");
            auto* entry = Gtk::make_managed<CommitEntry>(
                width,
                [this, shape, feather](std::string_view text) {
                    this->editorModel.send("terrain.brush\t" + shape + "\t" + std::string(text) + "\t" + feather);
                },
                5);
            entry->set_name("textures.width");
            this->options.append(*entry);
            const int cells = std::max(1, int(std::lround(row.brushWidth / 10)));
            auto* cellCount = Gtk::make_managed<Gtk::Label>(cells == 1 ? "1 cell" : std::to_string(cells) + " cells");
            cellCount->add_css_class("dim-label");
            cellCount->set_name("textures.cells");
            this->options.append(*cellCount);
            this->help("brush");
        }
        if (row.tool == "cliff_texture" || row.tool == "passability") {
            // Neither uses the texture to paint with: Cliff texture stretches the texture the clicked cliff shows; the
            // Passability brush paints the bit.
            if (row.tool == "cliff_texture") {
                this->help("terrain/cliff_info");
                this->hint("Click a cliff: its texture is stretched along the slope over the steep cells of that "
                           "texture (one undo step)");
            } else {
                this->help("terrain/passability");
                this->hint("Press and drag on the ground: the cells under the brush become " + row.passabilityMode +
                           " (one undo step); red cells are impassable");
            }
            return;
        }
        this->label("Texture");
        const TerrainTextureRow* chosen = nullptr;
        for (const auto& texture: this->editorModel.terrainTextures) {
            if (texture.name == row.texture) {
                chosen = &texture;
                break;
            }
        }
        auto* face = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        if (chosen) {
            face->append(*Gtk::make_managed<TextureSwatch>(*chosen, 18));
        }
        face->append(*Gtk::make_managed<Gtk::Label>(
            (row.texture.empty() ? std::string("Choose a texture") : row.texture) + "  ▾"));
        this->textureButton = Gtk::make_managed<Gtk::Button>();
        this->textureButton->set_child(*face);
        this->textureButton->set_name("textures.texture");
        if (chosen) {
            this->textureButton->set_tooltip_text(chosen->name + ": " + chosen->texture + ", Class " +
                                                  chosen->terrainClass);
        } else {
            this->textureButton->set_tooltip_text("The Terrain.ini texture Paint and Fill use");
        }
        this->textureButton->signal_clicked().connect([this] {
            if (this->texturePalette.is_visible()) {
                this->texturePalette.popdown();
                return;
            }
            this->texturePalette.refresh();
            this->texturePalette.set_pointing_to(this->boundsOf(*this->textureButton));
            this->texturePalette.popup();
        });
        this->options.append(*this->textureButton);
        this->help("terrain/texture");
        if (row.tool == "paint") {
            this->hint("Press and drag on the ground; the edges blend when you release (one undo step)");
        } else if (row.tool == "fill") {
            this->hint("Click a region of one texture: it takes this texture");
        } else if (row.tool == "eyedropper") {
            this->hint("Click the ground: its texture becomes the one to paint with");
        } else {
            this->hint("Click a region of one texture: its edges are blended outward");
        }
    }

    void PlacementBar::refresh(const ChangeSet& changeSet) {
        this->set_sensitive(this->editorModel.canEditMap());
        const auto& row = this->editorModel.mapEditorRow;
        if (changeSet.any({Change::editor,
                           Change::map,
                           Change::objects,
                           Change::textures,
                           Change::polygons,
                           Change::properties})) {
            auto key = this->optionsKey();
            if (key != this->builtOptions) {
                this->builtOptions = std::move(key);
                this->buildToolOptions();
            }
        }
        if (this->texturePalette.is_visible()) {
            this->texturePalette.refresh();
        }
        const auto tool = barTool(row.tool);
        if (tool != this->shownTool) {
            this->shownTool = tool;
            this->toolChoice.select(tool);
        }
        this->undoButton.set_sensitive(this->editorModel.mapEditState.undoCount > 0);
        this->redoButton.set_sensitive(this->editorModel.mapEditState.redoCount > 0);
        this->edited.set_visible(this->editorModel.mapEditState.edited);
        this->note.set_text(row.note);
        this->note.set_tooltip_text(row.note);
        this->note.remove_css_class("error");
        this->note.remove_css_class("warning");
        if (row.noteKind == "error") {
            this->note.add_css_class("error");
        } else if (row.noteKind == "warning") {
            this->note.add_css_class("warning");
        }
        if (changeSet.has(Change::objects)) {
            this->objectPicker.fill();
        }
        if (row.picker && this->templateButton) {
            // Over the template button, like the other clients' picker.
            this->objectPicker.set_pointing_to(this->boundsOf(*this->templateButton));
        }
        this->objectPicker.showOpen(row.picker);
    }
}
