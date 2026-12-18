#pragma once

#include "assets.hpp"
#include "types.hpp"
#include "world_data.hpp"

#include <filesystem>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace azriel {

class Game {
public:
    Game(AssetManager& assets, std::filesystem::path save_dir);

    void init_world();
    void new_game();

    void update(double dt);
    void on_mouse_click(double vx, double vy, int button); // virtual 320x200 coords, 1=left, 3=right
    void on_key_press(unsigned int keyval, unsigned int state);

    // Accessors for renderer
    ScreenState screen() const { return screen_; }
    const ModalDialog& dialog() const { return dialog_; }
    const SaveSnapshot& state() const { return s_; }
    const std::vector<CityDef>& cities() const { return cities_; }
    const std::string& tile_at(int sx, int sy) const;

    double ship_vx() const { return ship_vx_; }
    double ship_vy() const { return ship_vy_; }
    int ship_dir() const { return ship_dir_; } // 0..7
    double anim_time() const { return anim_time_; }
    bool show_chart() const { return show_chart_; }
    bool show_ledger() const { return show_ledger_; }
    int ledger_tab() const { return ledger_tab_; } // 0=routes, 1=ports
    bool ledger_from_here() const { return ledger_from_here_; }
    bool ledger_sort_ratio() const { return ledger_sort_ratio_; }
    int ledger_scroll() const { return ledger_scroll_; }
    int status_page() const { return status_page_; }
    double docking_t() const { return docking_t_; }
    bool docking_enabled() const { return docking_enabled_; }
    bool appear_enabled() const { return appear_enabled_; }

    int selected_gun() const { return selected_gun_; }
    int selected_ship() const { return selected_ship_; }
    int bank_amount_idx() const { return bank_amount_idx_; }
    int mayor_selected_city() const { return mayor_selected_city_; }
    const std::string& mayor_query() const { return mayor_query_; }
    bool mayor_paid() const { return mayor_paid_; }
    const std::string& gossip_text() const { return gossip_text_; }
    const std::optional<GuildMission>& offered_mission() const { return offered_mission_; }
    bool guild_empty_today() const { return guild_empty_today_; }
    int tower_phase() const { return tower_phase_; }
    const std::vector<std::string>& tower_lines() const { return tower_lines_; }
    const BattleState& battle() const { return battle_; }
    const SalvageState& salvage() const { return salvage_; }
    const DiceState& dice() const { return dice_; }
    int save_load_mode() const { return save_load_mode_; } // 0=none, 1=save, 2=load
    bool from_title_gate() const { return from_title_gate_; }
    const std::string& game_over_reason() const { return game_over_reason_; }
    const std::string& toast() const { return toast_; }
    double toast_timer() const { return toast_timer_; }
    const SaveSnapshot& eye_snapshot() const { return eye_; }
    bool should_quit() const { return quit_requested_; }

    // Computed helpers
    int total_guns() const;
    int total_cargo() const;
    int free_hold() const;
    int total_silver_hand() const;
    int total_silver_bank() const;
    int ship_price_gold(int cls_idx) const;
    int ship_trade_value_gold() const;
    int repair_cost_silver() const;
    int gun_price_silver(int gun_idx) const;
    int ammo_price_silver() const;
    int surgeon_fee_silver() const;
    int eye_fee_silver() const;
    std::string format_lat_lon(double wx, double wy) const;
    std::string format_date(int d, int m, int y) const;
    int current_sector_x() const;
    int current_sector_y() const;
    double world_to_lat(double wy) const;
    double world_to_lon(double wx) const;
    std::pair<double, double> lat_lon_to_world(double lat, double lon) const;
    bool slot_exists(int slot) const;
    std::string slot_summary(int slot) const;
    int market_age_days(const KnownMarket& km) const;
    int known_port_count() const;
    std::vector<TradeRoute> compute_arbitrage_routes(bool from_here, bool sort_by_ratio) const;
    std::vector<int> known_port_indices() const;

    void set_quit_callback(std::function<void()> cb) { quit_cb_ = std::move(cb); }

private:
    AssetManager& assets_;
    std::filesystem::path save_dir_;
    std::mt19937 rng_;
    std::function<void()> quit_cb_;

