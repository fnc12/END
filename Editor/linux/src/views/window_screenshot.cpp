#include "views/window_screenshot.h"

#include <gtk/gtk.h>

#include <string>

namespace end_editor::client {

    bool WindowScreenshot::save(Gtk::Widget& widget, std::string_view path) const {
        GtkWidget* native = widget.gobj();
        const int width = gtk_widget_get_width(native);
        const int height = gtk_widget_get_height(native);
        GtkNative* nativeSurface = gtk_widget_get_native(native);
        if (width <= 0 || height <= 0 || nativeSurface == nullptr) {
            return false;
        }
        GskRenderer* renderer = gtk_native_get_renderer(nativeSurface);
        if (renderer == nullptr) {
            return false;
        }
        GdkPaintable* paintable = gtk_widget_paintable_new(native);
        GtkSnapshot* snapshot = gtk_snapshot_new();
        gdk_paintable_snapshot(paintable, GDK_SNAPSHOT(snapshot), width, height);
        GskRenderNode* node = gtk_snapshot_free_to_node(snapshot);
        bool saved = false;
        if (node != nullptr) {
            // At the display's scale (GDK_SCALE=2: twice the logical size), as the window shows it.
            const int scale = gtk_widget_get_scale_factor(native);
            if (scale > 1) {
                GskTransform* transform = gsk_transform_scale(nullptr, float(scale), float(scale));
                GskRenderNode* scaled = gsk_transform_node_new(node, transform);
                gsk_transform_unref(transform);
                gsk_render_node_unref(node);
                node = scaled;
            }
            const graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, float(width * scale), float(height * scale));
            GdkTexture* texture = gsk_renderer_render_texture(renderer, node, &bounds);
            if (texture != nullptr) {
                saved = gdk_texture_save_to_png(texture, std::string(path).c_str());
                g_object_unref(texture);
            }
            gsk_render_node_unref(node);
        }
        g_object_unref(paintable);
        return saved;
    }
}
