#pragma once

#include "assets.hpp"
#include "game.hpp"
#include <cairo.h>
#include <string_view>

namespace azriel {

struct Viewport {
    double scale = 1.0;
    double offset_x = 0.0;
    double offset_y = 0.0;
};

class Renderer {
public:
    explicit Renderer(const AssetManager& assets) : assets_(assets) {}

    Viewport compute_viewport(int widget_w, int widget_h) const;
    void render(cairo_t* cr, int widget_w, int widget_h, const Game& game) const;

private:
    const AssetManager& assets_;

    void draw_surface(cairo_t* cr, cairo_surface_t* s, double x, double y, double dw = 0, double dh = 0) const;
    void draw_surface_crop(cairo_t* cr, cairo_surface_t* s, double sx, double sy, double sw, double sh,
                           double dx, double dy, double dw, double dh) const;
    void fill_rect(cairo_t* cr, double x, double y, double w, double h, double r, double g, double b, double a = 1.0) const;
    void stroke_rect(cairo_t* cr, double x, double y, double w, double h, double r, double g, double b, double lw = 1.0) const;
    void draw_text(cairo_t* cr, double x, double y, const std::string& text, double size,
                   double r, double g, double b, bool center = false, bool shadow = true) const;

    void render_title(cairo_t* cr, const Game& g) const;
    void render_sailing(cairo_t* cr, const Game& g) const;
    void render_chart(cairo_t* cr, const Game& g) const;
    void render_ledger(cairo_t* cr, const Game& g) const;
    void render_status(cairo_t* cr, const Game& g) const;
    void render_docking(cairo_t* cr, const Game& g) const;
    void render_harbour(cairo_t* cr, const Game& g) const;
    void render_gun_training(cairo_t* cr, const Game& g) const;
    void render_shipyard(cairo_t* cr, const Game& g) const;
    void render_repairs(cairo_t* cr, const Game& g) const;
    void render_city(cairo_t* cr, const Game& g) const;
    void render_trade(cairo_t* cr, const Game& g) const;
    void render_arms(cairo_t* cr, const Game& g) const;
    void render_bank(cairo_t* cr, const Game& g) const;
    void render_inn(cairo_t* cr, const Game& g) const;
    void render_inn_gossip(cairo_t* cr, const Game& g) const;
    void render_inn_dice(cairo_t* cr, const Game& g) const;
    void render_mayor(cairo_t* cr, const Game& g) const;
    void render_guild(cairo_t* cr, const Game& g) const;
    void render_gate(cairo_t* cr, const Game& g) const;
    void render_tower(cairo_t* cr, const Game& g) const;
    void render_battle(cairo_t* cr, const Game& g) const;
    void render_battle_report(cairo_t* cr, const Game& g) const;
    void render_salvage(cairo_t* cr, const Game& g) const;
    void render_ditch(cairo_t* cr, const Game& g) const;
    void render_game_over(cairo_t* cr, const Game& g) const;
    void render_victory(cairo_t* cr, const Game& g) const;
    void render_dialog(cairo_t* cr, const ModalDialog& d) const;
};

} // namespace azriel
