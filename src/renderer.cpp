#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace azriel {

Viewport Renderer::compute_viewport(int widget_w, int widget_h) const {
    double sx = double(widget_w) / VIRTUAL_W;
    double sy = double(widget_h) / VIRTUAL_H;
    double s = std::max(0.5, std::min(sx, sy));
    return {
        s,
        (widget_w - VIRTUAL_W * s) * 0.5,
        (widget_h - VIRTUAL_H * s) * 0.5
    };
}

void Renderer::draw_surface(cairo_t* cr, cairo_surface_t* s, double x, double y, double dw, double dh) const {
    if (!s) return;
    int sw = cairo_image_surface_get_width(s);
    int sh = cairo_image_surface_get_height(s);
    cairo_save(cr);
    cairo_translate(cr, x, y);
    if (dw > 0 && dh > 0 && (dw != sw || dh != sh)) {
        cairo_scale(cr, dw / sw, dh / sh);
    }
    cairo_set_source_surface(cr, s, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    cairo_restore(cr);
}

void Renderer::draw_surface_crop(cairo_t* cr, cairo_surface_t* s, double sx, double sy, double sw, double sh,
                                 double dx, double dy, double dw, double dh) const {
    if (!s) return;
    cairo_save(cr);
    cairo_rectangle(cr, dx, dy, dw, dh);
    cairo_clip(cr);
    cairo_translate(cr, dx, dy);
    cairo_scale(cr, dw / sw, dh / sh);
    cairo_set_source_surface(cr, s, -sx, -sy);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    cairo_restore(cr);
}

void Renderer::fill_rect(cairo_t* cr, double x, double y, double w, double h, double r, double g, double b, double a) const {
    cairo_set_source_rgba(cr, r, g, b, a);
    cairo_rectangle(cr, x, y, w, h);
    cairo_fill(cr);
}

void Renderer::stroke_rect(cairo_t* cr, double x, double y, double w, double h, double r, double g, double b, double lw) const {
    cairo_set_source_rgb(cr, r, g, b);
    cairo_set_line_width(cr, lw);
    cairo_rectangle(cr, x, y, w, h);
    cairo_stroke(cr);
}

void Renderer::draw_text(cairo_t* cr, double x, double y, const std::string& text, double size,
                         double r, double g, double b, bool center, bool shadow) const {
    if (text.empty()) return;
    cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, size);
    double tx = x;
    if (center) {
        cairo_text_extents_t ext;
        cairo_text_extents(cr, text.c_str(), &ext);
        tx = x - ext.width * 0.5 - ext.x_bearing;
    }
    if (shadow) {
        cairo_set_source_rgba(cr, 0, 0, 0, 0.85);
        cairo_move_to(cr, tx + 0.8, y + 0.8);
        cairo_show_text(cr, text.c_str());
    }
    cairo_set_source_rgb(cr, r, g, b);
    cairo_move_to(cr, tx, y);
    cairo_show_text(cr, text.c_str());
}

void Renderer::render(cairo_t* cr, int widget_w, int widget_h, const Game& g) const {
    // Letterbox background
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);

    auto vp = compute_viewport(widget_w, widget_h);
    cairo_save(cr);
    cairo_translate(cr, vp.offset_x, vp.offset_y);
    cairo_scale(cr, vp.scale, vp.scale);
    cairo_rectangle(cr, 0, 0, VIRTUAL_W, VIRTUAL_H);
    cairo_clip(cr);

    switch (g.screen()) {
        case ScreenState::Title: render_title(cr, g); break;
        case ScreenState::Sailing: render_sailing(cr, g); break;
        case ScreenState::StatusReport: render_status(cr, g); break;
        case ScreenState::Docking: render_docking(cr, g); break;
        case ScreenState::Harbour: render_harbour(cr, g); break;
        case ScreenState::PressGang: draw_surface(cr, assets_.screen("PRESS"), 0, 0, 320, 200); break;
        case ScreenState::GunTraining: render_gun_training(cr, g); break;
        case ScreenState::Shipyard: render_shipyard(cr, g); break;
        case ScreenState::ShipRepairs: render_repairs(cr, g); break;
        case ScreenState::City: render_city(cr, g); break;
        case ScreenState::TradingPost: render_trade(cr, g); break;
        case ScreenState::Armoury: render_arms(cr, g); break;
        case ScreenState::Bank: render_bank(cr, g); break;
        case ScreenState::Inn: render_inn(cr, g); break;
        case ScreenState::InnGossip: render_inn_gossip(cr, g); break;
        case ScreenState::InnDice: render_inn_dice(cr, g); break;
        case ScreenState::Mayor: render_mayor(cr, g); break;
        case ScreenState::Guild: render_guild(cr, g); break;
        case ScreenState::GateHouse: render_gate(cr, g); break;
        case ScreenState::AzrielTower: render_tower(cr, g); break;
        case ScreenState::SeaBattle: render_battle(cr, g); break;
        case ScreenState::BattleReport: render_battle_report(cr, g); break;
        case ScreenState::Salvage: render_salvage(cr, g); break;
        case ScreenState::DitchCargo: render_ditch(cr, g); break;
        case ScreenState::GameOver: render_game_over(cr, g); break;
        case ScreenState::Victory: render_victory(cr, g); break;
    }

    if (g.show_chart() && g.screen() == ScreenState::Sailing) {
        render_chart(cr, g);
    }
    if (g.show_ledger()) {
        render_ledger(cr, g);
    }
    if (g.dialog().active()) {
        render_dialog(cr, g.dialog());
    }
    if (g.toast_timer() > 0.0 && !g.toast().empty() && !g.show_chart() && !g.show_ledger()) {
        fill_rect(cr, 14, 169, 292, 13, 0, 0, 0, 0.84);
        stroke_rect(cr, 14, 169, 292, 13, 0.95, 0.85, 0.2, 0.7);
        draw_text(cr, 160, 178, g.toast(), 6.0, 1.0, 0.95, 0.4, true);
    }

    cairo_restore(cr);
}

void Renderer::render_title(cairo_t* cr, const Game& g) const {
    int frame = int(g.anim_time() * 4.0) % 4;
    static constexpr const char* frames[4] = {"AZR1", "AZR2", "AZR3", "AZR4"};
    draw_surface(cr, assets_.screen(frames[frame]), 0, 0, 320, 200);
    fill_rect(cr, 0, 0, 320, 200, 0.0, 0.0, 0.05, 0.45);

    draw_text(cr, 160, 24, "L.A.P.D. LICENCEWARE PRESENTS", 6.5, 0.85, 0.85, 0.9, true);
    draw_text(cr, 160, 52, "THE CURSE OF AZRIEL", 14.5, 1.0, 0.88, 0.2, true);
    draw_text(cr, 160, 68, "A Fantasy Adventure by A.A. Covell", 6.8, 0.95, 0.95, 0.95, true);

    auto btn = [&](double y, const std::string& label, double r, double gr, double b) {
        fill_rect(cr, 98, y, 124, 17, 0.08, 0.1, 0.18, 0.9);
        stroke_rect(cr, 98, y, 124, 17, r, gr, b, 1.0);
        draw_text(cr, 160, y + 11.5, label, 7.5, 1, 1, 1, true);
    };
    btn(133, "NEW GAME", 1.0, 0.85, 0.2);
    btn(155, "LOAD GAME", 0.4, 0.8, 1.0);
    btn(177, "QUIT", 0.85, 0.4, 0.4);
}

