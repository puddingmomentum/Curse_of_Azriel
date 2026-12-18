#include "game.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <fstream>
#include <gdk/gdkkeysyms.h>
#include <sstream>

namespace azriel {

Game::Game(AssetManager& assets, std::filesystem::path save_dir)
    : assets_(assets), save_dir_(std::move(save_dir)), rng_(std::random_device{}()) {
    std::filesystem::create_directories(save_dir_);
}

void Game::init_world() {
    for (auto& row : grid_) {
        row.fill("");
    }
    for (const auto& tp : WORLD_TILES) {
        if (tp.sector_x >= 0 && tp.sector_x < GRID_W && tp.sector_y >= 0 && tp.sector_y < GRID_H) {
            grid_[tp.sector_y][tp.sector_x] = tp.tile_name;
        }
    }

    cities_ = make_initial_cities();
    for (auto& c : cities_) {
        // Locate sector containing this city's tile
        bool found = false;
        for (const auto& tp : WORLD_TILES) {
            if (std::string_view(tp.tile_name) == c.tile_name) {
                c.sector_x = tp.sector_x;
                c.sector_y = tp.sector_y;
                found = true;
                break;
            }
        }
        if (!found) {
            c.sector_x = std::clamp(int((c.lon + 180.0) / DEG_PER_SECTOR), 0, GRID_W - 1);
            c.sector_y = std::clamp(int((180.0 - c.lat) / DEG_PER_SECTOR), 0, GRID_H - 1);
        }
        // Preferred pixel inside tile based on fractional position in sector
        double fx = ((c.lon + 180.0) - c.sector_x * DEG_PER_SECTOR) / DEG_PER_SECTOR;
        double fy = ((180.0 - c.lat) - c.sector_y * DEG_PER_SECTOR) / DEG_PER_SECTOR;
        int pref_x = std::clamp(int(fx * VIRTUAL_W), 24, VIRTUAL_W - 24);
        int pref_y = std::clamp(int(fy * VIRTUAL_H), 24, VIRTUAL_H - 24);
        auto [dx, dy] = assets_.find_dock_anchor(c.tile_name, pref_x, pref_y);
        c.dock_px = dx;
        c.dock_py = dy;
    }

    // Separate twin-port anchors slightly if two cities ended up on the exact same pixel
    for (size_t i = 0; i < cities_.size(); ++i) {
        for (size_t j = i + 1; j < cities_.size(); ++j) {
            if (cities_[i].sector_x == cities_[j].sector_x &&
                cities_[i].sector_y == cities_[j].sector_y) {
                int dx = cities_[i].dock_px - cities_[j].dock_px;
                int dy = cities_[i].dock_py - cities_[j].dock_py;
                if (dx * dx + dy * dy < 36 * 36) {
                    int alt_x = (cities_[i].dock_px < 160) ? 260 : 60;
                    int alt_y = (cities_[i].dock_py < 100) ? 150 : 50;
                    auto [nx, ny] = assets_.find_dock_anchor(cities_[j].tile_name, alt_x, alt_y);
                    if ((nx - cities_[i].dock_px) * (nx - cities_[i].dock_px) +
                        (ny - cities_[i].dock_py) * (ny - cities_[i].dock_py) > 28 * 28) {
                        cities_[j].dock_px = nx;
                        cities_[j].dock_py = ny;
                    }
                }
            }
        }
    }
}

void Game::new_game() {
    s_ = SaveSnapshot{};
    s_.valid = true;
    s_.markets.resize(cities_.size());
    s_.known_markets.assign(cities_.size(), KnownMarket{});
    s_.pinned_route.reset();
    std::uniform_int_distribution<int> mult(65, 145);
    for (auto& m : s_.markets) {
        for (int i = 0; i < NUM_COMMODITIES; ++i) {
            m.prices[i] = std::max(2, COMMODITY_BASE_PRICE[i] * mult(rng_) / 100);
        }
    }
    record_city_market(ARONS_BAY_IDX);
    // Start just outside Arons Bay
    const auto& aron = cities_[ARONS_BAY_IDX];
    auto [sx, sy] = assets_.find_nearest_ocean(aron.tile_name, std::clamp(aron.dock_px + 22, 16, 304), std::clamp(aron.dock_py + 12, 16, 184));
    s_.world_x = aron.sector_x * VIRTUAL_W + sx;
    s_.world_y = aron.sector_y * VIRTUAL_H + sy;
    s_.current_city = ARONS_BAY_IDX;

    // Storm starts in the NW
    s_.storm_x = 4 * VIRTUAL_W + 160;
    s_.storm_y = 4 * VIRTUAL_H + 100;
    s_.storm_vx = 9.0;
    s_.storm_vy = 6.0;

    eye_ = s_;
    stop_ship();
    ship_dir_ = 2;
    day_accum_ = 0.0;
    event_cooldown_ = 12.0;
    dock_cooldown_ = 3.0;
    ground_cooldown_ = 0.0;
    show_chart_ = false;
    show_ledger_ = false;
    ledger_tab_ = 0;
    ledger_from_here_ = true;
    ledger_sort_ratio_ = false;
    ledger_scroll_ = 0;
    dialog_ = {};
    screen_ = ScreenState::Sailing;
    show_toast("Orders, Captain? (Arrow keys / click to sail, M for chart)", 5.0);
}

const std::string& Game::tile_at(int sx, int sy) const {
    static const std::string empty;
    if (sx < 0 || sx >= GRID_W || sy < 0 || sy >= GRID_H) return empty;
    return grid_[sy][sx];
}

int Game::current_sector_x() const {
    return std::clamp(int(s_.world_x) / VIRTUAL_W, 0, GRID_W - 1);
}

int Game::current_sector_y() const {
    return std::clamp(int(s_.world_y) / VIRTUAL_H, 0, GRID_H - 1);
}

double Game::world_to_lat(double wy) const {
    return 180.0 - (wy / (GRID_H * VIRTUAL_H)) * 360.0;
}

double Game::world_to_lon(double wx) const {
    return (wx / (GRID_W * VIRTUAL_W)) * 360.0 - 180.0;
}

std::pair<double, double> Game::lat_lon_to_world(double lat, double lon) const {
    double wx = ((lon + 180.0) / 360.0) * (GRID_W * VIRTUAL_W);
    double wy = ((180.0 - lat) / 360.0) * (GRID_H * VIRTUAL_H);
    return {wx, wy};
}

std::string Game::format_lat_lon(double wx, double wy) const {
    int lat = int(std::round(world_to_lat(wy)));
    int lon = int(std::round(world_to_lon(wx)));
    return std::format("{} {} : {} {}", std::abs(lat), lat >= 0 ? "N" : "S",
                       std::abs(lon), lon >= 0 ? "E" : "W");
}

std::string Game::format_date(int d, int m, int y) const {
    return std::format("{} {} {} AZ", d, MONTH_NAMES[std::clamp(m - 1, 0, 11)], y);
}

int Game::total_guns() const {
    int t = 0;
    for (int g : s_.guns) t += g;
    return t;
}

int Game::total_cargo() const {
    int t = 0;
    for (int c : s_.cargo) t += c;
    if (s_.mission) t += s_.mission->weight_tons;
    if (s_.carrying_sword >= 0) t += 400;
    return t;
}

int Game::free_hold() const {
    return std::max(0, SHIP_CLASSES[s_.ship_class].hold_capacity - total_cargo());
}

int Game::total_silver_hand() const { return s_.gold * SILVER_PER_GOLD + s_.silver; }
int Game::total_silver_bank() const { return s_.bank_gold * SILVER_PER_GOLD + s_.bank_silver; }

void Game::normalize_money() {
    int h = std::max(0, total_silver_hand());
    s_.gold = h / SILVER_PER_GOLD;
    s_.silver = h % SILVER_PER_GOLD;
    int b = std::max(0, total_silver_bank());
    s_.bank_gold = b / SILVER_PER_GOLD;
    s_.bank_silver = b % SILVER_PER_GOLD;
}

bool Game::spend_hand_silver(int amt) {
    if (amt < 0 || total_silver_hand() < amt) return false;
    int rem = total_silver_hand() - amt;
    s_.gold = rem / SILVER_PER_GOLD;
    s_.silver = rem % SILVER_PER_GOLD;
    return true;
}

void Game::add_hand_silver(int amt) {
    int tot = std::max(0, total_silver_hand() + amt);
    s_.gold = tot / SILVER_PER_GOLD;
    s_.silver = tot % SILVER_PER_GOLD;
}

void Game::add_bank_silver(int amt) {
    int tot = std::max(0, total_silver_bank() + amt);
    s_.bank_gold = tot / SILVER_PER_GOLD;
    s_.bank_silver = tot % SILVER_PER_GOLD;
}

int Game::ship_price_gold(int cls_idx) const {
    int timber = s_.markets[s_.current_city].prices[5];
    double factor = double(timber) / COMMODITY_BASE_PRICE[5];
    return std::max(5, int(std::round(SHIP_CLASSES[cls_idx].base_price_gold * factor)));
}

int Game::ship_trade_value_gold() const {
    int raw = ship_price_gold(s_.ship_class);
    // Loses 3/5 of original value when used (keeps 2/5), minus damage penalty
    int used = int(std::round(raw * 0.4));
    int dmg_pen = int(std::round(used * (s_.damage / 10.0) * 0.6));
    return std::max(1, used - dmg_pen);
}

int Game::repair_cost_silver() const {
    if (s_.damage <= 0.01) return 0;
    int timber = s_.markets[s_.current_city].prices[5];
    return std::max(10, int(std::ceil(s_.damage * timber * 1.8 * (1 + s_.ship_class * 0.4))));
}

int Game::gun_price_silver(int gun_idx) const {
    int minerals = s_.markets[s_.current_city].prices[2];
    double factor = double(minerals) / COMMODITY_BASE_PRICE[2];
    return std::max(10, int(std::round(GUN_SPECS[gun_idx].base_price_silver * factor)));
}

int Game::ammo_price_silver() const {
    int minerals = s_.markets[s_.current_city].prices[2];
    double factor = double(minerals) / COMMODITY_BASE_PRICE[2];
    return std::max(4, int(std::round(AMMO_PACK_BASE_SILVER * factor)));
}

int Game::surgeon_fee_silver() const {
    return 15 + s_.ship_class * 10;
}

int Game::eye_fee_silver() const {
    return 120 + s_.ship_class * 80;
}

void Game::show_toast(const std::string& msg, double secs) {
    toast_ = msg;
    toast_timer_ = secs;
}

void Game::show_info(const std::string& title, std::vector<std::string> lines) {
    dialog_ = {};
    dialog_.kind = DialogKind::Info;
    dialog_.title = title;
    dialog_.lines = std::move(lines);
    dialog_.yes_label = "Click / Space to continue";
}

void Game::fluctuate_markets() {
    std::uniform_int_distribution<int> delta(-2, 2);
    for (auto& m : s_.markets) {
        for (int i = 0; i < NUM_COMMODITIES; ++i) {
            int base = COMMODITY_BASE_PRICE[i];
            m.prices[i] = std::clamp(m.prices[i] + delta(rng_), std::max(2, base / 2), base * 2);
        }
    }
    std::uniform_int_distribution<int> ir(2, 9);
    s_.interest_rate = ir(rng_);
}

void Game::ensure_ledger_size() {
    if (s_.known_markets.size() != cities_.size()) {
        s_.known_markets.resize(cities_.size());
    }
}

void Game::record_city_market(int city_idx) {
    if (city_idx < 0 || city_idx >= int(cities_.size())) return;
    if (cities_[city_idx].is_azriel_tower) return;
    ensure_ledger_size();
    auto& km = s_.known_markets[city_idx];
    km.known = true;
    km.prices = s_.markets[city_idx].prices;
    km.day = s_.day;
    km.month = s_.month;
    km.year = s_.year;
}

void Game::record_all_markets() {
    for (int i = 0; i < int(cities_.size()); ++i) {
        record_city_market(i);
    }
}

int Game::market_age_days(const KnownMarket& km) const {
    if (!km.known) return 9999;
    int now = s_.year * 360 + (s_.month - 1) * 30 + s_.day;
    int then = km.year * 360 + (km.month - 1) * 30 + km.day;
    return std::max(0, now - then);
}

int Game::known_port_count() const {
    int cnt = 0;
    for (int i = 0; i < int(s_.known_markets.size()) && i < int(cities_.size()); ++i) {
        if (s_.known_markets[i].known && !cities_[i].is_azriel_tower) cnt++;
    }
    return cnt;
}

std::vector<int> Game::known_port_indices() const {
    std::vector<int> out;
    for (int i = 0; i < int(s_.known_markets.size()) && i < int(cities_.size()); ++i) {
        if (s_.known_markets[i].known && !cities_[i].is_azriel_tower) out.push_back(i);
    }
    return out;
}

std::vector<TradeRoute> Game::compute_arbitrage_routes(bool from_here, bool sort_by_ratio) const {
    std::vector<TradeRoute> routes;
    int n = std::min(int(cities_.size()), int(s_.known_markets.size()));
    for (int b = 0; b < n; ++b) {
        if (from_here && b != s_.current_city) continue;
        if (cities_[b].is_azriel_tower || !s_.known_markets[b].known) continue;
        for (int s = 0; s < n; ++s) {
            if (b == s || cities_[s].is_azriel_tower || !s_.known_markets[s].known) continue;
            // Shortest wrapped longitude distance in degrees
            double dlon = std::abs(cities_[s].lon - cities_[b].lon);
            if (dlon > 180.0) dlon = 360.0 - dlon;
            double dlat = cities_[s].lat - cities_[b].lat;
            int dist = std::max(1, int(std::round(std::hypot(dlon, dlat))));
            int age = std::max(market_age_days(s_.known_markets[b]), market_age_days(s_.known_markets[s]));

            for (int c = 0; c < NUM_COMMODITIES; ++c) {
                int bp = s_.known_markets[b].prices[c];
                int sp = s_.known_markets[s].prices[c];
                int prof = sp - bp;
                if (prof <= 0) continue;
                routes.push_back(TradeRoute{b, s, c, bp, sp, prof, dist, age});
            }
        }
    }
    std::sort(routes.begin(), routes.end(), [sort_by_ratio](const TradeRoute& a, const TradeRoute& b) {
        if (sort_by_ratio) {
            double ra = double(a.profit) / std::max(5, a.dist_deg);
            double rb = double(b.profit) / std::max(5, b.dist_deg);
            if (std::abs(ra - rb) > 1e-6) return ra > rb;
        }
        if (a.profit != b.profit) return a.profit > b.profit;
        return a.dist_deg < b.dist_deg;
    });
    return routes;
}

bool Game::can_open_ledger() const {
    return screen_ == ScreenState::Sailing ||
           screen_ == ScreenState::Harbour ||
           screen_ == ScreenState::City ||
           screen_ == ScreenState::TradingPost ||
           screen_ == ScreenState::Mayor;
}

void Game::advance_days(int n) {
    for (int k = 0; k < n; ++k) {
        s_.day++;
        if (s_.day > 30) {
            s_.day = 1;
            s_.month++;
            // Monthly bank interest
            if (total_silver_bank() > 0) {
                int interest = int(total_silver_bank() * (s_.interest_rate / 100.0) / 12.0);
                add_bank_silver(std::max(1, interest));
            }
            if (s_.month > 12) {
                s_.month = 1;
                s_.year++;
            }
        }
        // Food consumption: roughly 1 ton per 12 crew per day
        int crew = s_.fit_crew + s_.injured_crew + s_.officers;
        int food_used = std::max(1, crew / 12);
        if (s_.cargo[0] >= food_used) {
            s_.cargo[0] -= food_used;
            if (s_.cargo[0] > 0 && s_.cargo[0] <= food_used * 3 && screen_ == ScreenState::Sailing && !dialog_.active()) {
                show_toast("Food running low! Reach land soon!", 3.5);
            }
        } else {
            s_.cargo[0] = 0;
            // Starvation / desertion
            if (s_.fit_crew > 0) s_.fit_crew = std::max(0, s_.fit_crew - 2);
            show_toast("Out of food! Crew starving!", 3.0);
        }
        // Injured crew healing / dying
        if (s_.injured_crew > 0) {
            if (s_.has_surgeon) {
                int healed = std::max(1, s_.injured_crew / 2);
                s_.injured_crew -= healed;
                s_.fit_crew += healed;
            } else {
                s_.injured_crew = std::max(0, s_.injured_crew - 1);
            }
        }
        if (s_.day % 5 == 0) fluctuate_markets();
    }
}

bool Game::is_world_ocean(double wx, double wy) const {
    double max_w = GRID_W * VIRTUAL_W;
    while (wx < 0) wx += max_w;
    while (wx >= max_w) wx -= max_w;
    if (wy < 4 || wy >= GRID_H * VIRTUAL_H - 4) return false;
    int sx = int(wx) / VIRTUAL_W;
    int sy = int(wy) / VIRTUAL_H;
    int px = int(wx) % VIRTUAL_W;
    int py = int(wy) % VIRTUAL_H;
    const auto& tile = tile_at(sx, sy);
    if (tile.empty()) return true;
    return assets_.is_ocean(tile, px, py);
}

void Game::set_ship_heading_from_dir(int dir) {
    ship_dir_ = dir;
    double spd = SHIP_CLASSES[s_.ship_class].speed_px_per_sec;
    double diag = spd * 0.7071;
    switch (dir) {
        case 0: ship_vx_ = 0; ship_vy_ = -spd; break;     // N
        case 1: ship_vx_ = 0; ship_vy_ = spd; break;      // S
        case 2: ship_vx_ = -spd; ship_vy_ = 0; break;     // W
        case 3: ship_vx_ = spd; ship_vy_ = 0; break;      // E
        case 4: ship_vx_ = -diag; ship_vy_ = -diag; break;// NW
        case 5: ship_vx_ = diag; ship_vy_ = -diag; break; // NE
        case 6: ship_vx_ = -diag; ship_vy_ = diag; break; // SW
        case 7: ship_vx_ = diag; ship_vy_ = diag; break;  // SE
    }
}

void Game::stop_ship() {
    ship_vx_ = 0.0;
    ship_vy_ = 0.0;
}

void Game::update(double dt) {
    dt = std::min(dt, 0.1);
    anim_time_ += dt;
    if (toast_timer_ > 0.0) {
        toast_timer_ = std::max(0.0, toast_timer_ - dt);
        if (toast_timer_ == 0.0) toast_.clear();
    }
    if (dialog_.active()) return;

    switch (screen_) {
        case ScreenState::Sailing:
            update_sailing(dt);
            break;
        case ScreenState::Docking:
            docking_t_ += dt;
            if (docking_t_ >= 2.2) {
                enter_harbour(pending_dock_city_);
            }
            break;
        case ScreenState::SeaBattle:
            update_battle(dt);
            break;
        case ScreenState::Salvage:
            update_salvage(dt);
            break;
        case ScreenState::InnDice:
            update_dice(dt);
            break;
        default:
            break;
    }
}

void Game::update_sailing(double dt) {
    if (ground_cooldown_ > 0) ground_cooldown_ = std::max(0.0, ground_cooldown_ - dt);
    if (dock_cooldown_ > 0) dock_cooldown_ = std::max(0.0, dock_cooldown_ - dt);
    if (event_cooldown_ > 0) event_cooldown_ = std::max(0.0, event_cooldown_ - dt);

    // Move Breath of Azriel storm
    double max_w = GRID_W * VIRTUAL_W;
    double max_h = GRID_H * VIRTUAL_H;
    s_.storm_x += s_.storm_vx * dt;
    s_.storm_y += s_.storm_vy * dt;
    if (s_.storm_x < 0) s_.storm_x += max_w;
    if (s_.storm_x >= max_w) s_.storm_x -= max_w;
    if (s_.storm_y < 60 || s_.storm_y > max_h - 60) s_.storm_vy = -s_.storm_vy;

    // Move ship
    bool moving = (ship_vx_ != 0.0 || ship_vy_ != 0.0);
    if (moving) {
        double nx = s_.world_x + ship_vx_ * dt;
        double ny = s_.world_y + ship_vy_ * dt;
        if (nx < 0) nx += max_w;
        if (nx >= max_w) nx -= max_w;
        ny = std::clamp(ny, 8.0, max_h - 8.0);

        // Check a small 3-pixel hull radius
        bool clear = is_world_ocean(nx, ny) &&
                     is_world_ocean(nx - 3, ny) && is_world_ocean(nx + 3, ny) &&
                     is_world_ocean(nx, ny - 3) && is_world_ocean(nx, ny + 3);
        if (clear) {
            s_.world_x = nx;
            s_.world_y = ny;
        } else {
            // Check if we're right next to a port dock before blaming running aground
            bool near_port = false;
            for (const auto& c : cities_) {
                double cx = c.sector_x * VIRTUAL_W + c.dock_px;
                double cy = c.sector_y * VIRTUAL_H + c.dock_py;
                if (std::hypot(nx - cx, ny - cy) < 22.0) {
                    near_port = true;
                    break;
                }
            }
            stop_ship();
            if (!near_port && ground_cooldown_ <= 0.0) {
                s_.damage = std::min(10.0, s_.damage + 1.0);
                ground_cooldown_ = 1.5;
                assets_.play_sfx("BANG");
                show_toast("Aground! Hull damaged!", 2.5);
                if (s_.damage >= 10.0) {
                    trigger_game_over("Your ship struck the rocks and broke apart!");
                    return;
                }
            }
        }
        day_accum_ += dt;
        if (day_accum_ >= 4.0) {
            day_accum_ -= 4.0;
            advance_days(1);
        }
    }

    // Check minimum crew
    if (s_.fit_crew < SHIP_CLASSES[s_.ship_class].min_crew / 2) {
        trigger_game_over("You no longer have enough crewmen to work your ship!");
        return;
    }

    // Check port docking proximity
    if (dock_cooldown_ <= 0.0) {
        for (int i = 0; i < static_cast<int>(cities_.size()); ++i) {
            const auto& c = cities_[i];
            if (c.sector_x != current_sector_x() || c.sector_y != current_sector_y()) continue;
            double cx = c.sector_x * VIRTUAL_W + c.dock_px;
            double cy = c.sector_y * VIRTUAL_H + c.dock_py;
            if (std::hypot(s_.world_x - cx, s_.world_y - cy) < 16.0) {
                stop_ship();
                pending_dock_city_ = i;
                dock_cooldown_ = 3.5;
                dialog_ = {};
                dialog_.kind = DialogKind::DockConfirm;
                dialog_.title = c.name;
                dialog_.lines = {
                    std::format("Approaching {}.", c.name),
                    "Would you like to berth, sir?"
                };
                return;
            }
        }
    }

    // Check sunken sword salvage proximity
    for (int i = 0; i < NUM_SWORDS; ++i) {
        if (s_.sword_found[i] || s_.sword_returned[i]) continue;
        auto [sx, sy] = lat_lon_to_world(SWORDS[i].lat, SWORDS[i].lon);
        if (std::hypot(s_.world_x - sx, s_.world_y - sy) < 38.0) {
            stop_ship();
            if (!SHIP_CLASSES[s_.ship_class].can_salvage) {
                if (event_cooldown_ <= 0.0) {
                    event_cooldown_ = 15.0;
                    show_info("Wreckage Spotted!", {
                        std::format("The sunken wreck of {} lies below!", SWORDS[i].ship_name),
                        "You need a Salvage Vessel to lift the sword."
                    });
                }
            } else if (s_.carrying_sword >= 0) {
                if (event_cooldown_ <= 0.0) {
                    event_cooldown_ = 15.0;
                    show_info("Hold Full!", {
                        "You are already carrying a cursed sword.",
                        "Return it to Azriel's Tower first!"
                    });
                }
            } else if (free_hold() < 400) {
                salvage_.sword_idx = i;
                screen_ = ScreenState::DitchCargo;
                return;
            } else {
                start_salvage(i);
                return;
            }
        }
    }

    // Check Breath of Azriel storm collision
    if (std::hypot(s_.world_x - s_.storm_x, s_.world_y - s_.storm_y) < 36.0 && event_cooldown_ <= 0.0) {
        event_cooldown_ = 10.0;
        s_.damage = std::min(10.0, s_.damage + 1.5);
        int inj = std::min(s_.fit_crew, 3);
        s_.fit_crew -= inj;
        s_.injured_crew += inj;
        assets_.play_sfx("BANG");
        show_info("The Breath of Azriel!", {
            "A ferocious storm batters your ship!",
            std::format("Hull damage now {:.0f}/10. {} crew injured.", s_.damage, inj)
        });
        if (s_.damage >= 10.0) {
            trigger_game_over("The Breath of Azriel dragged your vessel to the deep!");
        }
        return;
    }

    // Random sea encounters on open ocean
    bool open_sea = tile_at(current_sector_x(), current_sector_y()).empty();
    if (moving && open_sea && event_cooldown_ <= 0.0) {
        std::uniform_real_distribution<double> roll(0.0, 1.0);
        if (roll(rng_) < dt * 0.045) {
            event_cooldown_ = 18.0;
            int kind = std::uniform_int_distribution<int>(0, 9)(rng_);
            if (kind <= 6) {
                start_pirate_battle();
            } else if (kind == 7) {
                int inj = std::min(s_.fit_crew, std::uniform_int_distribution<int>(1, 4)(rng_));
                s_.fit_crew -= inj;
                s_.injured_crew += inj;
                show_info("Plague Strikes!", {
                    std::format("{} crewmen fall ill aboard ship!", inj),
                    s_.has_surgeon ? "Your surgeon tends to them." : "Without a surgeon, they may perish."
                });
            } else {
                int killed = std::min(s_.fit_crew, std::uniform_int_distribution<int>(1, 2)(rng_));
                int inj = std::min(std::max(0, s_.fit_crew - killed), 2);
                s_.fit_crew -= (killed + inj);
                s_.injured_crew += inj;
                show_info("The Madness!", {
                    "A crewman succumbed to Azriel's madness!",
                    std::format("He killed {} and injured {} before being restrained.", killed, inj)
                });
            }
        }
    }
}

void Game::enter_harbour(int city_idx) {
    s_.current_city = city_idx;
    if (cities_[city_idx].is_azriel_tower) {
        enter_azriel_tower();
        return;
    }
    mayor_paid_ = false;
    mayor_query_.clear();
    mayor_selected_city_ = city_idx;
    record_city_market(city_idx);
    screen_ = ScreenState::Harbour;
    assets_.play_sfx("BIRDSONG");

    // Check guild cargo delivery
    if (s_.mission && s_.mission->dest_city == city_idx) {
        int rew = s_.mission->reward_gold;
        std::string cname = s_.mission->cargo_name;
        s_.mission.reset();
        add_bank_silver(rew * SILVER_PER_GOLD);
        assets_.play_sfx("MONEY");
        show_info("Guild Delivery Complete!", {
            std::format("{} unloaded at {}.", cname, cities_[city_idx].name),
            std::format("{} gold paid into your bank account!", rew)
        });
    }
}

void Game::enter_azriel_tower() {
    screen_ = ScreenState::AzrielTower;
    tower_lines_.clear();
    tower_phase_ = 0;
    assets_.play_sfx("GONG");

    if (s_.carrying_sword >= 0) {
        int idx = s_.carrying_sword;
        s_.carrying_sword = -1;
        s_.sword_returned[idx] = true;
        add_bank_silver(50 * SILVER_PER_GOLD);
        // Fill hold with food
        int add = free_hold();
        s_.cargo[0] += add;
        int returned_count = 0;
        for (bool b : s_.sword_returned) if (b) returned_count++;
        s_.clues_unlocked = std::min(NUM_SWORDS, returned_count + 1);

        if (returned_count >= NUM_SWORDS) {
            tower_phase_ = 2;
            tower_lines_ = {
                std::format("{} returned!", SWORDS[idx].name),
                "Your Quest is now complete.",
                "Lord Azriel is satisfied.",
                "Behold! Azriel smiles!",
                "The curse is now lifted!"
            };
        } else {
            tower_phase_ = 1;
            tower_lines_ = {
                std::format("{} returned!", SWORDS[idx].name),
                "Thank you, captain.",
                "50 gold credited to your bank",
                std::format("and {} tons of food loaded.", add),
                std::format("Swords restored: {}/7.", returned_count),
                "Clue for next wreck:",
                SWORDS[std::min(returned_count, NUM_SWORDS - 1)].clue
            };
        }
    } else {
        int returned_count = 0;
        for (bool b : s_.sword_returned) if (b) returned_count++;
        int next_clue = std::min(returned_count, NUM_SWORDS - 1);
        tower_lines_ = {
            "Azriel's servants await you.",
            "The madness will continue",
            "until all 7 swords are returned.",
            std::format("Swords restored: {}/7.", returned_count),
            "Known sighting:",
            SWORDS[next_clue].clue
        };
    }
}

void Game::begin_leave_harbour() {
    leaving_harbour_flow_ = true;
    leave_step_ = 0;
    dialog_ = {};
    if (!s_.has_surgeon) {
        int fee = surgeon_fee_silver();
        if (total_silver_hand() >= fee) {
            dialog_.kind = DialogKind::HireSurgeon;
            dialog_.title = "Ship's Surgeon";
            dialog_.lines = {
                "Would you like to hire a ship's",
                "surgeon for this voyage?",
                std::format("Fee = {} silver pieces.", fee)
            };
            return;
        }
    }
    leave_step_ = 1;
    int efee = eye_fee_silver();
    if (total_silver_hand() >= efee) {
        dialog_.kind = DialogKind::RechargeEye;
        dialog_.title = "The Alchemist";
        dialog_.lines = {
            "Would you like to recharge",
            "the Eye of Azriel to today's date?",
            std::format("Fee = {} silver pieces.", efee)
        };
        return;
    }
    leaving_harbour_flow_ = false;
    dock_cooldown_ = 4.0;
    screen_ = ScreenState::Sailing;
}

void Game::start_pirate_battle() {
    stop_ship();
    battle_ = BattleState{};
    battle_.start_player_dmg = s_.damage;
    int scale = std::max(1, s_.ship_class);
    battle_.enemy_guns = std::uniform_int_distribution<int>(6 + scale * 3, 12 + scale * 8)(rng_);
    battle_.enemy_ammo = battle_.enemy_guns * 8;
    battle_.enemy_crew = battle_.enemy_guns * 5;
    battle_.distance_yards = 1800.0;
    battle_.reload_timer = 0.8;
    battle_.enemy_fire_timer = 2.8;
    battle_.status_text = "She's opening her gun ports!";

    if (s_.ammo <= 0 || total_guns() <= 0 || s_.damage >= 9.0) {
        dialog_ = {};
        dialog_.kind = DialogKind::SurrenderConfirm;
        dialog_.title = "Pirate Ship!";
        dialog_.lines = {
            s_.ammo <= 0 ? "The magazine's empty!" : "You cannot fight!",
            "You must strike your colours",
            "and surrender to the pirates!"
        };
        dialog_.yes_label = "Click / Space to surrender";
        dialog_.no_label.clear();
        return;
    }

    screen_ = ScreenState::SeaBattle;
    assets_.play_sfx("CANNONS");
}

void Game::update_battle(double dt) {
    battle_.anim_timer += dt;
    if (battle_.finished) return;

    battle_.distance_yards = std::max(250.0, battle_.distance_yards - 55.0 * dt);

    if (battle_.reload_timer > 0) {
        battle_.reload_timer = std::max(0.0, battle_.reload_timer - dt);
        if (battle_.reload_timer > 1.0) battle_.status_text = "Sponging out!";
        else if (battle_.reload_timer > 0.0) battle_.status_text = "Loading!";
        else battle_.status_text = "Left mouse key to fire!";
    }

    if (battle_.player_proj_t >= 0.0) {
        battle_.player_proj_t += dt * 1.8;
        if (battle_.player_proj_t >= 1.0) {
            battle_.player_proj_t = -1.0;
            if (battle_.enemy_hit_flash) {
                battle_.enemy_hit_flash = false;
                if (battle_.enemy_damage >= 10.0) {
                    battle_.finished = true;
                    // Generate loot
                    for (int i = 0; i < NUM_COMMODITIES; ++i) {
                        battle_.loot[i] = std::uniform_int_distribution<int>(0, 12)(rng_);
                    }
                    battle_.prize_gold = std::uniform_int_distribution<int>(10, 25 + battle_.enemy_guns)(rng_);
                    // Load loot that fits
                    for (int i = 0; i < NUM_COMMODITIES; ++i) {
                        int take = std::min(battle_.loot[i], free_hold());
                        s_.cargo[i] += take;
                        battle_.loot[i] = take;
                    }
                    int taken_gold = std::uniform_int_distribution<int>(2, 10)(rng_);
                    add_hand_silver(taken_gold * SILVER_PER_GOLD);
                    dialog_ = {};
                    dialog_.kind = DialogKind::PrizeCrewConfirm;
                    dialog_.title = "VICTORY!";
                    dialog_.lines = {
                        "The enemy captain strikes his colours!",
                        std::format("Plundered {} gold + cargo.", taken_gold),
                        std::format("Prize ship value: {} gold.", battle_.prize_gold),
                        "Dispatch 1 officer & 6 crew as prize crew?"
                    };
                    return;
                }
            }
        }
    }

    battle_.enemy_fire_timer -= dt;
    if (battle_.enemy_fire_timer <= 0.0 && battle_.enemy_ammo > 0) {
        battle_.enemy_fire_timer = std::uniform_real_distribution<double>(2.4, 4.0)(rng_);
        int shots = std::min(battle_.enemy_ammo, std::max(1, battle_.enemy_guns / 3));
        battle_.enemy_ammo -= shots;
        battle_.enemy_proj_t = 0.0;
        battle_.status_text = "Enemy fire! Hold fast!";
        assets_.play_sfx("CANNONS2");

        double dmg = shots * std::uniform_real_distribution<double>(0.12, 0.35)(rng_);
        s_.damage = std::min(10.0, s_.damage + dmg);
        if (std::uniform_int_distribution<int>(0, 2)(rng_) == 0 && s_.fit_crew > 0) {
            int lost = std::min(s_.fit_crew, std::uniform_int_distribution<int>(1, 2)(rng_));
            s_.fit_crew -= lost;
            s_.injured_crew += lost;
            battle_.crew_lost += lost;
        }
        if (std::uniform_int_distribution<int>(0, 5)(rng_) == 0) {
            for (int g = 0; g < NUM_GUN_TYPES; ++g) {
                if (s_.guns[g] > 0) {
                    s_.guns[g]--;
                    battle_.guns_lost[g]++;
                    break;
                }
            }
        }
    }

    if (battle_.enemy_proj_t >= 0.0) {
        battle_.enemy_proj_t += dt * 1.8;
        if (battle_.enemy_proj_t >= 1.0) {
            battle_.enemy_proj_t = -1.0;
            if (s_.damage >= 10.0) {
                battle_.finished = true;
                trigger_game_over("Your ship was sunk in battle with pirates!");
                return;
            }
            if (s_.ammo <= 0) {
                battle_.finished = true;
                dialog_ = {};
                dialog_.kind = DialogKind::SurrenderConfirm;
                dialog_.title = "Out of Ammunition!";
                dialog_.lines = {
                    "Without ammunition you are helpless.",
                    "The pirates board and plunder your ship!"
                };
                dialog_.yes_label = "Click / Space to continue";
                dialog_.no_label.clear();
            }
        }
    }
}

void Game::handle_battle_click(int button) {
    if (battle_.finished || button != 1) return;
    if (battle_.reload_timer > 0.0 || s_.ammo <= 0) return;

    int gun_crews = s_.fit_crew / 5;
    int fired = 0;
    double power = 0.0;
    for (int g = NUM_GUN_TYPES - 1; g >= 0 && gun_crews > 0; --g) {
        int can_use = std::min({s_.guns[g], gun_crews, s_.ammo});
        if (can_use > 0 && battle_.distance_yards <= GUN_SPECS[g].max_range_yards) {
            fired += can_use;
            gun_crews -= can_use;
            s_.ammo -= can_use;
            power += can_use * GUN_SPECS[g].hit_power;
        }
    }
    if (fired == 0) {
        battle_.status_text = "Enemy out of range!";
        return;
    }
    battle_.rounds_fired += fired;
    double acc = 0.5 + (s_.gun_efficiency / 200.0);
    double dmg = (power / 55.0) * acc * std::uniform_real_distribution<double>(0.6, 1.3)(rng_);
    battle_.enemy_damage = std::min(10.0, battle_.enemy_damage + dmg);
    battle_.enemy_hit_flash = true;
    battle_.player_proj_t = 0.0;
    battle_.reload_timer = std::max(1.0, 3.2 - (s_.gun_efficiency / 50.0));
    battle_.status_text = "Sponging out!";
    assets_.play_sfx("CANNONS");
}

void Game::start_salvage(int sword_idx) {
    salvage_ = SalvageState{};
    salvage_.sword_idx = sword_idx;
    salvage_.hook_y = 58.0;
    salvage_.sword_y = 172.0;
    salvage_.phase = 0;
    screen_ = ScreenState::Salvage;
    assets_.play_sfx("SAWING");
}

void Game::update_salvage(double dt) {
    salvage_.timer += dt;
    if (salvage_.phase == 0) {
        salvage_.hook_y += 38.0 * dt;
        if (salvage_.hook_y >= salvage_.sword_y - 4.0) {
            salvage_.hook_y = salvage_.sword_y - 4.0;
            salvage_.sword_attached = true;
            salvage_.phase = 1;
            assets_.play_sfx("SQUAWK");
        }
    } else if (salvage_.phase == 1) {
        salvage_.hook_y -= 28.0 * dt;
        salvage_.sword_y = salvage_.hook_y + 4.0;
        if (salvage_.hook_y <= 58.0) {
            salvage_.phase = 2;
            int idx = salvage_.sword_idx;
            s_.sword_found[idx] = true;
            s_.carrying_sword = idx;
            assets_.play_sfx("GONG");
            show_info("Artifact Recovered!", {
                std::format("We're bringing the {} aboard!", SWORDS[idx].name),
                "Deliver it safely to Azriel's Tower (10 N : 56 W)!"
            });
            screen_ = ScreenState::Sailing;
            event_cooldown_ = 10.0;
        }
    }
}

void Game::update_dice(double dt) {
    if (!dice_.rolling) return;
    dice_.roll_timer -= dt;
    if (dice_.roll_timer <= 0.0) {
        dice_.rolling = false;
        dice_.die1 = std::uniform_int_distribution<int>(1, 6)(rng_);
        dice_.die2 = std::uniform_int_distribution<int>(1, 6)(rng_);
        int sum = dice_.die1 + dice_.die2;
        if (sum >= DICE_MIN_TOTAL[dice_.bet_type]) {
            int win = dice_.stake_silver * (DICE_PAYOUT_MULT[dice_.bet_type] + 1);
            add_hand_silver(win);
            dice_.result_text = std::format("Rolled {} — You win {}s!", sum, win);
            assets_.play_sfx("MONEY");
        } else {
            dice_.result_text = std::format("Rolled {} — You lose!", sum);
        }
    }
}

void Game::invoke_eye() {
    if (!eye_.valid) return;
    s_ = eye_;
    stop_ship();
    dialog_ = {};
    screen_ = ScreenState::Sailing;
    dock_cooldown_ = 3.0;
    event_cooldown_ = 10.0;
    assets_.play_sfx("GONG");
    show_toast("The Eye of Azriel rewinds time to " + format_date(s_.day, s_.month, s_.year), 4.0);
}

void Game::trigger_game_over(const std::string& reason) {
    stop_ship();
    dialog_ = {};
    game_over_reason_ = reason;
    screen_ = ScreenState::GameOver;
}

bool Game::slot_exists(int slot) const {
    return std::filesystem::exists(save_dir_ / std::format("slot{}.dat", slot));
}

std::string Game::slot_summary(int slot) const {
    auto p = save_dir_ / std::format("slot{}.dat", slot);
    std::ifstream in(p);
    if (!in) return "(Empty)";
    std::string line;
    std::getline(in, line);
    return line.empty() ? "Saved Game" : line;
}

bool Game::save_to_slot(int slot) {
    auto p = save_dir_ / std::format("slot{}.dat", slot);
    std::ofstream out(p);
    if (!out) return false;
    out << format_date(s_.day, s_.month, s_.year) << " - " << cities_[s_.current_city].name << "\n";
    out << s_.day << ' ' << s_.month << ' ' << s_.year << '\n';
    out << s_.world_x << ' ' << s_.world_y << '\n';
    out << s_.ship_class << ' ' << s_.damage << ' ' << s_.fit_crew << ' ' << s_.injured_crew << ' '
        << s_.officers << ' ' << int(s_.has_surgeon) << ' ' << s_.gun_efficiency << ' ' << s_.ammo << '\n';
    for (int g : s_.guns) out << g << ' ';
    out << '\n';
    for (int c : s_.cargo) out << c << ' ';
    out << '\n';
    out << s_.gold << ' ' << s_.silver << ' ' << s_.bank_gold << ' ' << s_.bank_silver << ' '
        << s_.interest_rate << ' ' << s_.failed_missions << ' ' << int(s_.bank_robbed) << '\n';
    out << s_.carrying_sword << ' ' << s_.clues_unlocked << ' ' << s_.current_city << '\n';
    for (bool b : s_.sword_found) out << int(b) << ' ';
    out << '\n';
    for (bool b : s_.sword_returned) out << int(b) << ' ';
    out << '\n';
    out << s_.storm_x << ' ' << s_.storm_y << ' ' << s_.storm_vx << ' ' << s_.storm_vy << '\n';
    out << int(s_.mission.has_value()) << '\n';
    if (s_.mission) {
        out << s_.mission->dest_city << ' ' << s_.mission->reward_gold << ' '
            << s_.mission->weight_tons << ' ' << s_.mission->portrait_idx << '\n';
        out << s_.mission->cargo_name << '\n';
    }
    // Ledger & pinned trade route (v2)
    out << s_.known_markets.size() << '\n';
    for (const auto& km : s_.known_markets) {
        out << int(km.known) << ' ' << km.day << ' ' << km.month << ' ' << km.year;
        for (int pr : km.prices) out << ' ' << pr;
        out << '\n';
    }
    out << int(s_.pinned_route.has_value()) << '\n';
    if (s_.pinned_route) {
        const auto& pr = *s_.pinned_route;
        out << pr.buy_city << ' ' << pr.sell_city << ' ' << pr.commodity << ' '
            << pr.buy_price << ' ' << pr.sell_price << ' ' << pr.profit << ' '
            << pr.dist_deg << ' ' << pr.age_days << '\n';
    }
    return true;
}

bool Game::load_from_slot(int slot) {
    auto p = save_dir_ / std::format("slot{}.dat", slot);
    std::ifstream in(p);
    if (!in) return false;
    SaveSnapshot ns;
    ns.valid = true;
    ns.markets = s_.markets.empty() ? std::vector<CityMarket>(cities_.size()) : s_.markets;
    if (s_.markets.empty()) {
        for (auto& m : ns.markets) {
            for (int i = 0; i < NUM_COMMODITIES; ++i) m.prices[i] = COMMODITY_BASE_PRICE[i];
        }
    }
    std::string header;
    std::getline(in, header);
    int surg = 0, rob = 0, has_m = 0;
    in >> ns.day >> ns.month >> ns.year;
    in >> ns.world_x >> ns.world_y;
    in >> ns.ship_class >> ns.damage >> ns.fit_crew >> ns.injured_crew
       >> ns.officers >> surg >> ns.gun_efficiency >> ns.ammo;
    ns.has_surgeon = surg != 0;
    for (int& g : ns.guns) in >> g;
    for (int& c : ns.cargo) in >> c;
    in >> ns.gold >> ns.silver >> ns.bank_gold >> ns.bank_silver
       >> ns.interest_rate >> ns.failed_missions >> rob;
    ns.bank_robbed = rob != 0;
    in >> ns.carrying_sword >> ns.clues_unlocked >> ns.current_city;
    for (bool& b : ns.sword_found) { int v = 0; in >> v; b = v != 0; }
    for (bool& b : ns.sword_returned) { int v = 0; in >> v; b = v != 0; }
    in >> ns.storm_x >> ns.storm_y >> ns.storm_vx >> ns.storm_vy;
    in >> has_m;
    if (has_m) {
        GuildMission gm;
        in >> gm.dest_city >> gm.reward_gold >> gm.weight_tons >> gm.portrait_idx;
        std::getline(in, header); // consume newline
        std::getline(in, gm.cargo_name);
        ns.mission = std::move(gm);
    }
    if (!in) return false;
    // Optional v2 ledger data (backwards-compatible with older saves)
    size_t km_count = 0;
    if (in >> km_count && km_count == cities_.size()) {
        ns.known_markets.resize(km_count);
        for (size_t i = 0; i < km_count; ++i) {
            int kn = 0;
            in >> kn >> ns.known_markets[i].day >> ns.known_markets[i].month >> ns.known_markets[i].year;
            ns.known_markets[i].known = (kn != 0);
            for (int& pr : ns.known_markets[i].prices) in >> pr;
        }
        int has_pin = 0;
        if (in >> has_pin && has_pin) {
            TradeRoute pr;
            if (in >> pr.buy_city >> pr.sell_city >> pr.commodity >> pr.buy_price
                   >> pr.sell_price >> pr.profit >> pr.dist_deg >> pr.age_days) {
                ns.pinned_route = pr;
            }
        }
    } else {
        ns.known_markets.assign(cities_.size(), KnownMarket{});
    }
    s_ = ns;
    eye_ = ns;
    stop_ship();
    return true;
}

void Game::handle_dialog_choice(bool yes) {
    auto d = dialog_;
    dialog_ = {};
    switch (d.kind) {
        case DialogKind::Info:
            if (screen_ == ScreenState::PressGang) screen_ = ScreenState::Harbour;
            break;
        case DialogKind::DockConfirm:
            if (yes) {
                if (docking_enabled_ && !cities_[pending_dock_city_].is_azriel_tower) {
                    docking_t_ = 0.0;
                    screen_ = ScreenState::Docking;
                    assets_.play_sfx("BIRDSONG");
                } else {
                    enter_harbour(pending_dock_city_);
                }
            } else {
                dock_cooldown_ = 4.0;
                show_toast("Godspeed, sir!");
            }
            break;
        case DialogKind::HireSurgeon:
            if (yes && spend_hand_silver(surgeon_fee_silver())) {
                s_.has_surgeon = true;
                show_toast("Surgeon hired!");
            }
            leave_step_ = 1;
            if (total_silver_hand() >= eye_fee_silver()) {
                dialog_.kind = DialogKind::RechargeEye;
                dialog_.title = "The Alchemist";
                dialog_.lines = {
                    "Would you like to recharge",
                    "the Eye of Azriel to today's date?",
                    std::format("Fee = {} silver pieces.", eye_fee_silver())
                };
            } else {
                leaving_harbour_flow_ = false;
                dock_cooldown_ = 4.0;
                screen_ = ScreenState::Sailing;
            }
            break;
        case DialogKind::RechargeEye:
            if (yes && spend_hand_silver(eye_fee_silver())) {
                eye_ = s_;
                assets_.play_sfx("GONG");
                show_toast("Eye of Azriel recharged!");
            }
            leaving_harbour_flow_ = false;
            dock_cooldown_ = 4.0;
            screen_ = ScreenState::Sailing;
            break;
        case DialogKind::ShipyardMenu:
            if (yes) {
                selected_ship_ = s_.ship_class;
                screen_ = ScreenState::Shipyard;
            } else {
                screen_ = ScreenState::ShipRepairs;
            }
            break;
        case DialogKind::ShipBuyConfirm:
            if (yes) {
                int cls = d.param;
                int diff_gold = ship_price_gold(cls) - ship_trade_value_gold();
                if (diff_gold > 0) {
                    if (!spend_hand_silver(diff_gold * SILVER_PER_GOLD)) {
                        show_info("Insufficient Funds", {"This vessel is beyond your pocket!"});
                        return;
                    }
                } else if (diff_gold < 0) {
                    add_hand_silver((-diff_gold) * SILVER_PER_GOLD);
                }
                s_.ship_class = cls;
                s_.damage = 0.0;
                s_.guns = {1, 1, 1, 1, 1, 1};
                s_.ammo = std::min(s_.ammo, SHIP_CLASSES[cls].mag_capacity);
                assets_.play_sfx("SAWING");
                show_info("New Ship!", {
                    std::format("You are now captain of a {}!", SHIP_CLASSES[cls].name),
                    "Fitted with one of each standard gun."
                });
                screen_ = ScreenState::Harbour;
            }
            break;
        case DialogKind::SurrenderConfirm:
            if (s_.carrying_sword >= 0) {
                trigger_game_over("Pirates found the cursed sword and cast you adrift!");
            } else {
                s_.gold = 0;
                s_.silver = 0;
                s_.cargo.fill(0);
                s_.cargo[0] = 20;
                if (s_.mission) {
                    s_.mission.reset();
                    s_.failed_missions++;
                }
                screen_ = ScreenState::Sailing;
                event_cooldown_ = 15.0;
                show_toast("Pirates plundered your cargo and gold!", 4.0);
            }
            break;
        case DialogKind::PrizeCrewConfirm:
            if (yes) {
                if (s_.officers >= 2 && s_.fit_crew >= 10) {
                    s_.officers -= 1;
                    s_.fit_crew -= 6;
                    add_bank_silver(battle_.prize_gold * SILVER_PER_GOLD);
                    show_toast(std::format("{} gold credited to your bank!", battle_.prize_gold), 3.0);
                } else {
                    show_toast("Not enough officers or crew for a prize crew!", 3.0);
                }
            }
            screen_ = ScreenState::BattleReport;
            break;
        case DialogKind::QuitConfirm:
            if (yes) {
                quit_requested_ = true;
                if (quit_cb_) quit_cb_();
            }
            break;
        default:
            break;
    }
}

void Game::on_mouse_click(double vx, double vy, int button) {
    if (dialog_.active()) {
        if (dialog_.kind == DialogKind::Info || dialog_.kind == DialogKind::SurrenderConfirm) {
            handle_dialog_choice(true);
        } else {
            // Left click or clicking left half = Yes, right click = No
            handle_dialog_choice(button == 1);
        }
        return;
    }

    if (show_ledger_) {
        handle_ledger_click(vx, vy, button);
        return;
    }

    switch (screen_) {
        case ScreenState::Title:
            if (vy >= 132 && vy <= 152 && vx >= 95 && vx <= 225) {
                new_game();
            } else if (vy >= 156 && vy <= 174 && vx >= 95 && vx <= 225) {
                from_title_gate_ = true;
                save_load_mode_ = 0;
                screen_ = ScreenState::GateHouse;
            } else if (vy >= 178 && vy <= 195 && vx >= 95 && vx <= 225) {
                quit_requested_ = true;
                if (quit_cb_) quit_cb_();
            } else if (button == 1 && vy < 130) {
                new_game();
            }
            break;
        case ScreenState::Sailing:
            handle_sailing_click(vx, vy, button);
            break;
        case ScreenState::StatusReport:
            if (status_page_ == 0) status_page_ = 1;
            else screen_ = ScreenState::Sailing;
            break;
        case ScreenState::Docking:
            enter_harbour(pending_dock_city_);
            break;
        case ScreenState::Harbour:
            handle_harbour_click(vx, vy, button);
            break;
        case ScreenState::PressGang:
            screen_ = ScreenState::Harbour;
            break;
        case ScreenState::GunTraining:
            if (button == 1 && vy >= 120) {
                if (s_.gun_efficiency >= 100) {
                    show_toast("Gun crews already at 100% efficiency!");
                    screen_ = ScreenState::Harbour;
                } else if (spend_hand_silver(SILVER_PER_GOLD)) {
                    advance_days(1);
                    s_.gun_efficiency = std::min(100, s_.gun_efficiency + 10);
                    assets_.play_sfx("CANNONS");
                    show_toast(std::format("Efficiency now {}%!", s_.gun_efficiency));
                } else {
                    show_toast("You have no gold with you!");
                }
            } else if (button == 3 || vy < 120) {
                screen_ = ScreenState::Harbour;
            }
            break;
        case ScreenState::Shipyard:
            handle_shipyard_click(vx, vy, button);
            break;
        case ScreenState::ShipRepairs:
            handle_repairs_click(vx, vy, button);
            break;
        case ScreenState::City:
            handle_city_click(vx, vy, button);
            break;
        case ScreenState::TradingPost:
            handle_trade_click(vx, vy, button);
            break;
        case ScreenState::Armoury:
            handle_arms_click(vx, vy, button);
            break;
        case ScreenState::Bank:
            handle_bank_click(vx, vy, button);
            break;
        case ScreenState::Inn:
            if (button == 1 && vy < 165) {
                gossip_text_ = INN_GOSSIP[std::uniform_int_distribution<size_t>(0, INN_GOSSIP.size() - 1)(rng_)];
                screen_ = ScreenState::InnGossip;
            } else if (button == 3 && vy < 165) {
                dice_.result_text.clear();
                screen_ = ScreenState::InnDice;
            } else if (vy >= 165) {
                screen_ = ScreenState::City;
            }
            break;
        case ScreenState::InnGossip:
            if (button == 1) {
                gossip_text_ = INN_GOSSIP[std::uniform_int_distribution<size_t>(0, INN_GOSSIP.size() - 1)(rng_)];
            } else {
                screen_ = ScreenState::Inn;
            }
            break;
        case ScreenState::InnDice:
            handle_dice_click(vx, vy, button);
            break;
        case ScreenState::Mayor:
            handle_mayor_click(vx, vy, button);
            break;
        case ScreenState::Guild:
            handle_guild_click(vx, vy, button);
            break;
        case ScreenState::GateHouse:
            handle_gate_click(vx, vy, button);
            break;
        case ScreenState::AzrielTower:
            handle_tower_click();
            break;
        case ScreenState::SeaBattle:
            handle_battle_click(button);
            break;
        case ScreenState::BattleReport:
            screen_ = ScreenState::Sailing;
            event_cooldown_ = 15.0;
            break;
        case ScreenState::DitchCargo:
            handle_ditch_click(vx, vy, button);
            break;
        case ScreenState::GameOver:
            if (vx < 107) new_game();
            else if (vx < 213) invoke_eye();
            else { quit_requested_ = true; if (quit_cb_) quit_cb_(); }
            break;
        case ScreenState::Victory:
            screen_ = ScreenState::Title;
            break;
        default:
            break;
    }
}

void Game::handle_sailing_click(double vx, double vy, int button) {
    if (show_chart_) {
        show_chart_ = false;
        return;
    }
    if (button == 3) {
        stop_ship();
        status_page_ = 0;
        screen_ = ScreenState::StatusReport;
        return;
    }
    // Check bottom HUD buttons
    if (vy >= 184) {
        if (vx >= 220 && vx < 252) { show_chart_ = !show_chart_; show_ledger_ = false; return; }
        if (vx >= 252 && vx < 286) { show_ledger_ = !show_ledger_; show_chart_ = false; ledger_scroll_ = 0; return; }
        if (vx >= 286) { stop_ship(); status_page_ = 0; screen_ = ScreenState::StatusReport; return; }
        return;
    }
    double px = std::fmod(s_.world_x, VIRTUAL_W);
    double py = std::fmod(s_.world_y, VIRTUAL_H);
    double dx = vx - px;
    double dy = vy - py;
    if (std::hypot(dx, dy) < 10.0) {
        stop_ship();
        return;
    }
    double ang = std::atan2(dy, dx); // -pi..pi, 0=E, pi/2=S
    int oct = int(std::round(ang / (M_PI / 4.0)));
    // Map octant to ship_dir_: 0=N,1=S,2=W,3=E,4=NW,5=NE,6=SW,7=SE
    switch (oct) {
        case -2: set_ship_heading_from_dir(0); break;
        case  2: set_ship_heading_from_dir(1); break;
        case  4: case -4: set_ship_heading_from_dir(2); break;
        case  0: set_ship_heading_from_dir(3); break;
        case -3: set_ship_heading_from_dir(4); break;
        case -1: set_ship_heading_from_dir(5); break;
        case  3: set_ship_heading_from_dir(6); break;
        case  1: set_ship_heading_from_dir(7); break;
    }
}

void Game::handle_harbour_click(double vx, double vy, int /*button*/) {
    if (vy < 142) return;
    bool left = (vx < 160);
    bool top = (vy < 171);
    if (left && top) {
        begin_leave_harbour();
    } else if (!left && top) {
        dialog_ = {};
        dialog_.kind = DialogKind::ShipyardMenu;
        dialog_.title = "Shipyard";
        dialog_.lines = {"Welcome to the Shipyard."};
        dialog_.yes_label = "Left / Y : Buy / Sell Ship";
        dialog_.no_label = "Right / N : Repairs";
    } else if (left && !top) {
        screen_ = ScreenState::City;
    } else {
        if (cities_[s_.current_city].has_gun_training) {
            screen_ = ScreenState::GunTraining;
        } else {
            screen_ = ScreenState::PressGang;
            advance_days(1);
            int max_add = std::max(0, SHIP_CLASSES[s_.ship_class].rec_crew * 2 - s_.fit_crew);
            int got = std::min(max_add, std::uniform_int_distribution<int>(0, 10)(rng_));
            s_.fit_crew += got;
            std::vector<std::string> lines;
            if (got > 0) {
                lines.push_back("Your press gang enters the city.");
                lines.push_back(std::format("They recruit {} men!", got));
                lines.push_back(std::format("You now have {} fit crewmen.", s_.fit_crew));
                assets_.play_sfx("CROWD");
            } else {
                lines.push_back("Your press gang enters the city.");
                lines.push_back("They fail to find any volunteers.");
                assets_.play_sfx("DOGBARK");
            }
            if (s_.officers < 3 && s_.fit_crew >= 10) {
                int prom = std::min(3 - s_.officers, 1);
                s_.officers += prom;
                s_.fit_crew -= prom;
                lines.push_back(std::format("Promoted {} crewman to officer.", prom));
            }
            show_info("Press Gang", std::move(lines));
        }
    }
}

void Game::handle_city_click(double vx, double vy, int /*button*/) {
    if (vy <= 18 && vx >= 254) {
        show_ledger_ = true;
        ledger_scroll_ = 0;
        return;
    }
    // Matches CITY1/CITY2/CITY3.PAC layout (320x200)
    if (vy >= 52 && vy <= 92 && vx >= 220 && vx <= 315) {
        screen_ = ScreenState::Harbour;
    } else if (vy >= 60 && vy <= 98 && vx >= 135 && vx <= 215) {
        screen_ = ScreenState::TradingPost;
    } else if (vy >= 68 && vy <= 102 && vx >= 58 && vx <= 128) {
        // Guild hall
        if (guild_last_day_ != s_.day) {
            guild_last_day_ = s_.day;
            if (!s_.mission && total_guns() >= 30 && free_hold() >= 20 && s_.failed_missions < 3) {
                int dest = s_.current_city;
                while (dest == s_.current_city || cities_[dest].is_azriel_tower) {
                    dest = std::uniform_int_distribution<int>(0, int(cities_.size()) - 1)(rng_);
                }
                double dist = std::hypot(cities_[dest].lat - cities_[s_.current_city].lat,
                                         cities_[dest].lon - cities_[s_.current_city].lon);
                GuildMission gm;
                gm.cargo_name = GUILD_CARGOES[std::uniform_int_distribution<size_t>(0, GUILD_CARGOES.size() - 1)(rng_)];
                gm.dest_city = dest;
                gm.reward_gold = std::max(8, int(dist * 0.25) + std::uniform_int_distribution<int>(4, 15)(rng_));
                gm.weight_tons = 20;
                gm.portrait_idx = std::uniform_int_distribution<int>(0, 7)(rng_);
                offered_mission_ = gm;
                guild_empty_today_ = false;
            } else {
                offered_mission_.reset();
                guild_empty_today_ = true;
            }
        }
        screen_ = ScreenState::Guild;
    } else if (vy >= 106 && vy <= 145 && vx >= 18 && vx <= 75) {
        assets_.play_sfx("CROWD");
        screen_ = ScreenState::Inn;
    } else if (vy >= 112 && vy <= 148 && vx >= 245 && vx <= 312) {
        selected_gun_ = 0;
        screen_ = ScreenState::Armoury;
    } else if (vy >= 160 && vy <= 198 && vx >= 12 && vx <= 70) {
        from_title_gate_ = false;
        save_load_mode_ = 0;
        screen_ = ScreenState::GateHouse;
    } else if (vy >= 162 && vy <= 198 && vx >= 125 && vx <= 185) {
        screen_ = ScreenState::Bank;
    } else if (vy >= 162 && vy <= 198 && vx >= 240 && vx <= 315) {
        screen_ = ScreenState::Mayor;
    }
}

void Game::handle_trade_click(double vx, double vy, int button) {
    // LEDGER button in top-left/middle-right area (x=158..252, y=94..110)
    if (vy >= 94 && vy <= 112 && vx >= 158 && vx <= 252) {
        show_ledger_ = true;
        ledger_tab_ = 0;
        ledger_from_here_ = true;
        ledger_scroll_ = 0;
        return;
    }
    // FINISHED bar at bottom (y >= 172)
    if (vy >= 172 && vx >= 70 && vx <= 258) {
        screen_ = ScreenState::City;
        return;
    }
    int qty = (button == 3) ? 10 : 1;
    // Rows for the 8 commodities: y from 28 to 156 (16 px each)
    if (vy >= 28 && vy < 156 && vx >= 16 && vx <= 128) {
        int row = int((vy - 28) / 16);
        int price = s_.markets[s_.current_city].prices[row];
        // Click left column = BUY, price column = SELL (or we draw clear BUY/SELL buttons)
        if (vx < 86) {
            int can = std::min({qty, free_hold(), total_silver_hand() / price});
            if (can > 0 && spend_hand_silver(can * price)) {
                s_.cargo[row] += can;
                assets_.play_sfx("MONEY");
            }
        } else {
            int can = std::min(qty, s_.cargo[row]);
            if (can > 0) {
                s_.cargo[row] -= can;
                add_hand_silver(can * price);
                assets_.play_sfx("MONEY");
            }
        }
    }
    // Also support clicking the + / - buttons on the right
    if (vy >= 28 && vy < 156 && vx >= 256) {
        int row = int((vy - 28) / 16);
        int price = s_.markets[s_.current_city].prices[row];
        if (vx < 288) {
            int can = std::min({qty, free_hold(), total_silver_hand() / price});
            if (can > 0 && spend_hand_silver(can * price)) {
                s_.cargo[row] += can;
                assets_.play_sfx("MONEY");
            }
        } else {
            int can = std::min(qty, s_.cargo[row]);
            if (can > 0) {
                s_.cargo[row] -= can;
                add_hand_silver(can * price);
                assets_.play_sfx("MONEY");
            }
        }
    }
}

void Game::handle_arms_click(double vx, double vy, int button) {
    // Bottom bar: FINISHED (8..132), SELL (136..196), BUY (200..258), Powder+Shot (260..318)
    if (vy >= 166) {
        if (vx < 134) {
            screen_ = ScreenState::City;
        } else if (vx < 198) {
            if (s_.guns[selected_gun_] > 0) {
                s_.guns[selected_gun_]--;
                add_hand_silver(gun_price_silver(selected_gun_) * 7 / 10);
                assets_.play_sfx("MONEY");
            }
        } else if (vx < 260) {
            int price = gun_price_silver(selected_gun_);
            if (total_guns() >= SHIP_CLASSES[s_.ship_class].max_guns) {
                show_toast("Maximum guns reached for this ship!");
            } else if (spend_hand_silver(price)) {
                s_.guns[selected_gun_]++;
                assets_.play_sfx("MONEY");
            } else {
                show_toast("Not enough money!");
            }
        } else {
            int price = ammo_price_silver();
            int packs = (button == 3) ? 5 : 1;
            for (int k = 0; k < packs; ++k) {
                if (s_.ammo >= SHIP_CLASSES[s_.ship_class].mag_capacity) break;
                if (!spend_hand_silver(price)) break;
                s_.ammo = std::min(SHIP_CLASSES[s_.ship_class].mag_capacity, s_.ammo + AMMO_PACK_QTY);
            }
            assets_.play_sfx("MONEY");
        }
        return;
    }
    // 6 gun icons in 2 columns x 3 rows (matching ARMS.PAC)
    int col = (vx < 100) ? 0 : (vx < 195 ? 1 : -1);
    int row = (vy >= 24 && vy < 66) ? 0 : (vy >= 68 && vy < 112 ? 1 : (vy >= 114 && vy < 160 ? 2 : -1));
    if (col >= 0 && row >= 0) {
        // ARMS.PAC order: (0,0)=Saker, (0,1)=9lb DemiCulv, (0,2)=32lb DemiCan, (1,0)=18lb Culv, (1,1)=42lb Can, (1,2)=Carronade
        static constexpr int map[3][2] = {{0, 2}, {1, 4}, {3, 5}};
        selected_gun_ = map[row][col];
    }
}

void Game::handle_bank_click(double vx, double vy, int button) {
    if (vy < 176) return;
    int step = (button == 3) ? 100 : 10; // 1 gold (right) or 10 silver (left)
    if (vx >= 106 && vx < 176) {
        screen_ = ScreenState::City;
    } else if (vx >= 176 && vx < 246) {
        // Deposit
        int amt = std::min(step, total_silver_hand());
        if (amt > 0 && spend_hand_silver(amt)) {
            add_bank_silver(amt);
            assets_.play_sfx("MONEY");
        }
    } else if (vx >= 246) {
        // Withdraw
        int amt = std::min(step, total_silver_bank());
        if (amt > 0) {
            add_bank_silver(-amt);
            add_hand_silver(amt);
            assets_.play_sfx("MONEY");
        }
    }
}

void Game::handle_dice_click(double vx, double vy, int button) {
    if (vy >= 176 && vx >= 244) {
        screen_ = ScreenState::Inn;
        return;
    }
    if (dice_.rolling) return;
    // Left column: bet types y=38..126 (5 rows of ~18px)
    if (vx < 75 && vy >= 38 && vy < 128) {
        dice_.bet_type = int((vy - 38) / 18);
        return;
    }
    // Stake arrows at bottom left y >= 170, vx < 75
    if (vx < 75 && vy >= 165) {
        int step = (button == 3) ? 10 : 1;
        if (vx < 38) dice_.stake_silver = std::max(1, dice_.stake_silver - step);
        else dice_.stake_silver = std::min(100, dice_.stake_silver + step);
        return;
    }
    // Click green felt to roll!
    if (vx >= 76 && vy >= 55 && vy < 176) {
        if (spend_hand_silver(dice_.stake_silver)) {
            dice_.rolling = true;
            dice_.roll_timer = 0.7;
            dice_.result_text = "Rolling...";
        } else {
            dice_.result_text = "Not enough silver!";
        }
    }
}

void Game::handle_shipyard_click(double vx, double vy, int /*button*/) {
    if (vy >= 172 && vx >= 190) {
        screen_ = ScreenState::Harbour;
        return;
    }
    if (vy >= 172 && vx < 190) {
        if (selected_ship_ == s_.ship_class) return;
        if (s_.carrying_sword >= 0) {
            show_info("Refused!", {
                "I cannot trade for a vessel carrying",
                "a cursed object! I dare not risk",
                "the wrath of Azriel!"
            });
            return;
        }
        int diff = ship_price_gold(selected_ship_) - ship_trade_value_gold();
        dialog_ = {};
        dialog_.kind = DialogKind::ShipBuyConfirm;
        dialog_.param = selected_ship_;
        dialog_.title = "Confirm Trade";
        if (diff >= 0) {
            dialog_.lines = {
                std::format("Buy {} for {} gold + your ship?", SHIP_CLASSES[selected_ship_].name, diff)
            };
        } else {
            dialog_.lines = {
                std::format("Trade for {} + receive {} gold?", SHIP_CLASSES[selected_ship_].name, -diff)
            };
        }
        return;
    }
    if (vx < 138 && vy >= 30 && vy < 162) {
        selected_ship_ = std::clamp(int((vy - 30) / 22), 0, NUM_SHIP_CLASSES - 1);
    }
}

void Game::handle_repairs_click(double vx, double vy, int /*button*/) {
    if (vy >= 160) {
        if (vx >= 65 && vx < 158) {
            int cost = repair_cost_silver();
            if (cost == 0) {
                show_info("Shipyard", {"Your ship's in fine shape, captain!"});
            } else if (spend_hand_silver(cost)) {
                s_.damage = 0.0;
                advance_days(1);
                assets_.play_sfx("SAWING");
                show_info("Repaired!", {"Thank ye captain! Good as new."});
            } else {
                show_info("Short of Money", {"You seem to be short of money, captain!"});
            }
        } else if (vx >= 160 && vx < 254) {
            screen_ = ScreenState::Harbour;
        }
    }
}

void Game::handle_mayor_click(double vx, double vy, int /*button*/) {
    if (vy >= 176 && vx >= 252) {
        screen_ = ScreenState::City;
        return;
    }
    if (vy >= 176 && vx >= 164 && vx < 250 && known_port_count() > 0) {
        show_ledger_ = true;
        ledger_tab_ = 0;
        ledger_scroll_ = 0;
        return;
    }
    if (!mayor_paid_) {
        if (vy >= 130 && vy <= 165 && vx >= 20 && vx <= 190) {
            if (spend_hand_silver(5)) {
                mayor_paid_ = true;
                record_all_markets();
                assets_.play_sfx("MONEY");
                show_toast("All 27 port prices saved to Ledger [L]!", 3.5);
            } else {
                show_toast("You need 5 silver pieces!");
            }
        }
        return;
    }
    // Prev / Next port buttons
    if (vy >= 176 && vx < 84) {
        mayor_selected_city_ = (mayor_selected_city_ + int(cities_.size()) - 1) % int(cities_.size());
        record_city_market(mayor_selected_city_);
    } else if (vy >= 176 && vx >= 84 && vx < 162) {
        mayor_selected_city_ = (mayor_selected_city_ + 1) % int(cities_.size());
        record_city_market(mayor_selected_city_);
    }
}

void Game::handle_guild_click(double vx, double vy, int button) {
    if (offered_mission_ && !s_.mission && vy >= 120 && vy <= 170) {
        if (button == 1 && vx < 160) {
            s_.mission = offered_mission_;
            offered_mission_.reset();
            show_toast("Cargo loaded! Sail to destination.", 3.0);
            screen_ = ScreenState::City;
        } else {
            offered_mission_.reset();
            guild_empty_today_ = true;
        }
        return;
    }
    if (vy >= 174 || button == 3) {
        screen_ = ScreenState::City;
    }
}

void Game::handle_gate_click(double vx, double vy, int /*button*/) {
    if (save_load_mode_ != 0) {
        if (vy >= 165) { save_load_mode_ = 0; return; }
        if (vy >= 46 && vy < 156) {
            int slot = std::clamp(int((vy - 46) / 22) + 1, 1, 5);
            if (save_load_mode_ == 1) {
                if (!from_title_gate_ && !spend_hand_silver(SILVER_PER_GOLD)) {
                    show_toast("Gatekeeper charges 1 gold!");
                    return;
                }
                if (save_to_slot(slot)) {
                    show_toast(std::format("Saved to Slot {}!", slot));
                }
                save_load_mode_ = 0;
            } else {
                if (!slot_exists(slot)) {
                    show_toast(std::format("Slot {} is empty!", slot));
                    return;
                }
                if (!from_title_gate_ && !spend_hand_silver(SILVER_PER_GOLD)) {
                    show_toast("Gatekeeper charges 1 gold!");
                    return;
                }
                if (load_from_slot(slot)) {
                    save_load_mode_ = 0;
                    screen_ = from_title_gate_ ? ScreenState::Sailing : ScreenState::City;
                    show_toast(std::format("Loaded Slot {}!", slot));
                }
            }
        }
        return;
    }
    // SYSTEM.PAC layout: CANCEL (top), SAVE floppy (left), LOAD floppy (right), QUIT (bottom)
    if (vy >= 18 && vy <= 48 && vx >= 112 && vx <= 208) {
        screen_ = from_title_gate_ ? ScreenState::Title : ScreenState::City;
    } else if (vy >= 66 && vy <= 128 && vx >= 62 && vx <= 122) {
        if (!from_title_gate_) save_load_mode_ = 1;
    } else if (vy >= 66 && vy <= 128 && vx >= 198 && vx <= 258) {
        save_load_mode_ = 2;
    } else if (vy >= 152 && vy <= 182 && vx >= 100 && vx <= 220) {
        dialog_ = {};
        dialog_.kind = DialogKind::QuitConfirm;
        dialog_.title = "QUIT?";
        dialog_.lines = {"You wish to quit, Cap'n?"};
        dialog_.yes_label = "Left / Y : Aye, that I do!";
        dialog_.no_label = "Right / N : Belay that order!";
    }
}

void Game::handle_tower_click() {
    if (tower_phase_ == 2) {
        screen_ = ScreenState::Victory;
    } else {
        dock_cooldown_ = 4.0;
        screen_ = ScreenState::Sailing;
    }
}

void Game::handle_ditch_click(double /*vx*/, double vy, int button) {
    if (vy >= 174) {
        screen_ = ScreenState::Sailing;
        return;
    }
    if (vy >= 34 && vy < 162) {
        int row = int((vy - 34) / 16);
        int drop = std::min(s_.cargo[row], (button == 3) ? 50 : 10);
        s_.cargo[row] -= drop;
        if (free_hold() >= 400) {
            start_salvage(salvage_.sword_idx);
        }
    }
}

void Game::handle_ledger_click(double vx, double vy, int button) {
    if (button == 3) {
        show_ledger_ = false;
        return;
    }
    // Close button top-right (x=282..304, y=10..22) or outside modal
    if (vx < 10 || vx > 310 || vy < 8 || vy > 192 || (vx >= 278 && vx <= 306 && vy >= 10 && vy <= 22)) {
        show_ledger_ = false;
        return;
    }
    // Tab row: y=22..35
    if (vy >= 22 && vy <= 35) {
        if (vx >= 16 && vx < 96) { ledger_tab_ = 0; ledger_scroll_ = 0; }
        else if (vx >= 98 && vx < 176) { ledger_tab_ = 1; ledger_scroll_ = 0; }
        else if (ledger_tab_ == 0 && vx >= 182 && vx < 244) { ledger_from_here_ = !ledger_from_here_; ledger_scroll_ = 0; }
        else if (ledger_tab_ == 0 && vx >= 246 && vx < 304) { ledger_sort_ratio_ = !ledger_sort_ratio_; ledger_scroll_ = 0; }
        return;
    }
    // Bottom bar: y=172..188 (scroll up/down, unpin)
    if (vy >= 172) {
        if (vx >= 16 && vx < 58) ledger_scroll_ = std::max(0, ledger_scroll_ - 1);
        else if (vx >= 62 && vx < 104) ledger_scroll_++;
        else if (vx >= 248 && vx < 304) {
            s_.pinned_route.reset();
            show_toast("Pinned trade route cleared.", 2.0);
        }
        return;
    }
    // Click a route row to pin it (tab 0, y=46..158, 8 rows of 14px)
    if (ledger_tab_ == 0 && vy >= 46 && vy < 158) {
        int row = int((vy - 46) / 14);
        auto routes = compute_arbitrage_routes(ledger_from_here_, ledger_sort_ratio_);
        int max_scroll = std::max(0, int(routes.size()) - 8);
        int idx = std::min(ledger_scroll_, max_scroll) + row;
        if (idx >= 0 && idx < int(routes.size())) {
            s_.pinned_route = routes[idx];
            show_toast(std::format("Pinned: {} {} -> {} (+{}s/t)",
                       COMMODITY_NAMES[routes[idx].commodity],
                       cities_[routes[idx].buy_city].name,
                       cities_[routes[idx].sell_city].name,
                       routes[idx].profit), 3.0);
        }
    }
}

void Game::on_key_press(unsigned int keyval, unsigned int /*state*/) {
    if (dialog_.active()) {
        if (keyval == GDK_KEY_y || keyval == GDK_KEY_Y || keyval == GDK_KEY_a || keyval == GDK_KEY_A ||
            keyval == GDK_KEY_Return || keyval == GDK_KEY_space) {
            handle_dialog_choice(true);
        } else if (keyval == GDK_KEY_n || keyval == GDK_KEY_N || keyval == GDK_KEY_b || keyval == GDK_KEY_B ||
                   keyval == GDK_KEY_Escape) {
            handle_dialog_choice(dialog_.kind == DialogKind::Info || dialog_.kind == DialogKind::SurrenderConfirm);
        }
        return;
    }

    if (show_ledger_) {
        if (keyval == GDK_KEY_Escape || keyval == GDK_KEY_l || keyval == GDK_KEY_L) {
            show_ledger_ = false;
        } else if (keyval == GDK_KEY_Tab) {
            ledger_tab_ = 1 - ledger_tab_;
            ledger_scroll_ = 0;
        } else if (keyval == GDK_KEY_f || keyval == GDK_KEY_F) {
            ledger_from_here_ = !ledger_from_here_;
            ledger_scroll_ = 0;
        } else if (keyval == GDK_KEY_r || keyval == GDK_KEY_R) {
            ledger_sort_ratio_ = !ledger_sort_ratio_;
            ledger_scroll_ = 0;
        } else if (keyval == GDK_KEY_Up) {
            ledger_scroll_ = std::max(0, ledger_scroll_ - 1);
        } else if (keyval == GDK_KEY_Down) {
            ledger_scroll_++;
        } else if (keyval == GDK_KEY_u || keyval == GDK_KEY_U) {
            s_.pinned_route.reset();
        } else if (ledger_tab_ == 0 && keyval >= GDK_KEY_1 && keyval <= GDK_KEY_8) {
            handle_ledger_click(100, 48 + int(keyval - GDK_KEY_1) * 14, 1);
        }
        return;
    }

    if (can_open_ledger() && !(screen_ == ScreenState::Mayor && mayor_paid_) &&
        (keyval == GDK_KEY_l || keyval == GDK_KEY_L)) {
        show_ledger_ = true;
        show_chart_ = false;
        ledger_scroll_ = 0;
        return;
    }

    if (screen_ == ScreenState::Mayor && mayor_paid_) {
        if (keyval == GDK_KEY_Escape) { screen_ = ScreenState::City; return; }
        if (keyval == GDK_KEY_BackSpace && !mayor_query_.empty()) {
            mayor_query_.pop_back();
            return;
        }
        if (keyval >= GDK_KEY_a && keyval <= GDK_KEY_z) {
            mayor_query_.push_back(char(std::tolower(int(keyval))));
            for (int i = 0; i < int(cities_.size()); ++i) {
                std::string nm = cities_[i].name;
                std::transform(nm.begin(), nm.end(), nm.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                if (nm.starts_with(mayor_query_)) {
                    mayor_selected_city_ = i;
                    break;
                }
            }
            return;
        }
        if (keyval == GDK_KEY_Left || keyval == GDK_KEY_Up) {
            mayor_selected_city_ = (mayor_selected_city_ + int(cities_.size()) - 1) % int(cities_.size());
            return;
        }
        if (keyval == GDK_KEY_Right || keyval == GDK_KEY_Down) {
            mayor_selected_city_ = (mayor_selected_city_ + 1) % int(cities_.size());
            return;
        }
    }

    if (screen_ == ScreenState::Sailing) {
        switch (keyval) {
            case GDK_KEY_Up: case GDK_KEY_w: case GDK_KEY_W: set_ship_heading_from_dir(0); break;
            case GDK_KEY_Down: case GDK_KEY_x: case GDK_KEY_X: set_ship_heading_from_dir(1); break;
            case GDK_KEY_Left: case GDK_KEY_a: set_ship_heading_from_dir(2); break;
            case GDK_KEY_Right: case GDK_KEY_d: set_ship_heading_from_dir(3); break;
            case GDK_KEY_q: case GDK_KEY_Q: case GDK_KEY_Help: set_ship_heading_from_dir(4); break;
            case GDK_KEY_e: case GDK_KEY_E: case GDK_KEY_Undo: set_ship_heading_from_dir(5); break;
            case GDK_KEY_z: case GDK_KEY_Z: case GDK_KEY_Insert: set_ship_heading_from_dir(6); break;
            case GDK_KEY_c: case GDK_KEY_C: case GDK_KEY_Home: set_ship_heading_from_dir(7); break;
            case GDK_KEY_s: case GDK_KEY_S: case GDK_KEY_space: stop_ship(); break;
            case GDK_KEY_i: case GDK_KEY_I: invoke_eye(); break;
            case GDK_KEY_m: case GDK_KEY_M: show_chart_ = !show_chart_; show_ledger_ = false; break;
            case GDK_KEY_D:
                docking_enabled_ = !docking_enabled_;
                show_toast(std::string("Docking sequence: ") + (docking_enabled_ ? "ON" : "OFF"));
                break;
            case GDK_KEY_A:
                appear_enabled_ = !appear_enabled_;
                show_toast(std::string("Screen 'appear': ") + (appear_enabled_ ? "ON" : "OFF"));
                break;
            case GDK_KEY_Tab:
                stop_ship();
                status_page_ = 0;
                screen_ = ScreenState::StatusReport;
                break;
            case GDK_KEY_Escape:
                if (show_chart_) show_chart_ = false;
                else stop_ship();
                break;
            default: break;
        }
        return;
    }

    if (screen_ == ScreenState::Shipyard && keyval >= GDK_KEY_1 && keyval <= GDK_KEY_6) {
        selected_ship_ = int(keyval - GDK_KEY_1);
        return;
    }
    if (screen_ == ScreenState::GateHouse && save_load_mode_ != 0 && keyval >= GDK_KEY_1 && keyval <= GDK_KEY_5) {
        int slot = int(keyval - GDK_KEY_1);
        handle_gate_click(160, 50 + slot * 22, 1);
        return;
    }
    if (screen_ == ScreenState::SeaBattle && (keyval == GDK_KEY_space || keyval == GDK_KEY_Return)) {
        handle_battle_click(1);
        return;
    }
    if (screen_ == ScreenState::GameOver) {
        if (keyval == GDK_KEY_r || keyval == GDK_KEY_R) new_game();
        else if (keyval == GDK_KEY_i || keyval == GDK_KEY_I) invoke_eye();
        else if (keyval == GDK_KEY_e || keyval == GDK_KEY_E) { quit_requested_ = true; if (quit_cb_) quit_cb_(); }
        return;
    }
    if (keyval == GDK_KEY_Escape) {
        on_mouse_click(0, 190, 3);
    } else if (keyval == GDK_KEY_space || keyval == GDK_KEY_Return) {
        on_mouse_click(160, 100, 1);
    }
}

} // namespace azriel
