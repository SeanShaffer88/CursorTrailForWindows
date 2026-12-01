#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <locale>
#include <map>
#include <sstream>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ct {
namespace {

struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;
};

void append_utf8(std::string& out, unsigned c) {
    if (c <= 0x7f) out.push_back(static_cast<char>(c));
    else if (c <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (c >> 6)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else if (c <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (c >> 12)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (c >> 18)));
        out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    }
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

class JsonParser {
public:
    explicit JsonParser(std::string_view text) : text_(text) {}
    bool parse(Json& out, std::string& error) {
        if (text_.size() > 1024 * 1024) return fail(error, "configuration exceeds 1 MiB");
        if (text_.size() >= 3 && text_.substr(0, 3) == "\xef\xbb\xbf") pos_ = 3;
        if (!value(out, error, 0)) return false;
        whitespace();
        if (pos_ != text_.size()) return fail(error, "unexpected trailing content");
        return true;
    }
private:
    std::string_view text_;
    std::size_t pos_ = 0;

    bool fail(std::string& error, const char* message) const {
        error = std::string(message) + " at byte " + std::to_string(pos_);
        return false;
    }
    void whitespace() {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' ||
                                      text_[pos_] == '\n' || text_[pos_] == '\r')) ++pos_;
    }
    bool take(char c) {
        whitespace();
        if (pos_ < text_.size() && text_[pos_] == c) { ++pos_; return true; }
        return false;
    }
    bool literal(std::string_view word) {
        if (text_.substr(pos_, word.size()) != word) return false;
        pos_ += word.size();
        return true;
    }
    bool unicode_escape(unsigned& code, std::string& error) {
        if (pos_ + 4 > text_.size()) return fail(error, "incomplete Unicode escape");
        code = 0;
        for (int i = 0; i < 4; ++i) {
            int d = hex_digit(text_[pos_++]);
            if (d < 0) return fail(error, "invalid Unicode escape");
            code = code * 16 + static_cast<unsigned>(d);
        }
        return true;
    }
    bool string(std::string& out, std::string& error) {
        if (pos_ >= text_.size() || text_[pos_++] != '"') return fail(error, "expected a string");
        while (pos_ < text_.size()) {
            unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return fail(error, "unescaped control character");
            if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
            if (pos_ == text_.size()) return fail(error, "incomplete escape");
            char e = text_[pos_++];
            switch (e) {
                case '"': case '\\': case '/': out.push_back(e); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    unsigned code = 0;
                    if (!unicode_escape(code, error)) return false;
                    if (code >= 0xd800 && code <= 0xdbff) {
                        if (pos_ + 2 > text_.size() || text_[pos_] != '\\' || text_[pos_ + 1] != 'u')
                            return fail(error, "missing low surrogate");
                        pos_ += 2;
                        unsigned low = 0;
                        if (!unicode_escape(low, error)) return false;
                        if (low < 0xdc00 || low > 0xdfff) return fail(error, "invalid low surrogate");
                        code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
                    } else if (code >= 0xdc00 && code <= 0xdfff) {
                        return fail(error, "unexpected low surrogate");
                    }
                    append_utf8(out, code);
                    break;
                }
                default: return fail(error, "invalid escape");
            }
        }
        return fail(error, "unterminated string");
    }
    bool number(Json& out, std::string& error) {
        std::size_t begin = pos_;
        if (text_[pos_] == '-') ++pos_;
        if (pos_ >= text_.size()) return fail(error, "invalid number");
        if (text_[pos_] == '0') ++pos_;
        else {
            if (text_[pos_] < '1' || text_[pos_] > '9') return fail(error, "invalid number");
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            auto start = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            if (start == pos_) return fail(error, "invalid fractional part");
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            auto start = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            if (start == pos_) return fail(error, "invalid exponent");
        }
        std::istringstream in{std::string(text_.substr(begin, pos_ - begin))};
        in.imbue(std::locale::classic());
        in >> out.number;
        if (!in || !std::isfinite(out.number)) return fail(error, "number out of range");
        out.type = Json::Type::Number;
        return true;
    }
    bool value(Json& out, std::string& error, unsigned depth) {
        if (depth > 32) return fail(error, "JSON nesting is too deep");
        whitespace();
        if (pos_ >= text_.size()) return fail(error, "expected a value");
        char c = text_[pos_];
        if (c == '"') { out.type = Json::Type::String; return string(out.string, error); }
        if (c == '-' || (c >= '0' && c <= '9')) return number(out, error);
        if (literal("true")) { out.type = Json::Type::Bool; out.boolean = true; return true; }
        if (literal("false")) { out.type = Json::Type::Bool; out.boolean = false; return true; }
        if (literal("null")) { out.type = Json::Type::Null; return true; }
        if (take('[')) {
            out.type = Json::Type::Array;
            if (take(']')) return true;
            do {
                Json child;
                if (!value(child, error, depth + 1)) return false;
                out.array.push_back(std::move(child));
            } while (take(','));
            if (!take(']')) return fail(error, "expected ']'");
            return true;
        }
        if (take('{')) {
            out.type = Json::Type::Object;
            if (take('}')) return true;
            do {
                whitespace();
                std::string key;
                if (!string(key, error)) return false;
                if (!take(':')) return fail(error, "expected ':'");
                Json child;
                if (!value(child, error, depth + 1)) return false;
                if (!out.object.emplace(std::move(key), std::move(child)).second)
                    return fail(error, "duplicate object key");
            } while (take(','));
            if (!take('}')) return fail(error, "expected '}'");
            return true;
        }
        return fail(error, "invalid value");
    }
};

