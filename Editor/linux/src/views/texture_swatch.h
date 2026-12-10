#pragma once

#include "storage.h"

#include <cairomm/surface.h>
#include <gtkmm/drawingarea.h>

namespace end_editor::client {

    // A Terrain.ini type's swatch: its 64 x 64 thumbnail, its average color until the core read the thumbnail, gray
    // without either.
    class TextureSwatch : public Gtk::DrawingArea {
      public:
        TextureSwatch(const TerrainTextureRow& terrainTextureRow, int size);

      private:
        void draw(const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height);

        Cairo::RefPtr<Cairo::ImageSurface> thumbnail;
        int color = -1;
    };
}