void Renderer::render_sailing(cairo_t* cr, const Game& g) const {
    int sx = g.current_sector_x();
    int sy = g.current_sector_y();
    const auto& tile = g.tile_at(sx, sy);
    if (!tile.empty()) {
        draw_surface(cr, assets_.screen(tile), 0, 0, 320, 200);
    } else {
        fill_rect(cr, 0, 0, 320, 200, 102.0 / 255.0, 136.0 / 255.0, 204.0 / 255.0);
        // Subtle animated wave sparkles
        int wf = 20 + (int(g.anim_time() * 3.0) % 3);
        for (int i = 0; i < 8; ++i) {
            int wx = (i * 97 + sx * 53 + int(g.anim_time() * 4)) % 300 + 10;
            int wy = (i * 61 + sy * 41) % 165 + 12;
            draw_surface(cr, assets_.sprite("SHIPSETC", wf), wx, wy);
        }
    }

    // Draw port beacons / subtle labels for cities in this sector
    for (int i = 0; i < int(g.cities().size()); ++i) {
        const auto& c = g.cities()[i];
        if (c.sector_x != sx || c.sector_y != sy) continue;
        bool is_dest = (g.state().mission && g.state().mission->dest_city == i);
        double pulse = 0.6 + 0.4 * std::sin(g.anim_time() * 5.0);
        if (c.is_azriel_tower) {
            fill_rect(cr, c.dock_px - 2, c.dock_py - 2, 5, 5, 0.2, 1.0, 1.0, pulse);
        } else if (is_dest) {
            fill_rect(cr, c.dock_px - 2, c.dock_py - 2, 5, 5, 1.0, 0.3, 1.0, pulse);
        } else {
            fill_rect(cr, c.dock_px - 1.5, c.dock_py - 1.5, 3, 3, 1.0, 0.9, 0.1, pulse);
        }
        draw_text(cr, c.dock_px, std::max(10, c.dock_py - 6), c.name, 5.2, 1.0, 1.0, 0.85, true);
    }

    // Draw Breath of Azriel storm if visible in this sector
    double st_dx = g.state().storm_x - sx * VIRTUAL_W;
    double st_dy = g.state().storm_y - sy * VIRTUAL_H;
    if (st_dx > -60 && st_dx < VIRTUAL_W + 60 && st_dy > -60 && st_dy < VIRTUAL_H + 60) {
        int sf = 16 + (int(g.anim_time() * 5.0) % 3);
        auto* sp = assets_.sprite("SHIPSETC", sf);
        if (sp) {
            draw_surface(cr, sp, st_dx - cairo_image_surface_get_width(sp) * 0.5,
                         st_dy - cairo_image_surface_get_height(sp) * 0.5);
        }
    }

    // Draw player ship sprite
    double px = std::fmod(g.state().world_x, VIRTUAL_W);
    double py = std::fmod(g.state().world_y, VIRTUAL_H);
    bool moving = (g.ship_vx() != 0.0 || g.ship_vy() != 0.0);
    int frame = moving ? (int(g.anim_time() * 6.0) % 2) : 0;
    auto* ship_sp = assets_.sprite("SHIPSETC", g.ship_dir() * 2 + frame);
    if (ship_sp) {
        int sw = cairo_image_surface_get_width(ship_sp);
        int sh = cairo_image_surface_get_height(ship_sp);
        draw_surface(cr, ship_sp, px - sw * 0.5, py - sh * 0.5);
    }

    // Pinned trade route reminder pill (top-left)
    if (g.state().pinned_route) {
        const auto& pr = *g.state().pinned_route;
        std::string note = std::format("PIN: {} {}({})->{}({}) +{}s",
                                       COMMODITY_NAMES[pr.commodity],
                                       g.cities()[pr.buy_city].name, pr.buy_price,
                                       g.cities()[pr.sell_city].name, pr.sell_price,
                                       pr.profit);
        fill_rect(cr, 4, 3, 212, 11, 0.04, 0.12, 0.08, 0.78);
        stroke_rect(cr, 4, 3, 212, 11, 0.35, 0.9, 0.45, 0.5);
        draw_text(cr, 8, 10.5, note, 4.4, 0.75, 1.0, 0.75, false, false);
    }

    // Bottom HUD bar
    fill_rect(cr, 0, 185, 320, 15, 0.04, 0.06, 0.12, 0.88);
    stroke_rect(cr, 0, 185, 320, 0.8, 0.4, 0.5, 0.7, 0.7);
    const auto& s = g.state();
    std::string hud = std::format("{} | {}g {}s | F:{} C:{} | D:{:.0f}",
                                  g.format_lat_lon(s.world_x, s.world_y),
                                  s.gold, s.silver, s.cargo[0], s.fit_crew, s.damage);
    draw_text(cr, 4, 195, hud, 5.0, 0.95, 0.95, 0.95, false, false);

    // Mini buttons on HUD
    fill_rect(cr, 220, 187, 30, 11, 0.15, 0.25, 0.4);
    stroke_rect(cr, 220, 187, 30, 11, 0.6, 0.8, 1.0, 0.6);
    draw_text(cr, 235, 195, "MAP[M]", 4.3, 1, 1, 1, true, false);

    fill_rect(cr, 253, 187, 31, 11, 0.12, 0.3, 0.2);
    stroke_rect(cr, 253, 187, 31, 11, 0.45, 0.9, 0.55, 0.6);
    draw_text(cr, 268.5, 195, "LOG[L]", 4.3, 1, 1, 1, true, false);

    fill_rect(cr, 287, 187, 30, 11, 0.15, 0.25, 0.4);
    stroke_rect(cr, 287, 187, 30, 11, 0.6, 0.8, 1.0, 0.6);
    draw_text(cr, 302, 195, "STAT", 4.3, 1, 1, 1, true, false);
}

void Renderer::render_chart(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 18, 10, 284, 174, 0.05, 0.12, 0.24, 0.94);
    stroke_rect(cr, 18, 10, 284, 174, 0.9, 0.8, 0.3, 1.2);
    draw_text(cr, 160, 20, "WORLD CHART (Click or M to close)", 6.0, 1.0, 0.92, 0.4, true);

    double mx = 28, my = 26, mw = 264, mh = 138;
    fill_rect(cr, mx, my, mw, mh, 102.0 / 255.0, 136.0 / 255.0, 204.0 / 255.0);

    // Grid lines (equator & prime meridian)
    cairo_set_source_rgba(cr, 1, 1, 1, 0.2);
    cairo_set_line_width(cr, 0.5);
    cairo_move_to(cr, mx, my + mh * 0.5); cairo_line_to(cr, mx + mw, my + mh * 0.5);
    cairo_move_to(cr, mx + mw * 0.5, my); cairo_line_to(cr, mx + mw * 0.5, my + mh);
    cairo_stroke(cr);

    // Draw landmass thumbnails
    for (const auto& tp : WORLD_TILES) {
        double tx = mx + (tp.sector_x / double(GRID_W)) * mw;
        double ty = my + (tp.sector_y / double(GRID_H)) * mh;
        draw_surface(cr, assets_.screen(tp.tile_name), tx, ty, mw / GRID_W, mh / GRID_H);
    }

    // Unlocked sword clue markers (approximate glowing ring)
    for (int i = 0; i < std::min(NUM_SWORDS, g.state().clues_unlocked); ++i) {
        if (g.state().sword_found[i] || g.state().sword_returned[i]) continue;
        double cx = mx + ((SWORDS[i].lon + 180.0) / 360.0) * mw;
        double cy = my + ((180.0 - SWORDS[i].lat) / 360.0) * mh;
        cairo_set_source_rgba(cr, 1.0, 0.25, 0.25, 0.85);
        cairo_set_line_width(cr, 0.8);
        cairo_arc(cr, cx, cy, 4.0, 0, 2 * M_PI);
        cairo_stroke(cr);
    }

    // Cities
    for (int i = 0; i < int(g.cities().size()); ++i) {
        const auto& c = g.cities()[i];
        double cx = mx + ((c.sector_x * VIRTUAL_W + c.dock_px) / double(GRID_W * VIRTUAL_W)) * mw;
        double cy = my + ((c.sector_y * VIRTUAL_H + c.dock_py) / double(GRID_H * VIRTUAL_H)) * mh;
        if (c.is_azriel_tower) fill_rect(cr, cx - 1.5, cy - 1.5, 3, 3, 0.2, 1.0, 1.0);
        else if (g.state().mission && g.state().mission->dest_city == i) fill_rect(cr, cx - 1.5, cy - 1.5, 3, 3, 1.0, 0.2, 1.0);
        else fill_rect(cr, cx - 1, cy - 1, 2, 2, 1.0, 0.9, 0.2);
    }

    // Storm
    double stx = mx + (g.state().storm_x / (GRID_W * VIRTUAL_W)) * mw;
    double sty = my + (g.state().storm_y / (GRID_H * VIRTUAL_H)) * mh;
    fill_rect(cr, stx - 2, sty - 2, 4, 4, 0.8, 0.8, 0.9, 0.8);

    // Pinned arbitrage route dashed line
    if (g.state().pinned_route) {
        const auto& pr = *g.state().pinned_route;
        const auto& bc = g.cities()[pr.buy_city];
        const auto& sc = g.cities()[pr.sell_city];
        double bx = mx + ((bc.sector_x * VIRTUAL_W + bc.dock_px) / double(GRID_W * VIRTUAL_W)) * mw;
        double by = my + ((bc.sector_y * VIRTUAL_H + bc.dock_py) / double(GRID_H * VIRTUAL_H)) * mh;
        double sx = mx + ((sc.sector_x * VIRTUAL_W + sc.dock_px) / double(GRID_W * VIRTUAL_W)) * mw;
        double sy = my + ((sc.sector_y * VIRTUAL_H + sc.dock_py) / double(GRID_H * VIRTUAL_H)) * mh;
        cairo_save(cr);
        double dashes[] = {3.0, 2.0};
        cairo_set_dash(cr, dashes, 2, 0.0);
        cairo_set_source_rgba(cr, 0.2, 1.0, 0.4, 0.95);
        cairo_set_line_width(cr, 1.1);
        cairo_move_to(cr, bx, by);
        cairo_line_to(cr, sx, sy);
        cairo_stroke(cr);
        cairo_restore(cr);
        fill_rect(cr, bx - 2.5, by - 2.5, 5, 5, 0.1, 0.9, 0.3);
        draw_text(cr, bx, by + 1.6, "B", 3.8, 0, 0, 0, true, false);
        fill_rect(cr, sx - 2.5, sy - 2.5, 5, 5, 1.0, 0.8, 0.1);
        draw_text(cr, sx, sy + 1.6, "S", 3.8, 0, 0, 0, true, false);
    }

    // Player blinking dot
    double px = mx + (g.state().world_x / (GRID_W * VIRTUAL_W)) * mw;
    double py = my + (g.state().world_y / (GRID_H * VIRTUAL_H)) * mh;
    if (int(g.anim_time() * 4.0) % 2 == 0) {
        fill_rect(cr, px - 2, py - 2, 4, 4, 1.0, 1.0, 1.0);
        stroke_rect(cr, px - 3, py - 3, 6, 6, 1.0, 0.2, 0.2, 0.8);
    }

    int ret = 0;
    for (bool b : g.state().sword_returned) if (b) ret++;
    draw_text(cr, 160, 174, std::format("Swords: {}/7 | Yellow=Port Cyan=Tower Green=Pinned Route", ret),
              4.6, 0.85, 0.9, 1.0, true);
}

