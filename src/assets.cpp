#include "assets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <limits>
#include <sys/wait.h>
#include <unistd.h>

namespace azriel {

bool AssetManager::init(const std::filesystem::path& asset_root) {
    root_ = asset_root;
    if (!std::filesystem::exists(root_ / "screens")) {
        return false;
    }
    if (!load_screens()) return false;
    if (!load_sprites()) return false;
    load_audio();
    return true;
}

bool AssetManager::load_screens() {
    auto dir = root_ / "screens";
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".png") continue;
        std::string name = entry.path().stem().string();
        cairo_surface_t* raw = cairo_image_surface_create_from_png(entry.path().c_str());
        if (cairo_surface_status(raw) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(raw);
            continue;
        }
        screens_.emplace(std::move(name), SurfacePtr(raw));
    }
    return !screens_.empty();
}

bool AssetManager::load_sprites() {
    auto dir = root_ / "sprites";
    if (!std::filesystem::exists(dir)) return false;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (!entry.is_directory()) continue;
        std::string bank = entry.path().filename().string();
        std::vector<std::filesystem::path> files;
        for (const auto& f : std::filesystem::directory_iterator(entry.path())) {
            if (f.is_regular_file() && f.path().extension() == ".png") {
                files.push_back(f.path());
            }
        }
        std::sort(files.begin(), files.end());
        std::vector<SurfacePtr> list;
        list.reserve(files.size());
        for (const auto& fp : files) {
            cairo_surface_t* raw = cairo_image_surface_create_from_png(fp.c_str());
            if (cairo_surface_status(raw) == CAIRO_STATUS_SUCCESS) {
                list.emplace_back(raw);
            } else {
                cairo_surface_destroy(raw);
                list.emplace_back(nullptr);
            }
        }
        sprites_.emplace(std::move(bank), std::move(list));
    }
    return !sprites_.empty();
}

void AssetManager::load_audio() {
    auto dir = root_ / "audio";
    if (!std::filesystem::exists(dir)) return;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".wav") continue;
        std::string stem = entry.path().stem().string();
        // Store both full stem (e.g. SAMPLES_02_MONEY) and short suffix (MONEY)
        audio_[stem] = entry.path();
        auto pos = stem.rfind('_');
        if (pos != std::string::npos && pos + 1 < stem.size()) {
            audio_[stem.substr(pos + 1)] = entry.path();
        }
    }
}

cairo_surface_t* AssetManager::screen(const std::string& name) const {
    auto it = screens_.find(name);
    return it == screens_.end() ? nullptr : it->second.get();
}

cairo_surface_t* AssetManager::sprite(const std::string& bank, int index) const {
    auto it = sprites_.find(bank);
    if (it == sprites_.end()) return nullptr;
    if (index < 0 || index >= static_cast<int>(it->second.size())) return nullptr;
    return it->second[index].get();
}

static bool sample_rgb(cairo_surface_t* s, int x, int y, uint8_t& r, uint8_t& g, uint8_t& b) {
    if (!s) return false;
    int w = cairo_image_surface_get_width(s);
    int h = cairo_image_surface_get_height(s);
    if (x < 0 || y < 0 || x >= w || y >= h) return false;
    const unsigned char* data = cairo_image_surface_get_data(s);
    int stride = cairo_image_surface_get_stride(s);
    // Cairo RGB24 / ARGB32 on little-endian is BGRA
    const uint32_t* row = reinterpret_cast<const uint32_t*>(data + y * stride);
    uint32_t px = row[x];
    r = static_cast<uint8_t>((px >> 16) & 0xFF);
    g = static_cast<uint8_t>((px >> 8) & 0xFF);
    b = static_cast<uint8_t>(px & 0xFF);
    return true;
}

