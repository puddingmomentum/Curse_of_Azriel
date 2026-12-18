#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azriel {

constexpr int VIRTUAL_W = 320;
constexpr int VIRTUAL_H = 200;
constexpr int GRID_W = 18;
constexpr int GRID_H = 18;
constexpr double DEG_PER_SECTOR = 20.0; // 18 * 20 = 360 deg (-180..+180)
constexpr int SILVER_PER_GOLD = 100;
constexpr int NUM_COMMODITIES = 8;
constexpr int NUM_GUN_TYPES = 6;
constexpr int NUM_SHIP_CLASSES = 6;
constexpr int NUM_SWORDS = 7;

enum class ScreenState {
    Title,
    Sailing,
    StatusReport,
    Docking,
    Harbour,
    PressGang,
    GunTraining,
    Shipyard,
    ShipRepairs,
    City,
    TradingPost,
    Armoury,
    Bank,
    Inn,
    InnGossip,
    InnDice,
    Mayor,
    Guild,
    GateHouse,
    AzrielTower,
    SeaBattle,
    BattleReport,
    Salvage,
    DitchCargo,
    GameOver,
    Victory,
};

enum class DialogKind {
    None,
    Info,
    YesNo,
    DockConfirm,
    HireSurgeon,
    RechargeEye,
    SurrenderConfirm,
    PrizeCrewConfirm,
    QuitConfirm,
    SlotSelect,
    SaveLoadConfirm,
    ShipBuyConfirm,
    ShipyardMenu,
};

struct ModalDialog {
    DialogKind kind = DialogKind::None;
    std::string title;
    std::vector<std::string> lines;
    std::string yes_label = "Left / Y : Yes";
    std::string no_label = "Right / N : No";
    int param = 0;
    int param2 = 0;
    bool active() const { return kind != DialogKind::None; }
};

struct ShipClass {
    const char* name;
    int hold_capacity;
    int max_guns;
    int mag_capacity;
    int rec_crew;
    int min_crew;
    int base_price_gold;
    double speed_px_per_sec;
    bool can_salvage;
};

struct GunSpec {
    const char* name;
    const char* weight_label;
    int max_range_yards;
    int hit_power;
    int base_price_silver;
};

struct CityDef {
    const char* name;
    double lat; // -180 (S) to +180 (N)
    double lon; // -180 (W) to +180 (E)
    const char* tile_name;
    int city_art; // 1, 2, or 3
    bool is_azriel_tower;
    bool has_gun_training; // if true, PORT2 (no press gang)
    // Resolved pixel anchor inside its sector (0..319, 0..199) in water adjacent to harbour
    int dock_px = 160;
    int dock_py = 100;
    int sector_x = 0;
    int sector_y = 0;
};

struct SwordDef {
    const char* name;
    const char* ship_name;
    const char* clue;
    double lat;
    double lon;
    int sprite_idx;
    int statue_x;
    int statue_y;
};

struct TilePlacement {
    int sector_x;
    int sector_y;
    const char* tile_name;
};

struct CityMarket {
    std::array<int, NUM_COMMODITIES> prices{}; // silver per ton
};

struct KnownMarket {
    bool known = false;
    std::array<int, NUM_COMMODITIES> prices{};
    int day = 0;
    int month = 0;
    int year = 0;
};

struct TradeRoute {
    int buy_city = -1;
    int sell_city = -1;
    int commodity = 0;
    int buy_price = 0;
    int sell_price = 0;
    int profit = 0;
    int dist_deg = 0;
    int age_days = 0;
};

struct GuildMission {
    std::string cargo_name;
    int dest_city = -1;
    int reward_gold = 0;
    int weight_tons = 20;
    int portrait_idx = 0;
};

struct BattleState {
    double distance_yards = 2000.0;
    double enemy_damage = 0.0;   // 0..10
    double start_player_dmg = 0.0;
    int enemy_guns = 8;
    int enemy_ammo = 60;
    int enemy_crew = 40;
    double reload_timer = 0.0;
    double enemy_fire_timer = 2.5;
    double player_proj_t = -1.0; // 0..1 while cannonball flying
    double enemy_proj_t = -1.0;
    double anim_timer = 0.0;
    bool enemy_hit_flash = false;
    bool player_hit_flash = false;
    std::string status_text = "Opening gun ports!";
    int rounds_fired = 0;
    int crew_lost = 0;
    std::array<int, NUM_GUN_TYPES> guns_lost{};
    std::array<int, NUM_COMMODITIES> loot{};
    int prize_gold = 0;
    bool finished = false;
};

struct SalvageState {
    int sword_idx = -1;
    double timer = 0.0;
    int phase = 0; // 0=lower hook, 1=raise sword, 2=done
    double hook_y = 55.0;
    double sword_y = 175.0;
    bool sword_attached = false;
};

struct DiceState {
    int bet_type = 0; // 0:8+, 1:9+, 2:10+, 3:11+, 4:12
    int stake_silver = 5;
    int die1 = 1;
    int die2 = 1;
    double roll_timer = 0.0;
    bool rolling = false;
    std::string result_text;
};

struct SaveSnapshot {
    int day = 1;
    int month = 1;
    int year = 901;

    double world_x = 0.0; // 0 .. GRID_W * VIRTUAL_W
    double world_y = 0.0; // 0 .. GRID_H * VIRTUAL_H

    int ship_class = 0; // Merchant I
    double damage = 0.0; // 0..10
    int fit_crew = 18;
    int injured_crew = 0;
    int officers = 2;
    bool has_surgeon = false;
    int gun_efficiency = 40; // %
    int ammo = 40;
    std::array<int, NUM_GUN_TYPES> guns{1, 1, 1, 1, 1, 1};
    std::array<int, NUM_COMMODITIES> cargo{100, 0, 0, 0, 0, 0, 0, 0};

    int gold = 1;
    int silver = 50;
    int bank_gold = 0;
    int bank_silver = 0;
    int interest_rate = 5;

    std::optional<GuildMission> mission;
    int failed_missions = 0;
    bool bank_robbed = false;

    int carrying_sword = -1; // index 0..6 or -1
    std::array<bool, NUM_SWORDS> sword_found{};
    std::array<bool, NUM_SWORDS> sword_returned{};
    int clues_unlocked = 1;

    int current_city = 23; // Arons Bay
    std::vector<CityMarket> markets;
    std::vector<KnownMarket> known_markets;
    std::optional<TradeRoute> pinned_route;

    double storm_x = 200.0;
    double storm_y = 200.0;
    double storm_vx = 10.0;
    double storm_vy = 7.0;

    bool valid = false;
};

} // namespace azriel