void Renderer::render_ledger(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, VIRTUAL_W, VIRTUAL_H, 0, 0, 0, 0.55);
    fill_rect(cr, 10, 8, 300, 184, 0.04, 0.07, 0.14, 0.97);
    stroke_rect(cr, 10, 8, 300, 184, 0.95, 0.85, 0.25, 1.1);

    draw_text(cr, 16, 18, std::format("CAPTAIN'S TRADE LEDGER ({}/27 ports)", g.known_port_count()),
              5.8, 1.0, 0.92, 0.3);
    fill_rect(cr, 280, 10, 24, 10, 0.35, 0.14, 0.14);
    stroke_rect(cr, 280, 10, 24, 10, 0.9, 0.5, 0.5, 0.6);
    draw_text(cr, 292, 17.5, "X", 5.2, 1, 1, 1, true, false);

    // Tabs & filter toggles
    auto tab = [&](double x, double w, const std::string& lbl, bool active, double ar, double ag, double ab) {
        fill_rect(cr, x, 22, w, 12, active ? ar : 0.1, active ? ag : 0.14, active ? ab : 0.22);
        stroke_rect(cr, x, 22, w, 12, active ? 1.0 : 0.45, active ? 0.9 : 0.5, active ? 0.3 : 0.65, 0.6);
        draw_text(cr, x + w * 0.5, 30.5, lbl, 4.5, 1, 1, 1, true, false);
    };
    tab(16, 78, "ARBITRAGE [Tab]", g.ledger_tab() == 0, 0.18, 0.34, 0.22);
    tab(97, 78, "ALL PORTS [Tab]", g.ledger_tab() == 1, 0.18, 0.28, 0.42);
    if (g.ledger_tab() == 0) {
        tab(182, 60, g.ledger_from_here() ? "FROM HERE[F]" : "ALL PORTS[F]", true, 0.22, 0.24, 0.38);
        tab(245, 59, g.ledger_sort_ratio() ? "SORT:$/DIST" : "SORT:PROFIT", true, 0.28, 0.22, 0.34);
    }

    if (g.known_port_count() < 2) {
        draw_text(cr, 160, 88, "Record at least 2 ports to compare prices.", 5.8, 0.95, 0.9, 0.7, true);
        draw_text(cr, 160, 104, "Visit ports or pay the Mayor 5 silver to log all 27!", 5.2, 0.75, 0.85, 1.0, true);
    } else if (g.ledger_tab() == 0) {
        draw_text(cr, 18, 43, "#  GOOD     BUY PORT (s)      SELL PORT (s)    PROFIT  DIST", 4.15, 0.75, 0.85, 1.0, false, false);
        auto routes = g.compute_arbitrage_routes(g.ledger_from_here(), g.ledger_sort_ratio());
        int max_scroll = std::max(0, int(routes.size()) - 8);
        int start = std::min(g.ledger_scroll(), max_scroll);
        if (routes.empty()) {
            draw_text(cr, 160, 96, "No profitable routes from this filter. Press [F]!", 5.4, 1.0, 0.8, 0.5, true);
        } else {
            for (int r = 0; r < 8 && start + r < int(routes.size()); ++r) {
                const auto& rt = routes[start + r];
                double y = 46 + r * 14;
                bool pinned = g.state().pinned_route &&
                              g.state().pinned_route->buy_city == rt.buy_city &&
                              g.state().pinned_route->sell_city == rt.sell_city &&
                              g.state().pinned_route->commodity == rt.commodity;
                fill_rect(cr, 16, y, 288, 12.5, pinned ? 0.14 : (r % 2 ? 0.08 : 0.11),
                          pinned ? 0.30 : (r % 2 ? 0.11 : 0.14), pinned ? 0.16 : (r % 2 ? 0.18 : 0.22));
                if (pinned) stroke_rect(cr, 16, y, 288, 12.5, 0.35, 1.0, 0.45, 0.7);
                auto trunc = [](std::string_view sv, size_t mx) {
                    return sv.size() <= mx ? std::string(sv) : std::string(sv.substr(0, mx));
                };
                std::string bstr = std::format("{}({})", trunc(g.cities()[rt.buy_city].name, 9), rt.buy_price);
                std::string sstr = std::format("{}({})", trunc(g.cities()[rt.sell_city].name, 9), rt.sell_price);
                std::string line = std::format("{}  {:<8} {:<15} {:<15} +{:>2}s/t {:>3}d",
                                               r + 1, trunc(COMMODITY_NAMES[rt.commodity], 8),
                                               bstr, sstr, rt.profit, rt.dist_deg);
                draw_text(cr, 18, y + 8.8, line, 4.15, pinned ? 0.65 : 0.96, pinned ? 1.0 : 0.96, pinned ? 0.65 : 0.96, false, false);
            }
        }
    } else {
        // ALL PORTS price matrix
        draw_text(cr, 18, 43, "PORT         AGE", 4.3, 0.75, 0.85, 1.0, false, false);
        static constexpr std::array<const char*, NUM_COMMODITIES> SHORT_NAMES = {
            "Fd", "Cl", "Mn", "Wn", "Gr", "Tm", "Pp", "Lt"
        };
        for (int c = 0; c < NUM_COMMODITIES; ++c) {
            draw_text(cr, 108 + c * 23, 43, std::format(" {:>2}", SHORT_NAMES[c]), 4.3, 0.75, 0.85, 1.0, false, false);
        }
        auto idxs = g.known_port_indices();
        // Compute min/max per commodity across known ports
        std::array<int, NUM_COMMODITIES> mn, mx;
        mn.fill(9999); mx.fill(0);
        for (int ci : idxs) {
            for (int c = 0; c < NUM_COMMODITIES; ++c) {
                int p = g.state().known_markets[ci].prices[c];
                mn[c] = std::min(mn[c], p);
                mx[c] = std::max(mx[c], p);
            }
        }
        int max_scroll = std::max(0, int(idxs.size()) - 9);
        int start = std::min(g.ledger_scroll(), max_scroll);
        for (int r = 0; r < 9 && start + r < int(idxs.size()); ++r) {
            int ci = idxs[start + r];
            const auto& km = g.state().known_markets[ci];
            double y = 46 + r * 12.5;
            bool here = (ci == g.state().current_city);
            fill_rect(cr, 16, y, 288, 11.5, here ? 0.14 : (r % 2 ? 0.08 : 0.10),
                      here ? 0.22 : (r % 2 ? 0.11 : 0.13), here ? 0.34 : (r % 2 ? 0.18 : 0.21));
            std::string nm = g.cities()[ci].name;
            if (nm.size() > 11) nm = nm.substr(0, 11);
            draw_text(cr, 18, y + 8, std::format("{:<11} {:>3}d", nm, g.market_age_days(km)),
                      4.3, here ? 1.0 : 0.9, here ? 0.95 : 0.92, here ? 0.4 : 0.95, false, false);
            for (int c = 0; c < NUM_COMMODITIES; ++c) {
                int p = km.prices[c];
                double cr_r = 0.92, cr_g = 0.92, cr_b = 0.92;
                if (p == mn[c] && mn[c] < mx[c]) { cr_r = 0.45; cr_g = 1.0; cr_b = 0.45; }
                else if (p == mx[c] && mn[c] < mx[c]) { cr_r = 1.0; cr_g = 0.8; cr_b = 0.3; }
                draw_text(cr, 108 + c * 23, y + 8, std::format("{:>3}", p), 4.3, cr_r, cr_g, cr_b, false, false);
            }
        }
    }

    // Pinned route summary strip
    fill_rect(cr, 16, 159, 288, 11, 0.06, 0.1, 0.08);
    if (g.state().pinned_route) {
        const auto& pr = *g.state().pinned_route;
        std::string ptxt = std::format("PINNED: Buy {} @ {} ({}s) -> Sell @ {} ({}s)  [+{}s/t]",
                                       COMMODITY_NAMES[pr.commodity],
                                       g.cities()[pr.buy_city].name, pr.buy_price,
                                       g.cities()[pr.sell_city].name, pr.sell_price, pr.profit);
        draw_text(cr, 160, 166.5, ptxt, 4.15, 0.55, 1.0, 0.6, true, false);
    } else {
        draw_text(cr, 160, 166.5, "Click a route (or press 1-8) to pin it to your chart & trading post",
                  4.15, 0.7, 0.75, 0.85, true, false);
    }

    // Bottom buttons
    fill_rect(cr, 16, 173, 42, 13, 0.12, 0.18, 0.28);
    draw_text(cr, 37, 182, "UP", 4.8, 1, 1, 1, true, false);
    fill_rect(cr, 62, 173, 42, 13, 0.12, 0.18, 0.28);
    draw_text(cr, 83, 182, "DOWN", 4.8, 1, 1, 1, true, false);
    draw_text(cr, 176, 182, "Right-click or [L] to close", 4.5, 0.75, 0.8, 0.85, true, false);
    fill_rect(cr, 248, 173, 56, 13, 0.3, 0.14, 0.14);
    draw_text(cr, 276, 182, "UNPIN [U]", 4.5, 1, 0.8, 0.8, true, false);
}