std::string uppercase_trim(std::string_view input) {
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.front()))) input.remove_prefix(1);
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.back()))) input.remove_suffix(1);
    std::string result;
    for (char c : input) result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    return result;
}

std::string quote_json(std::string_view value) {
    std::string out = "\"";
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
                else out += static_cast<char>(c);
        }
    }
    return out + '"';
}

Config legacy_defaults() {
    // Freeze the v1.1.0 defaults for unversioned/legacy partial files, even if
    // the first-run profile changes again in the future.
    Config c;
    c.mode = TrailMode::Hybrid;
    c.primary = {251, 73, 52}; c.core = {255, 245, 228};
    c.fade_duration_ms = 350; c.max_thickness_px = 12; c.glow_intensity = 1.2f;
    c.max_trail_length_px = 1200; c.particle_size_px = 6; c.particle_spacing_px = 16;
    c.speed_sensitivity = 1; c.glow_enabled = true; c.sparks_enabled = true; c.pulse_rings_enabled = false;
    c.idle_fps_sleep = true; c.enabled = true; c.toggle_hotkey = "Ctrl+Alt+T";
    return c;
}

}  // namespace

std::string color_hex(Color c) {
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", static_cast<unsigned>(c.r), static_cast<unsigned>(c.g), static_cast<unsigned>(c.b));
    return buffer;
}

std::optional<Color> parse_color(std::string_view text) {
    if (text.size() != 7 || text[0] != '#') return std::nullopt;
    int d[6];
    for (int i = 0; i < 6; ++i) if ((d[i] = hex_digit(text[i + 1])) < 0) return std::nullopt;
    return Color{static_cast<std::uint8_t>(d[0] * 16 + d[1]),
                 static_cast<std::uint8_t>(d[2] * 16 + d[3]),
                 static_cast<std::uint8_t>(d[4] * 16 + d[5])};
}

