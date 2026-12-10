#pragma once

#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/popover.h>
#include <gtkmm/scrolledwindow.h>

#include <cstddef>
#include <string>

namespace end_editor::client {

    // The texture tools' palette (WorldBuilder's terrain material tree): the Terrain.ini types in the file's order,
    // grouped by their Class, each with its swatch and name; the one Paint and Fill use highlighted, a
    // RestrictConstruction mark, the types the tools cannot paint with (no TGA, BlendEdges) disabled, those the open
    // map could not take now greyed with the core's reason. Every type and term has the core's "?". Choosing one
    // sends terrain.texture; the core decides. A pop-up over the placement bar's texture button.
    class TexturePalette : public Gtk::Popover {
      public:
        explicit TexturePalette(EditorModel& editorModel);

        // Builds the palette again when what it shows changed.
        void refresh();

        // How many times the palette was built.
        int builds = 0;

      private:
        Gtk::Widget& usageLine();

        Gtk::Widget& tile(const TerrainTextureRow& terrainTextureRow, bool chosen, const std::string* refusal);

        EditorModel& editorModel;
        Gtk::ScrolledWindow scroll;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 4};
        std::size_t builtTextures = std::size_t(-1);
        std::string builtTexture;
        std::int64_t builtUsage = -2;
        bool built = false;
    };
}
