#include "views/texture_swatch.h"

namespace end_editor::client {

    namespace {
        constexpr int swatchSide = 64;
    }

    TextureSwatch::TextureSwatch(const TerrainTextureRow& terrainTextureRow, int size) :
        color(terrainTextureRow.color) {
        this->set_content_width(size);
        this->set_content_height(size);
        this->set_halign(Gtk::Align::CENTER);
        if (terrainTextureRow.thumbnail.size() >= std::size_t(swatchSide * swatchSide * 4)) {
            // The core's RGBA rows from the top as Cairo's native-endian ARGB32, opaque: some terrain TGAs keep other
            // data in their alpha.
            this->thumbnail = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, swatchSide, swatchSide);
            auto* pixels = this->thumbnail->get_data();
            const int stride = this->thumbnail->get_stride();
            for (int row = 0; row < swatchSide; ++row) {
                auto* line = reinterpret_cast<std::uint32_t*>(pixels + row * stride);
                for (int column = 0; column < swatchSide; ++column) {
                    const auto at = std::size_t(row * swatchSide + column) * 4;
                    const auto red = static_cast<unsigned char>(terrainTextureRow.thumbnail.at(at));
                    const auto green = static_cast<unsigned char>(terrainTextureRow.thumbnail.at(at + 1));
                    const auto blue = static_cast<unsigned char>(terrainTextureRow.thumbnail.at(at + 2));
                    line[column] = 0xFF000000u | (std::uint32_t(red) << 16) | (std::uint32_t(green) << 8) | blue;
                }
            }
            this->thumbnail->mark_dirty();
        }
        this->set_draw_func(sigc::mem_fun(*this, &TextureSwatch::draw));
    }

    void TextureSwatch::draw(const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height) {
        if (this->thumbnail) {
            cairo->save();
            cairo->scale(double(width) / swatchSide, double(height) / swatchSide);
            cairo->set_source(this->thumbnail, 0, 0);
            cairo->paint();
            cairo->restore();
        } else if (this->color >= 0) {
            cairo->set_source_rgb(((this->color >> 16) & 0xFF) / 255.0,
                                  ((this->color >> 8) & 0xFF) / 255.0,
                                  (this->color & 0xFF) / 255.0);
            cairo->paint();
        } else {
            cairo->set_source_rgb(0.8, 0.8, 0.8);
            cairo->paint();
        }
        cairo->rectangle(0.5, 0.5, width - 1, height - 1);
        cairo->set_source_rgba(0.5, 0.5, 0.5, 0.6);
        cairo->set_line_width(1);
        cairo->stroke();
    }
}