std::optional<Hotkey> parse_hotkey(std::string_view text) {
    if (text.empty() || text.size() > 64) return std::nullopt;
    Hotkey hotkey;
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find('+', start);
        if (end == std::string_view::npos) end = text.size();
        std::string part = uppercase_trim(text.substr(start, end - start));
        unsigned modifier = 0;
        if (part == "CTRL" || part == "CONTROL") modifier = Hotkey::Ctrl;
        else if (part == "ALT") modifier = Hotkey::Alt;
        else if (part == "SHIFT") modifier = Hotkey::Shift;
        else if (part == "WIN" || part == "WINDOWS") modifier = Hotkey::Win;
        if (modifier) {
            if (hotkey.modifiers & modifier) return std::nullopt;
            hotkey.modifiers |= modifier;
        } else {
            unsigned key = 0;
            if (part.size() == 1 && ((part[0] >= 'A' && part[0] <= 'Z') ||
                                      (part[0] >= '0' && part[0] <= '9'))) key = part[0];
            else if (part.size() >= 2 && part.size() <= 3 && part[0] == 'F') {
                int n = 0;
                for (std::size_t i = 1; i < part.size(); ++i) {
                    if (part[i] < '0' || part[i] > '9') return std::nullopt;
                    n = n * 10 + part[i] - '0';
                }
                if (n >= 1 && n <= 24) key = 0x70u + static_cast<unsigned>(n - 1);
            }
            if (!key || hotkey.key) return std::nullopt;
            hotkey.key = key;
        }
        if (end == text.size()) break;
        start = end + 1;
    }
    if (!hotkey.modifiers || !hotkey.key) return std::nullopt;
    return hotkey;
}

std::string format_hotkey(Hotkey key) {
    std::string result;
    if (key.modifiers & Hotkey::Ctrl) result += "Ctrl+";
    if (key.modifiers & Hotkey::Alt) result += "Alt+";
    if (key.modifiers & Hotkey::Shift) result += "Shift+";
    if (key.modifiers & Hotkey::Win) result += "Win+";
    if (key.key >= 0x70 && key.key <= 0x87) result += 'F' + std::to_string(key.key - 0x70 + 1);
    else if ((key.key >= 'A' && key.key <= 'Z') || (key.key >= '0' && key.key <= '9'))
        result += static_cast<char>(key.key);
    return result;
}

const char* mode_name(TrailMode mode) {
    switch (mode) {
        case TrailMode::Ribbon: return "Ribbon";
        case TrailMode::Sparks: return "Sparks";
        case TrailMode::Hybrid: return "Hybrid";
        case TrailMode::Dotted: return "Dotted";
        case TrailMode::Orbit: return "Orbit";
        case TrailMode::Comet: return "Comet";
        case TrailMode::Neon: return "Neon";
        case TrailMode::Ink: return "Ink";
        case TrailMode::Pixel: return "Pixel";
        case TrailMode::Sparkle: return "Sparkle";
        case TrailMode::None: return "None";
    }
    return "Hybrid";
}

void apply_preset(Config& c, Preset preset) {
    switch (preset) {
        case Preset::CrimsonArc:
            c.mode = TrailMode::Hybrid; c.primary = {251, 73, 52}; c.core = {255, 245, 228};
            c.fade_duration_ms = 350; c.max_thickness_px = 12; c.glow_intensity = 1.2f; break;
        case Preset::ArcaneViolet:
            c.mode = TrailMode::Hybrid; c.primary = {177, 98, 246}; c.core = {247, 235, 255};
            c.fade_duration_ms = 450; c.max_thickness_px = 11; c.glow_intensity = 1.4f; break;
        case Preset::FelEmerald:
            c.mode = TrailMode::Sparks; c.primary = {119, 222, 69}; c.core = {233, 255, 203};
            c.fade_duration_ms = 500; c.max_thickness_px = 10; c.glow_intensity = 1.3f; break;
        case Preset::SolarGold:
            c.mode = TrailMode::Hybrid; c.primary = {250, 189, 47}; c.core = {255, 252, 221};
            c.fade_duration_ms = 420; c.max_thickness_px = 13; c.glow_intensity = 1.5f; break;
        case Preset::FrostRibbon:
            c.mode = TrailMode::Ribbon; c.primary = {131, 211, 255}; c.core = {232, 249, 255};
            c.fade_duration_ms = 500; c.max_thickness_px = 9; c.glow_intensity = 1.1f; break;
        case Preset::ReducedEffects:
            // Keep the user's colors, hotkey, enabled state, and idle preference.
            c.mode = TrailMode::Ribbon; c.glow_enabled = false; c.sparks_enabled = false; c.pulse_rings_enabled = false;
            c.fade_duration_ms = 150; c.max_thickness_px = 4; c.max_trail_length_px = 300; c.speed_sensitivity = 0; break;
        case Preset::Expressive:
            // This explicit opt-in re-enables effects but keeps colors, rings,
            // hotkey, pause state, idle preference, and particle controls.
            c.mode = TrailMode::Hybrid; c.glow_enabled = true; c.sparks_enabled = true;
            c.fade_duration_ms = 350; c.max_thickness_px = 12; c.glow_intensity = 1.2f;
            c.max_trail_length_px = 1200; c.speed_sensitivity = 1; break;
    }
}