void Renderer::render_status(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.04, 0.07, 0.14);
    stroke_rect(cr, 10, 10, 300, 180, 0.9, 0.8, 0.3, 1.0);
    const auto& s = g.state();
    draw_text(cr, 160, 24, std::format("SHIP'S LOG - {}", g.format_date(s.day, s.month, s.year)), 7.2, 1.0, 0.9, 0.2, true);

    double y = 42;
    auto row = [&](const std::string& k, const std::string& v) {
        draw_text(cr, 28, y, k, 6.2, 0.8, 0.88, 1.0);
        draw_text(cr, 175, y, v, 6.2, 1.0, 1.0, 0.9);
        y += 12.5;
    };

    if (g.status_page() == 0) {
        row("Vessel:", SHIP_CLASSES[s.ship_class].name);
        row("Position:", g.format_lat_lon(s.world_x, s.world_y));
        row("Fit crewmen:", std::to_string(s.fit_crew));
        row("Injured crewmen:", std::to_string(s.injured_crew));
        row("Surgeon on board:", s.has_surgeon ? "Yes" : "No");
        row("Officers:", std::to_string(s.officers));
        row("Guns:", std::format("{} / {}", g.total_guns(), SHIP_CLASSES[s.ship_class].max_guns));
        row("Powder & Shot:", std::format("{} / {} rounds", s.ammo, SHIP_CLASSES[s.ship_class].mag_capacity));
        row("Gun Efficiency:", std::format("{}%", s.gun_efficiency));
        row("Gold / Silver:", std::format("{}g {}s (Bank: {}g {}s)", s.gold, s.silver, s.bank_gold, s.bank_silver));
        row("Eye set for:", g.format_date(g.eye_snapshot().day, g.eye_snapshot().month, g.eye_snapshot().year));
    } else {
        for (int i = 0; i < NUM_COMMODITIES; ++i) {
            row(std::format("{}:", COMMODITY_NAMES[i]), std::format("{} tons", s.cargo[i]));
        }
        row("Special Cargo:", s.mission ? std::format("{} -> {}", s.mission->cargo_name, g.cities()[s.mission->dest_city].name) : "None");
        if (s.carrying_sword >= 0) row("Cursed Artifact:", SWORDS[s.carrying_sword].name);
        row("Room in hold:", std::format("{} / {} tons", g.free_hold(), SHIP_CLASSES[s.ship_class].hold_capacity));
        row("Hull Damage:", std::format("{:.0f} / 10", s.damage));
    }
    draw_text(cr, 160, 184, g.status_page() == 0 ? "Click for Cargo Report (1/2)" : "Click to return to sea (2/2)", 5.8, 0.9, 0.85, 0.4, true);
}

void Renderer::render_docking(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("PORT3"), 0, 0, 320, 200);
    double t = std::clamp(g.docking_t() / 2.2, 0.0, 1.0);
    int sf = 16 + (int(g.anim_time() * 6.0) % 3);
    draw_surface(cr, assets_.sprite("SALVAGES", sf), 240 - t * 110, 82);
    int gf = 19 + (int(g.anim_time() * 7.0) % 3);
    draw_surface(cr, assets_.sprite("SALVAGES", gf), 20 + t * 220, 24);
    fill_rect(cr, 70, 164, 180, 20, 0, 0, 0, 0.75);
    draw_text(cr, 160, 177, "Docking... (Click to skip)", 6.5, 1.0, 0.95, 0.5, true);
}

void Renderer::render_harbour(cairo_t* cr, const Game& g) const {
    const auto& c = g.cities()[g.state().current_city];
    draw_surface(cr, assets_.screen(c.has_gun_training ? "PORT2" : "PORT"), 0, 0, 320, 200);
    fill_rect(cr, 80, 4, 160, 14, 0, 0, 0, 0.65);
    draw_text(cr, 160, 14, c.name, 7.5, 1.0, 0.95, 0.4, true);
}

void Renderer::render_gun_training(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("CLIPS"), 0, 0, 320, 200);
    fill_rect(cr, 24, 108, 272, 78, 0.05, 0.05, 0.1, 0.9);
    stroke_rect(cr, 24, 108, 272, 78, 0.9, 0.8, 0.3, 1.0);
    draw_text(cr, 160, 124, "GUN TRAINING & PRACTICE", 7.2, 1.0, 0.9, 0.2, true);
    draw_text(cr, 160, 139, "Training costs 1 Gold per day (+10% efficiency).", 5.8, 1, 1, 1, true);
    draw_text(cr, 160, 152, std::format("Current efficiency: {}%   |   Gold: {}", g.state().gun_efficiency, g.state().gold), 6.2, 0.6, 1.0, 0.6, true);
    draw_text(cr, 160, 174, "Left-click here: Train  |  Right-click / Esc: Leave", 5.6, 0.9, 0.85, 0.4, true);
}

