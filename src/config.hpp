#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ct {

enum class TrailMode { Ribbon, Sparks, Hybrid, Dotted, Orbit, Comet, Neon, Ink, Pixel, Sparkle, None };
inline constexpr int kTrailModeCount = 11;

struct Color {
    std::uint8_t r = 0, g = 0, b = 0;
    friend bool operator==(const Color&, const Color&) = default;
};

struct Hotkey {
    enum Modifier : unsigned { Ctrl = 1, Alt = 2, Shift = 4, Win = 8 };
    unsigned modifiers = 0;
    unsigned key = 0;  // ASCII letters/digits or the Win32 virtual-key value for F1–F24.
    friend bool operator==(const Hotkey&, const Hotkey&) = default;
};

inline constexpr int kMinTrailLengthPx = 100;
inline constexpr int kMaxTrailLengthPx = 10000;
inline constexpr int kConfigVersion = 2;

// New installations and Restore defaults use this low-motion profile. Older
// unversioned files are parsed with their original defaults for compatibility.
struct Config {
    TrailMode mode = TrailMode::Ribbon;
    Color primary{0xfb, 0x49, 0x34};
    Color core{0xff, 0xf5, 0xe4};
    int fade_duration_ms = 150;
    float max_thickness_px = 4.0f;
    float glow_intensity = 1.2f;
    int max_trail_length_px = 300;
    int particle_size_px = 6;
    int particle_spacing_px = 16;
    float speed_sensitivity = 0.0f;
    bool glow_enabled = false;
    bool sparks_enabled = false;
    bool pulse_rings_enabled = false;
    bool idle_fps_sleep = true;
    bool enabled = true;
    std::string toggle_hotkey = "Ctrl+Alt+T";
};

enum class Preset { CrimsonArc, ArcaneViolet, FelEmerald, SolarGold, FrostRibbon, ReducedEffects, Expressive };
inline constexpr int kPresetCount = static_cast<int>(Preset::Expressive) + 1;

std::string color_hex(Color color);
std::optional<Color> parse_color(std::string_view text);
std::optional<Hotkey> parse_hotkey(std::string_view text);
std::string format_hotkey(Hotkey hotkey);
const char* mode_name(TrailMode mode);
void apply_preset(Config& config, Preset preset);

// Parsing is transactional: on an error, 'out' is not changed.
bool parse_config(std::string_view json, Config& out, std::string& error);
std::string serialize_config(const Config& config);

enum class LoadStatus { Loaded, Missing, Invalid, IoError };
struct LoadResult {
    LoadStatus status;
    std::string error;
};
LoadResult load_config(const std::filesystem::path& path, Config& out);
std::filesystem::path config_backup_path(const std::filesystem::path& path);
struct RecoveryResult {
    LoadResult primary;
    bool used_backup = false;
};
// On a missing, invalid, or unreadable primary, try the last-known-good backup.
// Neither file is modified; 'out' remains unchanged if neither can be loaded.
RecoveryResult load_config_with_recovery(const std::filesystem::path& path, Config& out);
// Only a valid configuration can replace the last-known-good backup.
bool backup_valid_config(const std::filesystem::path& path, std::string& error);
// Invalid existing files are copied to a unique .invalid file before replacement.
bool save_config(const std::filesystem::path& path, const Config& config, std::string& error);

}  // namespace ct