bool parse_config(std::string_view text, Config& out, std::string& error) {
    error.clear();
    Json root;
    if (!JsonParser(text).parse(root, error)) return false;
    if (root.type != Json::Type::Object) { error = "the root must be an object"; return false; }
    auto get = [&](const char* name) -> const Json* {
        auto it = root.object.find(name); return it == root.object.end() ? nullptr : &it->second;
    };
    // Unversioned files are from earlier releases and retain their old defaults
    // for omitted fields. New files explicitly opt in to the subtle profile.
    Config candidate = legacy_defaults();
    if (auto p = get("config_version")) {
        if (p->type != Json::Type::Number || (p->number != 1 && p->number != kConfigVersion)) {
            error = "config_version must be 1 or 2"; return false;
        }
        if (p->number == kConfigVersion) candidate = Config{};
    }
    if (auto p = get("mode")) {
        bool found = false;
        if (p->type == Json::Type::String) {
            for (int i = 0; i < kTrailModeCount; ++i) {
                const auto mode = static_cast<TrailMode>(i);
                if (p->string == mode_name(mode)) { candidate.mode = mode; found = true; break; }
            }
        }
        if (!found) { error = "mode must be a supported trail style"; return false; }
    }
    auto read_color = [&](const char* name, Color& target) {
        auto p = get(name); if (!p) return true;
        if (p->type != Json::Type::String || !parse_color(p->string)) {
            error = std::string(name) + " must be a #RRGGBB color"; return false;
        }
        target = *parse_color(p->string); return true;
    };
    if (!read_color("primary_color", candidate.primary) || !read_color("core_color", candidate.core)) return false;
    auto read_number = [&](const char* name, double lo, double hi, double& target, bool integer) {
        auto p = get(name); if (!p) return true;
        if (p->type != Json::Type::Number || p->number < lo || p->number > hi ||
            (integer && std::floor(p->number) != p->number)) {
            error = std::string(name) + " is outside its allowed range or has the wrong type"; return false;
        }
        target = p->number; return true;
    };
    double fade = candidate.fade_duration_ms, thickness = candidate.max_thickness_px, glow = candidate.glow_intensity;
    double length = candidate.max_trail_length_px, size = candidate.particle_size_px, spacing = candidate.particle_spacing_px;
    double sensitivity = candidate.speed_sensitivity;
    if (!read_number("fade_duration_ms", 100, 1500, fade, true) ||
        !read_number("max_thickness_px", 2, 32, thickness, false) ||
        !read_number("glow_intensity", 0, 2, glow, false) ||
        !read_number("max_trail_length_px", kMinTrailLengthPx, kMaxTrailLengthPx, length, true) ||
        !read_number("particle_size_px", 2, 32, size, true) ||
        !read_number("particle_spacing_px", 4, 100, spacing, true) ||
        !read_number("speed_sensitivity", 0, 2, sensitivity, false)) return false;
    candidate.fade_duration_ms = static_cast<int>(fade);
    candidate.max_thickness_px = static_cast<float>(thickness);
    candidate.glow_intensity = static_cast<float>(glow);
    candidate.max_trail_length_px = static_cast<int>(length);
    candidate.particle_size_px = static_cast<int>(size);
    candidate.particle_spacing_px = static_cast<int>(spacing);
    candidate.speed_sensitivity = static_cast<float>(sensitivity);
    auto read_bool = [&](const char* name, bool& target) {
        auto p = get(name); if (!p) return true;
        if (p->type != Json::Type::Bool) { error = std::string(name) + " must be a boolean"; return false; }
        target = p->boolean; return true;
    };
    if (!read_bool("glow_enabled", candidate.glow_enabled) || !read_bool("sparks_enabled", candidate.sparks_enabled) ||
        !read_bool("pulse_rings_enabled", candidate.pulse_rings_enabled) ||
        !read_bool("idle_fps_sleep", candidate.idle_fps_sleep) || !read_bool("enabled", candidate.enabled)) return false;
    if (auto p = get("toggle_hotkey")) {
        if (p->type != Json::Type::String || !parse_hotkey(p->string)) {
            error = "toggle_hotkey needs modifiers and an A–Z, 0–9, or F1–F24 key"; return false;
        }
        candidate.toggle_hotkey = format_hotkey(*parse_hotkey(p->string));
    }
    out = std::move(candidate);
    return true;
}