void Renderer::render_shipyard(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.06, 0.08, 0.14);
    stroke_rect(cr, 8, 8, 304, 184, 0.8, 0.7, 0.3, 1.0);
    draw_text(cr, 160, 22, "SHIPYARD - BUY / SELL VESSEL", 7.5, 1.0, 0.9, 0.2, true);

    for (int i = 0; i < NUM_SHIP_CLASSES; ++i) {
        double y = 30 + i * 22;
        bool sel = (i == g.selected_ship());
        fill_rect(cr, 16, y, 120, 19, sel ? 0.25 : 0.1, sel ? 0.32 : 0.12, sel ? 0.45 : 0.18);
        stroke_rect(cr, 16, y, 120, 19, sel ? 1.0 : 0.4, sel ? 0.9 : 0.4, 0.3, 0.7);
        draw_text(cr, 22, y + 12.5, std::format("{}. {}", i + 1, SHIP_CLASSES[i].name), 6.2, 1, 1, 1);
    }

    const auto& sc = SHIP_CLASSES[g.selected_ship()];
    fill_rect(cr, 144, 30, 160, 130, 0.08, 0.1, 0.16);
    stroke_rect(cr, 144, 30, 160, 130, 0.5, 0.6, 0.7, 0.7);
    draw_text(cr, 224, 44, sc.name, 7.2, 1.0, 0.9, 0.3, true);
    draw_text(cr, 152, 60, std::format("Hold room:   {} tons", sc.hold_capacity), 5.8, 0.9, 0.95, 1.0);
    draw_text(cr, 152, 73, std::format("Max guns:    {}", sc.max_guns), 5.8, 0.9, 0.95, 1.0);
    draw_text(cr, 152, 86, std::format("Magazine:    {} rounds", sc.mag_capacity), 5.8, 0.9, 0.95, 1.0);
    draw_text(cr, 152, 99, std::format("Rec. crew:   {}", sc.rec_crew), 5.8, 0.9, 0.95, 1.0);
    draw_text(cr, 152, 112, std::format("Price:       {} gold", g.ship_price_gold(g.selected_ship())), 6.0, 1.0, 0.85, 0.2);
    draw_text(cr, 152, 128, std::format("Your ship:   {}g trade-in", g.ship_trade_value_gold()), 5.6, 0.7, 1.0, 0.7);
    int diff = g.ship_price_gold(g.selected_ship()) - g.ship_trade_value_gold();
    draw_text(cr, 152, 142, diff >= 0 ? std::format("Net cost:    {} gold", diff) : std::format("You receive: {} gold", -diff),
              5.8, 1.0, 0.7, 0.4);
    draw_text(cr, 152, 154, std::format("Your gold:   {}", g.state().gold), 5.6, 0.9, 0.9, 0.9);

    fill_rect(cr, 16, 170, 166, 17, 0.15, 0.35, 0.2);
    stroke_rect(cr, 16, 170, 166, 17, 0.4, 0.9, 0.5, 0.8);
    draw_text(cr, 99, 182, "BUY / TRADE SELECTED", 6.2, 1, 1, 1, true);

    fill_rect(cr, 192, 170, 112, 17, 0.3, 0.15, 0.15);
    stroke_rect(cr, 192, 170, 112, 17, 0.9, 0.5, 0.5, 0.8);
    draw_text(cr, 248, 182, "CANCEL", 6.2, 1, 1, 1, true);
}

void Renderer::render_repairs(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("REPS"), 0, 0, 320, 200);
    draw_text(cr, 195, 86, std::format("{:.0f} / 10", g.state().damage), 7.5, 0.1, 0.1, 0.1, false, false);
    draw_text(cr, 195, 108, std::format("{} silver", g.repair_cost_silver()), 7.0, 0.1, 0.1, 0.1, false, false);
}

void Renderer::render_city(cairo_t* cr, const Game& g) const {
    const auto& c = g.cities()[g.state().current_city];
    draw_surface(cr, assets_.screen(std::format("CITY{}", c.city_art)), 0, 0, 320, 200);
    draw_text(cr, 160, 18, c.name, 9.5, 1.0, 0.92, 0.3, true);
    draw_text(cr, 160, 32, std::format("Gold: {}  Silver: {}  Hold free: {}t", g.state().gold, g.state().silver, g.free_hold()),
              5.6, 0.9, 0.95, 1.0, true);
    fill_rect(cr, 256, 4, 58, 13, 0.12, 0.3, 0.2);
    stroke_rect(cr, 256, 4, 58, 13, 0.45, 0.9, 0.55, 0.7);
    draw_text(cr, 285, 12.8, "LEDGER [L]", 4.6, 1, 1, 1, true, false);
}

void Renderer::render_trade(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("TRADE"), 0, 0, 320, 200);
    const auto& s = g.state();
    const auto& m = s.markets[s.current_city];

    fill_rect(cr, 224, 14, 30, 11, 0, 0, 0, 0.9);
    draw_text(cr, 239, 22, std::to_string(s.gold), 6.5, 1.0, 0.95, 0.2, true, false);
    fill_rect(cr, 224, 30, 30, 11, 0, 0, 0, 0.9);
    draw_text(cr, 239, 38, std::to_string(s.silver), 6.5, 1.0, 0.95, 0.2, true, false);
    draw_text(cr, 286, 167, std::format("{}t", g.free_hold()), 6.5, 1.0, 1.0, 1.0, true);

    // Price & owned column overlay + small + / - buttons on right
    for (int i = 0; i < NUM_COMMODITIES; ++i) {
        double y = 28 + i * 16;
        bool pin_buy = s.pinned_route && s.pinned_route->commodity == i && s.pinned_route->buy_city == s.current_city;
        bool pin_sell = s.pinned_route && s.pinned_route->commodity == i && s.pinned_route->sell_city == s.current_city;
        if (pin_buy) stroke_rect(cr, 1, y, 126, 16, 0.3, 1.0, 0.4, 1.1);
        else if (pin_sell) stroke_rect(cr, 1, y, 126, 16, 1.0, 0.85, 0.2, 1.1);

        draw_text(cr, 99, y + 10.5, std::format("{}s [{}]", m.prices[i], s.cargo[i]), 5.0,
                  s.cargo[i] > 0 ? 0.65 : 1.0, 1.0, s.cargo[i] > 0 ? 0.65 : 0.5, true, false);
        // + / - buttons
        fill_rect(cr, 258, y + 1, 28, 14, pin_buy ? 0.18 : 0.1, pin_buy ? 0.48 : 0.28, pin_buy ? 0.2 : 0.12, 0.92);
        stroke_rect(cr, 258, y + 1, 28, 14, 0.4, 0.9, 0.4, 0.6);
        draw_text(cr, 272, y + 11, pin_buy ? "BUY!" : "BUY", 4.9, 1, 1, 1, true, false);
        fill_rect(cr, 289, y + 1, 28, 14, pin_sell ? 0.48 : 0.3, pin_sell ? 0.36 : 0.12, 0.12, 0.92);
        stroke_rect(cr, 289, y + 1, 28, 14, 0.9, 0.4, 0.4, 0.6);
        draw_text(cr, 303, y + 11, pin_sell ? "SELL!" : "SELL", 4.7, 1, 1, 1, true, false);
    }
    fill_rect(cr, 158, 72, 94, 18, 0, 0, 0, 0.85);
    draw_text(cr, 205, 84, "L: x1  R: x10", 5.5, 0.9, 0.9, 1.0, true, false);

    fill_rect(cr, 158, 94, 94, 16, 0.12, 0.3, 0.2, 0.92);
    stroke_rect(cr, 158, 94, 94, 16, 0.45, 0.9, 0.55, 0.8);
    draw_text(cr, 205, 105, "LEDGER / ARB [L]", 4.6, 1, 1, 1, true, false);

    if (s.pinned_route) {
        const auto& pr = *s.pinned_route;
        fill_rect(cr, 158, 113, 94, 13, 0.04, 0.12, 0.08, 0.9);
        draw_text(cr, 205, 121.5, std::format("{} -> {}", COMMODITY_NAMES[pr.commodity], g.cities()[pr.sell_city].name),
                  3.9, 0.6, 1.0, 0.65, true, false);
    }
}

