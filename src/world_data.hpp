#pragma once

#include "types.hpp"
#include <array>
#include <string_view>

namespace azriel {

constexpr std::array<const char*, NUM_COMMODITIES> COMMODITY_NAMES = {
    "Food", "Cloth", "Minerals", "Wine", "Grain", "Timber", "Paper", "Leather"
};

constexpr std::array<int, NUM_COMMODITIES> COMMODITY_BASE_PRICE = {
    4, 18, 28, 24, 6, 14, 20, 16
};

constexpr std::array<ShipClass, NUM_SHIP_CLASSES> SHIP_CLASSES = {{
    {"Merchant I",     200, 12,  80,  20,  8,   12, 34.0, false},
    {"Merchant II",    450, 32, 180,  45, 16,   45, 42.0, false},
    {"Merchant III",   800, 44, 260,  70, 24,  110, 46.0, false},
    {"Frigate",        350, 48, 320,  90, 30,  140, 56.0, false},
    {"Man o' war",     500, 72, 480, 140, 45,  280, 48.0, false},
    {"Salvage Vessel", 650, 30, 180,  60, 20,  160, 40.0, true},
}};

constexpr std::array<GunSpec, NUM_GUN_TYPES> GUN_SPECS = {{
    {"Saker",         "5 lb",   1800,  5,  30},
    {"Demi Culverin", "9 lb",   2000,  9,  55},
    {"Culverin",      "18 lb",  2200, 15,  95},
    {"Demi Cannon",   "32 lb",  1400, 22, 130},
    {"Cannon",        "42 lb",  1200, 30, 175},
    {"Carronade",     "50 lb+",  700, 42, 210},
}};

constexpr int AMMO_PACK_QTY = 10;
constexpr int AMMO_PACK_BASE_SILVER = 12;

constexpr std::array<const char*, 12> MONTH_NAMES = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
};

constexpr std::array<const char*, 15> GUILD_CARGOES = {
    "Race horses", "Antique furniture", "Mining machines", "Religious icons",
    "Works of art", "Falcons", "Fine carpets", "Rolls of silk",
    "Ornate carriages", "Weaving looms", "Farm machines", "Important scrolls",
    "Medical items", "Documents", "Prisoners"
};

constexpr std::array<const char*, 28> INN_GOSSIP = {
    "They say Azriel is angry. Seven swords were stolen!",
    "That's why folks are all going crazy across the seas.",
    "I heard the handles of Azriel's swords are solid gold.",
    "They used seven massive ships... all lost at sea they were.",
    "A man could get really rich salvaging those wrecks!",
    "The priests of Azriel are furious — offering 50 gold apiece!",
    "You'd need a huge Salvage Vessel just to lift ONE sword.",
    "Azriel has eight arms: one holds hope, the rest hold the seven sins.",
    "I hear the priests of Azriel's Tower are immortal.",
    "One of the ships was seen — the Rigel — on an eastern tack!",
    "Someone saw the Rigel two days out of Arons Bay, latitude 109 S.",
    "A man in White Cliffs says he saw the Rigel go down with all hands.",
    "Trading timber where ships are built pays handsomely.",
    "Minerals drive the price of cannons in every port's armoury.",
    "Mind the Breath of Azriel — that storm blows out of the northwest!",
    "Some cities outlaw press gangs, though they train fine gun crews.",
    "Always hire a surgeon before crossing the open ocean.",
    "Alchemists can recharge the Eye of Azriel for a steep silver fee.",
    "Keep your hold empty of guns and cargo before trading in your ship!",
    "The Guild won't hire a vessel carrying fewer than thirty guns.",
    "Ask the Mayor about distant ports — he knows where prices are high.",
    "Empty magazines mean instant surrender when pirates strike.",
    "The Long Pig was last spotted heading West near latitude 175 N.",
    "Rumour says the Junius drifted South along longitude 140 E.",
    "Sailors claim the Phebe went down South near longitude 134 W.",
    "The Demus was last seen heading West on latitude 127 N.",
    "The Troy fought the storm heading East on latitude 128 N.",
    "The Hydra vanished heading North near longitude 30 E."
};

constexpr std::array<SwordDef, NUM_SWORDS> SWORDS = {{
    {"Sword of Pride",    "The Rigel",    "The Rigel: last seen heading East on latitude 109 S.",   -109.0,  112.0, 0,  42, 42},
    {"Sword of Desire",   "The Long Pig", "The Long Pig: last seen heading West on latitude 175 N.", 172.0,  -95.0, 1, 132, 42},
    {"Sword of Lust",     "The Junius",   "The Junius: last seen heading South on longitude 140 E.",  25.0,  140.0, 2,  92, 22},
    {"Sword of Envy",     "The Phebe",    "The Phebe: last seen heading South on longitude 134 W.",   68.0, -134.0, 3,  38, 86},
    {"Sword of Gluttony", "The Demus",    "The Demus: last seen heading West on latitude 127 N.",    127.0,   15.0, 4, 134, 86},
    {"Sword of Sloth",    "The Troy",     "The Troy: last seen heading East on latitude 128 N.",     128.0,   72.0, 0,  46, 126},
    {"Sword of Anger",    "The Hydra",    "The Hydra: last seen heading North on longitude 30 E.",   -12.0,   30.0, 1, 128, 126},
}};