std::string serialize_config(const Config& c) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(5)
        << "{\n  \"config_version\": " << kConfigVersion
        << ",\n  \"mode\": " << quote_json(mode_name(c.mode))
        << ",\n  \"primary_color\": " << quote_json(color_hex(c.primary))
        << ",\n  \"core_color\": " << quote_json(color_hex(c.core))
        << ",\n  \"fade_duration_ms\": " << c.fade_duration_ms
        << ",\n  \"max_thickness_px\": " << c.max_thickness_px
        << ",\n  \"glow_intensity\": " << c.glow_intensity
        << ",\n  \"max_trail_length_px\": " << c.max_trail_length_px
        << ",\n  \"particle_size_px\": " << c.particle_size_px
        << ",\n  \"particle_spacing_px\": " << c.particle_spacing_px
        << ",\n  \"speed_sensitivity\": " << c.speed_sensitivity
        << ",\n  \"glow_enabled\": " << (c.glow_enabled ? "true" : "false")
        << ",\n  \"sparks_enabled\": " << (c.sparks_enabled ? "true" : "false")
        << ",\n  \"pulse_rings_enabled\": " << (c.pulse_rings_enabled ? "true" : "false")
        << ",\n  \"idle_fps_sleep\": " << (c.idle_fps_sleep ? "true" : "false")
        << ",\n  \"enabled\": " << (c.enabled ? "true" : "false")
        << ",\n  \"toggle_hotkey\": " << quote_json(c.toggle_hotkey) << "\n}\n";
    return out.str();
}

LoadResult load_config(const std::filesystem::path& path, Config& out) {
    std::error_code ec;
    bool exists = std::filesystem::exists(path, ec);
    if (ec) return {LoadStatus::IoError, ec.message()};
    if (!exists) return {LoadStatus::Missing, {}};
    auto size = std::filesystem::file_size(path, ec);
    if (ec) return {LoadStatus::IoError, ec.message()};
    if (size > 1024 * 1024) return {LoadStatus::Invalid, "configuration exceeds 1 MiB"};
    std::ifstream file(path, std::ios::binary);
    if (!file) return {LoadStatus::IoError, "could not open config.json for reading"};
    std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (file.bad()) return {LoadStatus::IoError, "could not read config.json"};
    std::string error;
    if (!parse_config(contents, out, error)) return {LoadStatus::Invalid, error};
    return {LoadStatus::Loaded, {}};
}

std::filesystem::path config_backup_path(const std::filesystem::path& path) {
    auto backup = path;
    backup += ".bak";
    return backup;
}

RecoveryResult load_config_with_recovery(const std::filesystem::path& path, Config& out) {
    const auto primary = load_config(path, out);
    if (primary.status != LoadStatus::Loaded) {
        Config backup;
        if (load_config(config_backup_path(path), backup).status == LoadStatus::Loaded) {
            out = std::move(backup);
            return {primary, true};
        }
    }
    return {primary, false};
}

namespace {
bool replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination,
                  std::string& error) {
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "could not replace configuration file (Windows error " + std::to_string(GetLastError()) + ")";
        std::error_code ignored; std::filesystem::remove(temporary, ignored);
        return false;
    }