bool AssetManager::is_ocean(const std::string& tile_name, int x, int y) const {
    if (tile_name.empty()) return true;
    cairo_surface_t* s = screen(tile_name);
    if (!s) return true;
    uint8_t r, g, b;
    if (!sample_rgb(s, x, y, r, g, b)) return true;
    // Atari ST map ocean is RGB (102, 136, 204); also treat shallow cyan surf (102, 238, 238) as navigable
    bool deep_blue = (std::abs(int(r) - 102) <= 20 && std::abs(int(g) - 136) <= 25 && std::abs(int(b) - 204) <= 25);
    bool shallow_cyan = (std::abs(int(r) - 102) <= 25 && std::abs(int(g) - 238) <= 25 && std::abs(int(b) - 238) <= 25);
    return deep_blue || shallow_cyan;
}

bool AssetManager::is_beach(const std::string& tile_name, int x, int y) const {
    if (tile_name.empty()) return false;
    cairo_surface_t* s = screen(tile_name);
    if (!s) return false;
    uint8_t r, g, b;
    if (!sample_rgb(s, x, y, r, g, b)) return false;
    return (r > 200 && g > 200 && b < 60);
}

std::pair<int, int> AssetManager::find_nearest_ocean(const std::string& tile_name, int pref_x, int pref_y) const {
    if (is_ocean(tile_name, pref_x, pref_y)) return {pref_x, pref_y};
    int best_x = pref_x, best_y = pref_y;
    double best_d = std::numeric_limits<double>::max();
    for (int y = 8; y < 192; y += 2) {
        for (int x = 8; x < 312; x += 2) {
            if (!is_ocean(tile_name, x, y)) continue;
            // Require a small 5x5 clearance so ship sprite doesn't snag immediately
            if (!is_ocean(tile_name, x - 3, y) || !is_ocean(tile_name, x + 3, y) ||
                !is_ocean(tile_name, x, y - 3) || !is_ocean(tile_name, x, y + 3)) {
                continue;
            }
            double dx = x - pref_x;
            double dy = y - pref_y;
            double d = dx * dx + dy * dy;
            if (d < best_d) {
                best_d = d;
                best_x = x;
                best_y = y;
            }
        }
    }
    return {best_x, best_y};
}

std::pair<int, int> AssetManager::find_dock_anchor(const std::string& tile_name, int pref_x, int pref_y) const {
    // First look for yellow beach pixels closest to (pref_x, pref_y)
    int bx = -1, by = -1;
    double best_d = std::numeric_limits<double>::max();
    for (int y = 4; y < 196; y += 2) {
        for (int x = 4; x < 316; x += 2) {
            if (!is_beach(tile_name, x, y)) continue;
            double dx = x - pref_x;
            double dy = y - pref_y;
            double d = dx * dx + dy * dy;
            if (d < best_d) {
                best_d = d;
                bx = x;
                by = y;
            }
        }
    }
    if (bx >= 0) {
        return find_nearest_ocean(tile_name, bx, by);
    }
    // Fallback (e.g. HERM.png which has no yellow beach): pick south-ish ocean near land
    return find_nearest_ocean(tile_name, pref_x, pref_y);
}

void AssetManager::play_sfx(const std::string& wav_stem) const {
    auto it = audio_.find(wav_stem);
    if (it == audio_.end()) return;
    std::string path = it->second.string();

    // Double-fork so child is reaped by init and never blocks GTK main loop or leaves zombies
    pid_t pid = fork();
    if (pid == 0) {
        pid_t pid2 = fork();
        if (pid2 == 0) {
            int devnull = open("/dev/null", O_WRONLY);
            if (devnull >= 0) {
                dup2(devnull, STDOUT_FILENO);
                dup2(devnull, STDERR_FILENO);
                close(devnull);
            }
            execlp("aplay", "aplay", "-q", path.c_str(), nullptr);
            _exit(127);
        }
        _exit(0);
    } else if (pid > 0) {
        waitpid(pid, nullptr, 0);
    }
}

} // namespace azriel