void Renderer::render_arms(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("ARMS"), 0, 0, 320, 200);
    // Highlight selected gun box
    static constexpr double box_xy[6][2] = {
        {18, 24}, {18, 68}, {98, 24}, {18, 114}, {108, 68}, {98, 114}
    };
    stroke_rect(cr, box_xy[g.selected_gun()][0], box_xy[g.selected_gun()][1], 78, 38, 0.9, 0.1, 0.1, 1.2);

    // Info panel on right side
    fill_rect(cr, 198, 14, 116, 144, 0.08, 0.08, 0.12, 0.92);
    stroke_rect(cr, 198, 14, 116, 144, 0.3, 0.3, 0.4, 0.8);
    const auto& gs = GUN_SPECS[g.selected_gun()];
    draw_text(cr, 256, 30, gs.name, 6.2, 1.0, 0.9, 0.2, true);
    draw_text(cr, 204, 46, std::format("Shot:  {}", gs.weight_label), 5.6, 1, 1, 1);
    draw_text(cr, 204, 58, std::format("Range: {} yds", gs.max_range_yards), 5.6, 1, 1, 1);
    draw_text(cr, 204, 70, std::format("Power: {}", gs.hit_power), 5.6, 1, 1, 1);
    draw_text(cr, 204, 82, std::format("Price: {}s", g.gun_price_silver(g.selected_gun())), 5.6, 1.0, 0.85, 0.3);
    draw_text(cr, 204, 96, std::format("Owned: {}", g.state().guns[g.selected_gun()]), 5.6, 0.6, 1.0, 0.6);
    draw_text(cr, 204, 110, std::format("Total: {}/{}", g.total_guns(), SHIP_CLASSES[g.state().ship_class].max_guns), 5.5, 0.9, 0.9, 1.0);
    draw_text(cr, 204, 124, std::format("Ammo:  {}/{}", g.state().ammo, SHIP_CLASSES[g.state().ship_class].mag_capacity), 5.5, 0.9, 0.9, 1.0);
    draw_text(cr, 204, 136, std::format("x10:   {}s", g.ammo_price_silver()), 5.2, 0.8, 0.8, 0.8);
    draw_text(cr, 204, 150, std::format("Cash:  {}g {}s", g.state().gold, g.state().silver), 5.4, 1.0, 0.95, 0.4);
}

void Renderer::render_bank(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("BANK"), 0, 0, 320, 200);
    const auto& s = g.state();
    draw_text(cr, 160, 14, std::format("Bank of {}", g.cities()[s.current_city].name), 7.2, 1.0, 0.95, 0.4, true);
    draw_text(cr, 140, 143, std::to_string(s.bank_gold), 7.0, 1.0, 1.0, 0.4, true);
    draw_text(cr, 280, 143, std::to_string(s.bank_silver), 7.0, 1.0, 1.0, 0.4, true);
    draw_text(cr, 140, 166, std::to_string(s.gold), 7.0, 1.0, 1.0, 0.4, true);
    draw_text(cr, 280, 166, std::to_string(s.silver), 7.0, 1.0, 1.0, 0.4, true);
    draw_text(cr, 52, 194, std::format("{}%", s.interest_rate), 6.5, 0.6, 1.0, 0.6, true);
    draw_text(cr, 246, 174, "L:10s R:1g", 4.6, 0.85, 0.85, 0.85, true);
}

void Renderer::render_inn(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("INN1"), 0, 0, 320, 200);
    fill_rect(cr, 40, 134, 240, 56, 0, 0, 0, 0.84);
    stroke_rect(cr, 40, 134, 240, 56, 0.9, 0.8, 0.3, 0.8);
    draw_text(cr, 160, 149, std::format("The Inn at {}", g.cities()[g.state().current_city].name), 6.8, 1.0, 0.9, 0.2, true);
    draw_text(cr, 160, 163, "Left-click: Listen to gossip  |  Right-click: Play dice", 5.2, 1, 1, 1, true);
    draw_text(cr, 160, 180, "Click here (or Esc) to leave Inn", 5.2, 0.8, 0.85, 0.9, true);
}

void Renderer::render_inn_gossip(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("INN1"), 0, 0, 320, 200);
    fill_rect(cr, 22, 128, 276, 60, 0, 0, 0, 0.88);
    stroke_rect(cr, 22, 128, 276, 60, 0.9, 0.8, 0.3, 0.8);
    draw_text(cr, 160, 142, "You overhear a sailor mutter...", 5.8, 0.85, 0.85, 0.9, true);
    draw_text(cr, 160, 160, g.gossip_text(), 5.3, 1.0, 0.95, 0.5, true);
    draw_text(cr, 160, 179, "Left-click: Listen more  |  Right-click: Back", 5.0, 0.8, 0.8, 0.8, true);
}

void Renderer::render_inn_dice(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("INN"), 0, 0, 320, 200);
    const auto& d = g.dice();
    const auto& s = g.state();
    // Highlight selected bet row
    stroke_rect(cr, 2, 38 + d.bet_type * 18, 70, 17, 1.0, 0.9, 0.1, 1.2);
    draw_text(cr, 220, 32, std::to_string(s.gold), 7.0, 1.0, 1.0, 0.4, false);
    draw_text(cr, 220, 48, std::to_string(s.silver), 7.0, 1.0, 1.0, 0.4, false);
    draw_text(cr, 37, 168, std::format("{}s", d.stake_silver), 7.2, 1.0, 1.0, 0.3, true);

    int f1 = d.rolling ? (6 + (int(g.anim_time() * 14.0) % 2)) : (d.die1 - 1);
    int f2 = d.rolling ? (6 + (int(g.anim_time() * 14.0 + 1) % 2)) : (d.die2 - 1);
    draw_surface(cr, assets_.sprite("INNSPR", f1), 130, 88);
    draw_surface(cr, assets_.sprite("INNSPR", f2), 205, 88);

    draw_text(cr, 195, 70, "Click felt to roll!", 6.2, 0.1, 0.1, 0.1, true, false);
    if (!d.result_text.empty()) {
        draw_text(cr, 160, 191, d.result_text, 6.0, 1.0, 0.95, 0.4, true);
    }
}

void Renderer::render_mayor(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("MAYORS"), 0, 0, 320, 200);
    fill_rect(cr, 8, 8, 206, 164, 0.04, 0.06, 0.12, 0.88);
    stroke_rect(cr, 8, 8, 206, 164, 0.8, 0.75, 0.3, 0.8);
    draw_text(cr, 111, 22, std::format("Mayor of {}", g.cities()[g.state().current_city].name), 6.5, 1.0, 0.9, 0.2, true);

    if (!g.mayor_paid()) {
        draw_text(cr, 16, 46, "Hello my dear captain!", 5.8, 1, 1, 1);
        draw_text(cr, 16, 62, "For 5 silver I will share", 5.5, 0.9, 0.9, 0.9);
        draw_text(cr, 16, 74, "market prices & coordinates", 5.5, 0.9, 0.9, 0.9);
        draw_text(cr, 16, 86, "for every port in the realm.", 5.5, 0.9, 0.9, 0.9);
        fill_rect(cr, 24, 132, 166, 22, 0.15, 0.35, 0.2);
        stroke_rect(cr, 24, 132, 166, 22, 0.5, 0.9, 0.5, 0.8);
        draw_text(cr, 107, 146, "PAY 5 SILVER FOR LEDGER", 5.6, 1, 1, 1, true);
    } else {
        const auto& c = g.cities()[g.mayor_selected_city()];
        draw_text(cr, 16, 36, std::format("Port: {} (type to jump: {})", c.name, g.mayor_query()), 5.0, 1.0, 0.95, 0.4);
        draw_text(cr, 16, 47, std::format("Pos: {} {} : {} {}  |  {}",
                  std::abs(int(c.lat)), c.lat >= 0 ? "N" : "S",
                  std::abs(int(c.lon)), c.lon >= 0 ? "E" : "W",
                  c.has_gun_training ? "Gun Training" : "Press Gang"), 4.9, 0.7, 0.9, 1.0);
        const auto& m = g.state().markets[g.mayor_selected_city()];
        for (int i = 0; i < NUM_COMMODITIES; ++i) {
            draw_text(cr, 20, 62 + i * 12, std::format("{:<10} : {:>3} silver", COMMODITY_NAMES[i], m.prices[i]), 5.4, 1, 1, 1);
        }
        fill_rect(cr, 12, 177, 70, 16, 0.12, 0.2, 0.35);
        draw_text(cr, 47, 188, "< PREV", 5.2, 1, 1, 1, true);
        fill_rect(cr, 86, 177, 74, 16, 0.12, 0.2, 0.35);
        draw_text(cr, 123, 188, "NEXT >", 5.2, 1, 1, 1, true);
    }

    if (g.known_port_count() > 0) {
        fill_rect(cr, 164, 177, 84, 16, 0.12, 0.32, 0.2);
        stroke_rect(cr, 164, 177, 84, 16, 0.45, 0.9, 0.55, 0.7);
        draw_text(cr, 206, 188, "ARBITRAGE", 5.0, 1, 1, 1, true);
    }

    fill_rect(cr, 252, 177, 58, 16, 0.3, 0.15, 0.15);
    draw_text(cr, 281, 188, "LEAVE", 5.2, 1, 1, 1, true);
}