    std::vector<CityDef> cities_;
    std::array<std::array<std::string, GRID_W>, GRID_H> grid_{};

    ScreenState screen_ = ScreenState::Title;
    ModalDialog dialog_;
    SaveSnapshot s_;
    SaveSnapshot eye_;

    double anim_time_ = 0.0;
    double ship_vx_ = 0.0;
    double ship_vy_ = 0.0;
    int ship_dir_ = 2; // 0=N,1=S,2=E,3=W,4=NW,5=NE,6=SW,7=SE
    double day_accum_ = 0.0;
    double event_cooldown_ = 8.0;
    double ground_cooldown_ = 0.0;
    double dock_cooldown_ = 0.0;
    double docking_t_ = 0.0;
    int pending_dock_city_ = -1;
    bool show_chart_ = false;
    bool show_ledger_ = false;
    int ledger_tab_ = 0;
    bool ledger_from_here_ = true;
    bool ledger_sort_ratio_ = false;
    int ledger_scroll_ = 0;
    int status_page_ = 0;
    bool docking_enabled_ = true;
    bool appear_enabled_ = true;
    bool leaving_harbour_flow_ = false;
    int leave_step_ = 0; // 0=surgeon, 1=eye, 2=sail
    bool quit_requested_ = false;

    int selected_gun_ = 0;
    int selected_ship_ = 0;
    int bank_amount_idx_ = 0;
    int mayor_selected_city_ = 0;
    std::string mayor_query_;
    bool mayor_paid_ = false;
    std::string gossip_text_;
    std::optional<GuildMission> offered_mission_;
    bool guild_empty_today_ = false;
    int guild_last_day_ = -1;
    int tower_phase_ = 0;
    std::vector<std::string> tower_lines_;

    BattleState battle_;
    SalvageState salvage_;
    DiceState dice_;
    int save_load_mode_ = 0;
    bool from_title_gate_ = false;
    int pending_slot_ = 0;
    std::string game_over_reason_;
    std::string toast_;
    double toast_timer_ = 0.0;

    void normalize_money();
    bool spend_hand_silver(int amt);
    void add_hand_silver(int amt);
    void add_bank_silver(int amt);
    void show_toast(const std::string& msg, double secs = 2.5);
    void show_info(const std::string& title, std::vector<std::string> lines);
    void advance_days(int n);
    void fluctuate_markets();
    void ensure_ledger_size();
    void record_city_market(int city_idx);
    void record_all_markets();
    bool can_open_ledger() const;
    void handle_ledger_click(double vx, double vy, int button);
    bool is_world_ocean(double wx, double wy) const;
    void set_ship_heading_from_dir(int dir);
    void stop_ship();
    void update_sailing(double dt);
    void update_battle(double dt);
    void update_salvage(double dt);
    void update_dice(double dt);

    void enter_harbour(int city_idx);
    void begin_leave_harbour();
    void enter_azriel_tower();
    void start_pirate_battle();
    void start_salvage(int sword_idx);
    void invoke_eye();
    void trigger_game_over(const std::string& reason);

    bool save_to_slot(int slot);
    bool load_from_slot(int slot);

    void handle_dialog_choice(bool yes);
    void handle_sailing_click(double vx, double vy, int button);
    void handle_harbour_click(double vx, double vy, int button);
    void handle_city_click(double vx, double vy, int button);
    void handle_trade_click(double vx, double vy, int button);
    void handle_arms_click(double vx, double vy, int button);
    void handle_bank_click(double vx, double vy, int button);
    void handle_dice_click(double vx, double vy, int button);
    void handle_shipyard_click(double vx, double vy, int button);
    void handle_repairs_click(double vx, double vy, int button);
    void handle_mayor_click(double vx, double vy, int button);
    void handle_guild_click(double vx, double vy, int button);
    void handle_gate_click(double vx, double vy, int button);
    void handle_ditch_click(double vx, double vy, int button);
    void handle_battle_click(int button);
    void handle_tower_click();
};

} // namespace azriel
