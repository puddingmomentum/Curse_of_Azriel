#pragma once

#include <cairo.h>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace azriel {

struct SurfaceDeleter {
    void operator()(cairo_surface_t* s) const noexcept {
        if (s) cairo_surface_destroy(s);
    }
};
using SurfacePtr = std::unique_ptr<cairo_surface_t, SurfaceDeleter>;

class AssetManager {
public:
    bool init(const std::filesystem::path& asset_root);

    cairo_surface_t* screen(const std::string& name) const;
    cairo_surface_t* sprite(const std::string& bank, int index) const;

    bool is_ocean(const std::string& tile_name, int x, int y) const;
    bool is_beach(const std::string& tile_name, int x, int y) const;

    // Finds a good navigable water pixel right next to a yellow beach (or land edge)
    // near the requested preferred (px, py) pixel inside a tile.
    std::pair<int, int> find_dock_anchor(const std::string& tile_name, int pref_x, int pref_y) const;
    // Finds the nearest open ocean pixel to (px, py) inside a tile.
    std::pair<int, int> find_nearest_ocean(const std::string& tile_name, int pref_x, int pref_y) const;

    void play_sfx(const std::string& wav_stem) const;

    const std::filesystem::path& root() const { return root_; }

private:
    std::filesystem::path root_;
    std::unordered_map<std::string, SurfacePtr> screens_;
    std::unordered_map<std::string, std::vector<SurfacePtr>> sprites_;
    std::unordered_map<std::string, std::filesystem::path> audio_;

    bool load_screens();
    bool load_sprites();
    void load_audio();
};

} // namespace azriel