void Renderer::render_guild(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.05, 0.07, 0.14);
    stroke_rect(cr, 10, 10, 300, 180, 0.85, 0.75, 0.3, 1.0);
    draw_text(cr, 160, 24, "THE MERCHANT GUILD", 8.0, 1.0, 0.9, 0.2, true);

    int pidx = g.offered_mission() ? g.offered_mission()->portrait_idx : 0;
    int px = (pidx % 4) * 160;
    int py = (pidx / 4) * 100;
    draw_surface_crop(cr, assets_.screen("MISH"), px, py, 160, 100, 20, 36, 80, 100);
    stroke_rect(cr, 20, 36, 80, 100, 0.7, 0.7, 0.8, 0.8);

    if (g.state().mission) {
        draw_text(cr, 112, 56, "Active contract:", 6.0, 0.8, 0.9, 1.0);
        draw_text(cr, 112, 72, g.state().mission->cargo_name, 6.2, 1.0, 0.95, 0.4);
        draw_text(cr, 112, 86, std::format("To: {}", g.cities()[g.state().mission->dest_city].name), 6.0, 1, 1, 1);
        draw_text(cr, 112, 100, std::format("Pay: {} gold", g.state().mission->reward_gold), 6.0, 0.6, 1.0, 0.6);
    } else if (g.state().failed_missions >= 3) {
        draw_text(cr, 112, 66, "You have lost too many", 6.0, 1.0, 0.5, 0.5);
        draw_text(cr, 112, 80, "cargoes! The Guild will", 6.0, 1.0, 0.5, 0.5);
        draw_text(cr, 112, 94, "no longer trust you.", 6.0, 1.0, 0.5, 0.5);
    } else if (g.total_guns() < 30) {
        draw_text(cr, 112, 66, "The Guild requires ships", 5.8, 1, 1, 1);
        draw_text(cr, 112, 80, "with at least 30 guns", 5.8, 1.0, 0.8, 0.3);
        draw_text(cr, 112, 94, std::format("(You currently have {})", g.total_guns()), 5.5, 0.8, 0.8, 0.8);
    } else if (g.free_hold() < 20) {
        draw_text(cr, 112, 66, "Your hold is almost full!", 5.8, 1, 1, 1);
        draw_text(cr, 112, 80, "Need at least 20 tons free.", 5.8, 1.0, 0.8, 0.3);
    } else if (g.offered_mission()) {
        const auto& m = *g.offered_mission();
        draw_text(cr, 112, 54, "My good sir, please carry:", 5.6, 0.9, 0.9, 0.9);
        draw_text(cr, 112, 70, m.cargo_name, 6.4, 1.0, 0.95, 0.3);
        draw_text(cr, 112, 84, std::format("Destination: {}", g.cities()[m.dest_city].name), 5.6, 1, 1, 1);
        draw_text(cr, 112, 98, std::format("Reward: {} gold (to bank)", m.reward_gold), 5.8, 0.6, 1.0, 0.6);
        fill_rect(cr, 112, 124, 78, 22, 0.15, 0.35, 0.2);
        draw_text(cr, 151, 138, "ACCEPT", 5.8, 1, 1, 1, true);
        fill_rect(cr, 200, 124, 78, 22, 0.35, 0.15, 0.15);
        draw_text(cr, 239, 138, "DECLINE", 5.8, 1, 1, 1, true);
    } else {
        draw_text(cr, 112, 72, "No cargoes today.", 6.0, 0.9, 0.9, 0.9);
        draw_text(cr, 112, 86, "Try again tomorrow.", 6.0, 0.9, 0.9, 0.9);
    }

    fill_rect(cr, 110, 172, 100, 15, 0.25, 0.15, 0.15);
    draw_text(cr, 160, 182, "LEAVE GUILD", 5.5, 1, 1, 1, true);
}

void Renderer::render_gate(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("SYSTEM"), 0, 0, 320, 200);
    if (!g.from_title_gate()) {
        draw_text(cr, 160, 144, "Gatekeeper fee: 1 Gold per Save/Load", 5.0, 0.9, 0.85, 0.4, true);
    }
    if (g.save_load_mode() != 0) {
        fill_rect(cr, 40, 24, 240, 160, 0.05, 0.07, 0.14, 0.95);
        stroke_rect(cr, 40, 24, 240, 160, 0.9, 0.8, 0.3, 1.0);
        draw_text(cr, 160, 39, g.save_load_mode() == 1 ? "SAVE GAME - SELECT SLOT (1-5)" : "LOAD GAME - SELECT SLOT (1-5)",
                  6.2, 1.0, 0.9, 0.2, true);
        for (int i = 1; i <= 5; ++i) {
            double y = 46 + (i - 1) * 22;
            fill_rect(cr, 54, y, 212, 18, 0.12, 0.16, 0.24);
            stroke_rect(cr, 54, y, 212, 18, 0.5, 0.6, 0.8, 0.6);
            draw_text(cr, 62, y + 12, std::format("{}. {}", i, g.slot_summary(i)), 5.4, 1, 1, 1);
        }
        draw_text(cr, 160, 174, "Click here to Cancel", 5.5, 0.9, 0.6, 0.6, true);
    }
}

void Renderer::render_tower(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.06, 0.06, 0.08);
    if (g.tower_phase() >= 1) {
        draw_surface(cr, assets_.screen("AZR"), 0, 0, 192, 200);
        for (int i = 0; i < NUM_SWORDS; ++i) {
            if (g.state().sword_returned[i]) {
                draw_surface(cr, assets_.sprite("SWORDS", SWORDS[i].sprite_idx), SWORDS[i].statue_x, SWORDS[i].statue_y);
            }
        }
    } else {
        draw_surface(cr, assets_.screen("PRIEST"), 0, 0, 208, 200);
    }
    fill_rect(cr, 196, 10, 118, 180, 0.04, 0.05, 0.1, 0.9);
    stroke_rect(cr, 196, 10, 118, 180, 0.8, 0.75, 0.3, 0.8);
    draw_text(cr, 255, 24, "AZRIEL'S TOWER", 5.8, 1.0, 0.9, 0.2, true);
    double y = 40;
    for (const auto& line : g.tower_lines()) {
        // Simple word-wrap for narrow panel
        size_t pos = 0;
        while (pos < line.size() && y < 170) {
            size_t len = std::min<size_t>(21, line.size() - pos);
            if (pos + len < line.size()) {
                auto sp = line.rfind(' ', pos + len);
                if (sp != std::string::npos && sp > pos) len = sp - pos;
            }
            draw_text(cr, 202, y, line.substr(pos, len), 4.7, 0.95, 0.95, 0.95);
            pos += len;
            while (pos < line.size() && line[pos] == ' ') pos++;
            y += 9.5;
        }
        y += 3.0;
    }
    draw_text(cr, 255, 182, "Click to continue", 4.8, 0.9, 0.85, 0.4, true);
}