#else
    std::error_code ec;
    std::filesystem::rename(temporary, destination, ec);
    if (ec) {
        error = "could not replace configuration file: " + ec.message();
        std::filesystem::remove(temporary, ec);
        return false;
    }
#endif
    return true;
}

bool write_atomically(const std::filesystem::path& destination, const std::string& contents, std::string& error) {
    auto temporary = destination;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) { error = "could not create a temporary configuration file"; return false; }
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        file.flush();
        file.close();
        if (!file) {
            error = "could not write the temporary configuration file";
            std::error_code ignored; std::filesystem::remove(temporary, ignored);
            return false;
        }
    }
    return replace_file(temporary, destination, error);
}

bool copy_atomically(const std::filesystem::path& source, const std::filesystem::path& destination,
                     std::string& error) {
    auto temporary = destination;
    temporary += ".tmp";
    std::error_code ec;
    std::filesystem::copy_file(source, temporary, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "could not create the configuration backup: " + ec.message();
        std::error_code ignored; std::filesystem::remove(temporary, ignored);
        return false;
    }
    // The source can change after the initial read. Never replace a known-good
    // backup with an invalid or incomplete copy, even if another process edits it.
    Config copied;
    const auto result = load_config(temporary, copied);
    if (result.status != LoadStatus::Loaded) {
        error = "the configuration changed or could not be validated while making its backup";
        if (!result.error.empty()) error += ": " + result.error;
        std::error_code ignored; std::filesystem::remove(temporary, ignored);
        return false;
    }
    return replace_file(temporary, destination, error);
}

bool preserve_invalid(const std::filesystem::path& path, std::string& error) {
    // Never overwrite a previous recovery copy, including across multiple launches.
    for (int i = 0; i < 10000; ++i) {
        auto recovery = path;
        recovery += ".invalid";
        if (i) recovery += "." + std::to_string(i);
        std::error_code ec;
        if (std::filesystem::copy_file(path, recovery, std::filesystem::copy_options::none, ec)) return true;
        if (ec == std::errc::file_exists) continue;
        error = "could not preserve the invalid configuration: " + ec.message();
        return false;
    }
    error = "too many invalid configuration recovery files";
    return false;
}
} // namespace

bool backup_valid_config(const std::filesystem::path& path, std::string& error) {
    error.clear();
    Config current;
    const auto result = load_config(path, current);
    if (result.status != LoadStatus::Loaded) {
        error = "only a readable, valid configuration can be backed up";
        if (!result.error.empty()) error += ": " + result.error;
        return false;
    }
    auto backup = config_backup_path(path);
    Config previous;
    const auto old_backup = load_config(backup, previous);
    if (old_backup.status == LoadStatus::IoError) { error = old_backup.error; return false; }
    if (old_backup.status == LoadStatus::Invalid && !preserve_invalid(backup, error)) return false;
    return copy_atomically(path, backup, error);
}

bool save_config(const std::filesystem::path& path, const Config& config, std::string& error) {
    error.clear();
    const std::string contents = serialize_config(config);
    Config verified;
    if (!parse_config(contents, verified, error)) {
        error = "refusing to save invalid settings: " + error;
        return false;
    }
    Config existing;
    const auto old = load_config(path, existing);
    if (old.status == LoadStatus::IoError) {
        error = "could not safely inspect the existing config.json: " + old.error;
        return false;
    }
    if (old.status == LoadStatus::Loaded) {
        if (!backup_valid_config(path, error)) return false;
    } else {
        if (old.status == LoadStatus::Invalid && !preserve_invalid(path, error)) return false;
        const auto backup = config_backup_path(path);
        Config saved;
        const auto prior_backup = load_config(backup, saved);
        if (prior_backup.status == LoadStatus::IoError) { error = prior_backup.error; return false; }
        if (prior_backup.status == LoadStatus::Invalid && !preserve_invalid(backup, error)) return false;
        if (prior_backup.status != LoadStatus::Loaded && !write_atomically(backup, contents, error)) return false;
    }
    return write_atomically(path, contents, error);
}

}  // namespace ct
