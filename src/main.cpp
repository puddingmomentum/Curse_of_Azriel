#include "assets.hpp"
#include "game.hpp"
#include "renderer.hpp"

#include <chrono>
#include <filesystem>
#include <gtk/gtk.h>
#include <iostream>
#include <memory>

namespace {

struct AppContext {
    azriel::AssetManager assets;
    std::unique_ptr<azriel::Game> game;
    std::unique_ptr<azriel::Renderer> renderer;
    GtkWidget* drawing_area = nullptr;
    GtkApplication* app = nullptr;
    std::chrono::steady_clock::time_point last_tick;
};

gboolean on_draw(GtkWidget* widget, cairo_t* cr, gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    int w = gtk_widget_get_allocated_width(widget);
    int h = gtk_widget_get_allocated_height(widget);
    ctx->renderer->render(cr, w, h, *ctx->game);
    return FALSE;
}

gboolean on_tick(gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - ctx->last_tick).count();
    ctx->last_tick = now;
    ctx->game->update(dt);
    gtk_widget_queue_draw(ctx->drawing_area);
    return G_SOURCE_CONTINUE;
}

gboolean on_button_press(GtkWidget* widget, GdkEventButton* event, gpointer user_data) {
    if (event->type != GDK_BUTTON_PRESS) return FALSE;
    auto* ctx = static_cast<AppContext*>(user_data);
    int w = gtk_widget_get_allocated_width(widget);
    int h = gtk_widget_get_allocated_height(widget);
    auto vp = ctx->renderer->compute_viewport(w, h);
    double vx = (event->x - vp.offset_x) / vp.scale;
    double vy = (event->y - vp.offset_y) / vp.scale;
    if (vx >= 0 && vx <= azriel::VIRTUAL_W && vy >= 0 && vy <= azriel::VIRTUAL_H) {
        ctx->game->on_mouse_click(vx, vy, int(event->button));
        gtk_widget_queue_draw(widget);
    }
    return TRUE;
}

gboolean on_key_press(GtkWidget* /*widget*/, GdkEventKey* event, gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    ctx->game->on_key_press(event->keyval, event->state);
    gtk_widget_queue_draw(ctx->drawing_area);
    return TRUE;
}

std::filesystem::path find_asset_root(const char* argv0) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (argv0) {
        auto exe = fs::weakly_canonical(argv0).parent_path();
        candidates.push_back(exe / "converted");
        candidates.push_back(exe.parent_path() / "converted");
    }
    candidates.push_back(fs::current_path() / "converted");
    candidates.push_back("/home/rob/source/Curse_of_Azriel/converted");
    for (const auto& c : candidates) {
        if (fs::exists(c / "screens")) return c;
    }
    return candidates.back();
}

void on_activate(GtkApplication* app, gpointer user_data) {
    auto* ctx = static_cast<AppContext*>(user_data);
    ctx->app = app;

    GtkWidget* win = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(win), "The Curse of Azriel");
    gtk_window_set_default_size(GTK_WINDOW(win), 960, 600);
    gtk_widget_set_size_request(win, 640, 400);

    ctx->drawing_area = gtk_drawing_area_new();
    gtk_widget_add_events(ctx->drawing_area, GDK_BUTTON_PRESS_MASK);
    gtk_widget_set_can_focus(ctx->drawing_area, TRUE);
    gtk_container_add(GTK_CONTAINER(win), ctx->drawing_area);

    g_signal_connect(ctx->drawing_area, "draw", G_CALLBACK(on_draw), ctx);
    g_signal_connect(ctx->drawing_area, "button-press-event", G_CALLBACK(on_button_press), ctx);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), ctx);

    ctx->game->set_quit_callback([app]() {
        g_application_quit(G_APPLICATION(app));
    });

    ctx->last_tick = std::chrono::steady_clock::now();
    g_timeout_add(33, on_tick, ctx); // ~30 FPS

    gtk_widget_show_all(win);
}

} // namespace

int main(int argc, char** argv) {
    AppContext ctx;
    auto asset_root = find_asset_root(argc > 0 ? argv[0] : nullptr);
    if (!ctx.assets.init(asset_root)) {
        std::cerr << "Failed to load assets from: " << asset_root << "\n";
        return 1;
    }

    auto save_dir = asset_root.parent_path() / "saves";
    ctx.game = std::make_unique<azriel::Game>(ctx.assets, save_dir);
    ctx.game->init_world();
    ctx.renderer = std::make_unique<azriel::Renderer>(ctx.assets);

    GtkApplication* app = gtk_application_new("uk.co.lapd.curse_of_azriel", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &ctx);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