void Renderer::render_battle(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("SEABAT"), 0, 0, 320, 200);
    const auto& b = g.battle();
    int tick = int(b.anim_timer * 4.0) % 2;

    // Player ship (left) — BTTLSPV2 0..5 (0-1 healthy, 2-3 damaged, 4-5 burning)
    int p_tier = (g.state().damage >= 7.0) ? 4 : (g.state().damage >= 3.5 ? 2 : 0);
    double px = 28;
    double py = 86 + std::sin(b.anim_timer * 2.5) * 2.0;
    draw_surface(cr, assets_.sprite("BTTLSPV2", p_tier + tick), px, py);

    // Pirate ship (right) — BTTLSPV2 6..11, slides closer as distance decreases
    int e_tier = (b.enemy_damage >= 7.0) ? 10 : (b.enemy_damage >= 3.5 ? 8 : 6);
    double close = 1.0 - std::clamp((b.distance_yards - 250.0) / 1550.0, 0.0, 1.0);
    double ex = 250 - close * 95;
    double ey = 86 + std::cos(b.anim_timer * 2.5) * 2.0;
    draw_surface(cr, assets_.sprite("BTTLSPV2", e_tier + tick), ex, ey);

    // Cannonball projectiles / explosions
    if (b.player_proj_t >= 0.0) {
        double cx = px + 36 + (ex - px - 20) * b.player_proj_t;
        double cy = py + 18 - std::sin(b.player_proj_t * M_PI) * 32.0;
        draw_surface(cr, assets_.sprite("BTTLSPV2", 12 + (int(b.player_proj_t * 6) % 7)), cx, cy);
        if (b.player_proj_t > 0.85) {
            draw_surface(cr, assets_.sprite("BTTLSPV2", 21 + (int(b.anim_timer * 15) % 4)), ex + 10, ey + 14);
        }
    }
    if (b.enemy_proj_t >= 0.0) {
        double cx = ex - (ex - px - 20) * b.enemy_proj_t;
        double cy = ey + 18 - std::sin(b.enemy_proj_t * M_PI) * 32.0;
        draw_surface(cr, assets_.sprite("BTTLSPV2", 12 + (int(b.enemy_proj_t * 6) % 7)), cx, cy);
        if (b.enemy_proj_t > 0.85) {
            draw_surface(cr, assets_.sprite("BTTLSPV2", 21 + (int(b.anim_timer * 15) % 4)), px + 14, py + 14);
        }
    }

    // HUD
    fill_rect(cr, 0, 0, 320, 26, 0, 0, 0, 0.78);
    draw_text(cr, 10, 11, std::format("Your Damage: {:.0f}/10   Ammo: {}", g.state().damage, g.state().ammo), 5.6, 0.6, 1.0, 0.6);
    draw_text(cr, 190, 11, std::format("Pirate Damage: {:.0f}/10", b.enemy_damage), 5.6, 1.0, 0.5, 0.5);
    draw_text(cr, 160, 22, std::format("Distance: {:.0f} yards", b.distance_yards), 5.6, 1.0, 0.95, 0.4, true);

    fill_rect(cr, 0, 178, 320, 22, 0, 0, 0, 0.82);
    draw_text(cr, 160, 192, b.status_text, 6.8, 1.0, 0.92, 0.3, true);
}

void Renderer::render_battle_report(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.04, 0.06, 0.12);
    stroke_rect(cr, 20, 14, 280, 172, 0.9, 0.8, 0.3, 1.0);
    const auto& b = g.battle();
    draw_text(cr, 160, 30, "BATTLE REPORT", 8.0, 1.0, 0.9, 0.2, true);
    double y = 50;
    auto line = [&](const std::string& t) { draw_text(cr, 40, y, t, 6.0, 1, 1, 1); y += 14; };
    line(std::format("Crew lost / injured:  {}", b.crew_lost));
    line(std::format("Rounds fired:         {}", b.rounds_fired));
    line(std::format("Rounds in magazine:   {}", g.state().ammo));
    line(std::format("Damage incurred:      {:.0f}", std::max(0.0, g.state().damage - b.start_player_dmg)));
    line(std::format("Total hull damage:    {:.0f} / 10", g.state().damage));
    int gl = 0; for (int x : b.guns_lost) gl += x;
    line(std::format("Guns lost:            {}", gl));
    draw_text(cr, 160, 174, "Click / Space to continue", 5.8, 0.9, 0.85, 0.4, true);
}

void Renderer::render_salvage(cairo_t* cr, const Game& g) const {
    draw_surface(cr, assets_.screen("SEABED"), 0, 0, 320, 200);
    const auto& sv = g.salvage();
    int sf = 6 + (int(g.anim_time() * 4.0) % 3);
    draw_surface(cr, assets_.sprite("SALVAGES", sf), 132, 8);
    // Winch rope
    cairo_set_source_rgb(cr, 0.85, 0.8, 0.6);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 160, 48);
    cairo_line_to(cr, 160, sv.hook_y);
    cairo_stroke(cr);
    // Hook
    draw_surface(cr, assets_.sprite("SALVAGES", 4), 152, sv.hook_y);
    // Sword
    draw_surface(cr, assets_.sprite("SALVAGES", 3), 146, sv.sword_y);

    fill_rect(cr, 40, 180, 240, 16, 0, 0, 0, 0.78);
    draw_text(cr, 160, 191, sv.phase == 0 ? "Lowering grappling hook..." : "Hauling the Sword of Azriel aboard!",
              5.8, 1.0, 0.95, 0.4, true);
}

void Renderer::render_ditch(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.08, 0.05, 0.05);
    stroke_rect(cr, 16, 10, 288, 180, 1.0, 0.5, 0.3, 1.0);
    draw_text(cr, 160, 24, std::format("DITCH CARGO - Need 400t free (have {}t)", g.free_hold()), 6.2, 1.0, 0.8, 0.3, true);
    for (int i = 0; i < NUM_COMMODITIES; ++i) {
        double y = 34 + i * 16;
        fill_rect(cr, 36, y, 248, 14, 0.14, 0.1, 0.1);
        draw_text(cr, 46, y + 10, std::format("{:<10} : {:>4} tons   (L: -10t, R: -50t)", COMMODITY_NAMES[i], g.state().cargo[i]), 5.4, 1, 1, 1);
    }
    draw_text(cr, 160, 182, "Click here to leave wreckage", 5.5, 0.9, 0.7, 0.7, true);
}

void Renderer::render_game_over(cairo_t* cr, const Game& g) const {
    fill_rect(cr, 0, 0, 320, 200, 0.08, 0.0, 0.0);
    draw_text(cr, 160, 56, "THE END", 16.0, 1.0, 0.25, 0.25, true);
    draw_text(cr, 160, 92, g.game_over_reason(), 6.2, 1.0, 0.9, 0.9, true);
    draw_text(cr, 160, 144, "[R] Restart   |   [I] Invoke Eye of Azriel   |   [E] Quit", 5.8, 1.0, 0.9, 0.3, true);
}

void Renderer::render_victory(cairo_t* cr, const Game& g) const {
    int frame = int(g.anim_time() * 4.0) % 4;
    static constexpr const char* frames[4] = {"AZR1", "AZR2", "AZR3", "AZR4"};
    draw_surface(cr, assets_.screen(frames[frame]), 0, 0, 320, 200);
    fill_rect(cr, 20, 54, 280, 92, 0.02, 0.05, 0.12, 0.84);
    stroke_rect(cr, 20, 54, 280, 92, 1.0, 0.9, 0.2, 1.2);
    draw_text(cr, 160, 80, "AZRIEL SMILES!", 12.0, 1.0, 0.92, 0.2, true);
    draw_text(cr, 160, 102, "All seven swords are restored to the statue.", 6.0, 1, 1, 1, true);
    draw_text(cr, 160, 116, "The curse of madness is lifted forever!", 6.0, 0.7, 1.0, 0.7, true);
    draw_text(cr, 160, 136, "Click to return to Title", 5.4, 0.9, 0.85, 0.4, true);
}

void Renderer::render_dialog(cairo_t* cr, const ModalDialog& d) const {
    double h = 52.0 + d.lines.size() * 12.0;
    double w = 248.0;
    double x = (VIRTUAL_W - w) * 0.5;
    double y = (VIRTUAL_H - h) * 0.5;
    fill_rect(cr, 0, 0, VIRTUAL_W, VIRTUAL_H, 0, 0, 0, 0.45);
    fill_rect(cr, x, y, w, h, 0.05, 0.07, 0.15, 0.96);
    stroke_rect(cr, x, y, w, h, 1.0, 0.88, 0.25, 1.2);
    draw_text(cr, 160, y + 15, d.title, 7.2, 1.0, 0.92, 0.25, true);
    double ly = y + 31;
    for (const auto& line : d.lines) {
        draw_text(cr, 160, ly, line, 5.5, 0.96, 0.96, 0.96, true);
        ly += 12;
    }
    if (d.no_label.empty()) {
        draw_text(cr, 160, y + h - 9, d.yes_label, 5.0, 0.85, 0.9, 0.4, true);
    } else {
        draw_text(cr, x + w * 0.27, y + h - 9, d.yes_label, 4.7, 0.55, 1.0, 0.55, true);
        draw_text(cr, x + w * 0.73, y + h - 9, d.no_label, 4.7, 1.0, 0.55, 0.55, true);
    }
}

} // namespace azriel