// Multi-tile continents and standalone islands mapped onto the 18x18 sector grid
// Sector (sx, sy): sx = floor((lon + 180) / 20), sy = floor((180 - lat) / 20)
constexpr std::array<TilePlacement, 38> WORLD_TILES = {{
    // Standalone islands
    { 2,  0, "2"},     // Curina & Knushta
    { 7,  1, "3"},     // Sandybay
    {15,  1, "6"},     // Golem Town
    { 3,  2, "4A"},    // Mallucca & Crealnus
    {14,  2, "4B"},    // Port Rebecca
    { 1,  3, "1"},     // West Elfin
    { 2,  3, "5"},     // East Elfin
    { 8,  4, "7"},     // Felissa
    {16,  4, "11"},    // Carmella
    { 8,  5, "15"},    // Janine Island
    {11,  5, "10"},    // Two Bridges
    {15,  6, "12"},    // Adamstown
    { 6,  8, "HERM"},  // Azriel's Tower
    {13,  8, "8"},     // Ovisopod
    { 0,  9, "13"},    // Vine Gardens
    {10, 10, "9"},     // Corinth
    {15, 11, "14"},    // Waterville
    { 6, 16, "36"},    // South Island

    // Central-south 2x2 island (Krewana / Krickle)
    { 8, 12, "16"},
    { 9, 12, "17"},
    { 8, 13, "19"},
    { 9, 13, "18"},

    // Beckania continent (SW: White Cliffs, Freeward, Beck City)
    { 1, 12, "20"},
    { 2, 12, "21"},
    { 1, 13, "22"},
    { 2, 13, "23"},
    { 3, 13, "24"},
    { 1, 14, "27"},
    { 2, 14, "26"},
    { 3, 14, "25"},
    { 1, 15, "28"},
    { 2, 15, "29"},

    // Starting continent (SE: Mantis, Jerum, Arons Bay)
    {12, 12, "30"},
    {13, 12, "31"},
    {12, 13, "35"},
    {13, 13, "32"},
    {12, 14, "34"},
    {13, 14, "33"},
}};

inline std::vector<CityDef> make_initial_cities() {
    return {
        {"Curina",          174.0, -131.0, "2",    1, false, false},
        {"Knushta",         168.0, -124.0, "2",    2, false, true},
        {"Sandybay",        150.0,  -30.0, "3",    3, false, false},
        {"Mallucca",        127.0, -112.0, "4A",   1, false, false},
        {"Crealnus",        135.0, -106.0, "4A",   2, false, true},
        {"West Elfin",      108.0, -148.0, "1",    3, false, false},
        {"East Elfin",      108.0, -133.0, "5",    1, false, true},
        {"Felissa",          86.0,  -10.0, "7",    2, false, false},
        {"Port Rebecca",    132.0,  115.0, "4B",   3, false, false},
        {"Adamstown",        52.0,  131.0, "12",   1, false, true},
        {"Janine Island",    78.0,  -10.0, "15",   2, false, false},
        {"Golem Town",      152.0,  129.0, "6",    3, false, false},
        {"Two Bridges",      70.0,   48.0, "10",   1, false, true},
        {"Carmella",         90.0,  147.0, "11",   2, false, false},
        {"Ovisopod",         10.0,   95.0, "8",    3, false, false},
        {"Azriel's Tower",   10.0,  -56.0, "HERM", 1, true,  false},
        {"Vine Gardens",    -12.0, -167.0, "13",   2, false, true},
        {"Corinth",         -35.0,   29.0, "9",    3, false, false},
        {"Waterville",      -52.0,  128.0, "14",   1, false, false},
        {"Krewana",         -73.0,   11.0, "17",   2, false, true},
        {"Krickle",         -93.0,   -8.0, "19",   3, false, false},
        {"Mantis",          -89.0,   91.0, "32",   1, false, false},
        {"Jerum",          -108.0,   86.0, "33",   2, false, true},
        {"Arons Bay",      -131.0,   72.0, "34",   3, false, false},
        {"Freeward",        -90.0, -111.0, "24",   1, false, false},
        {"Beck City",      -109.0, -135.0, "26",   2, false, true},
        {"White Cliffs",    -93.0, -128.0, "23",   3, false, false},
        {"South Island",   -153.0,  -49.0, "36",   1, false, false},
    };
}

constexpr int ARONS_BAY_IDX = 23;
constexpr int AZRIEL_TOWER_IDX = 15;

// Dice odds matching INN.PAC: 8+ (1-1), 9+ (3-1), 10+ (6-1), 11+ (11-1), 12 (33-1)
constexpr std::array<int, 5> DICE_MIN_TOTAL = {8, 9, 10, 11, 12};
constexpr std::array<int, 5> DICE_PAYOUT_MULT = {1, 3, 6, 11, 33};
constexpr std::array<const char*, 5> DICE_LABELS = {"8+", "9+", "10+", "11+", "12"};

} // namespace azriel
