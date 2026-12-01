#include "config.hpp"
#include "input.hpp"
#include "startup_template.hpp"
#include "trail.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {
int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #expr "\n"; ++failures; } } while (false)
bool close(float a, float b, float epsilon = 0.0001f) { return std::abs(a - b) < epsilon; }
bool same_config(const ct::Config& a, const ct::Config& b) {
    return a.mode == b.mode && a.primary == b.primary && a.core == b.core &&
           a.fade_duration_ms == b.fade_duration_ms && close(a.max_thickness_px, b.max_thickness_px) &&
           close(a.glow_intensity, b.glow_intensity) && a.max_trail_length_px == b.max_trail_length_px &&
           a.particle_size_px == b.particle_size_px && a.particle_spacing_px == b.particle_spacing_px &&
           close(a.speed_sensitivity, b.speed_sensitivity) && a.pulse_rings_enabled == b.pulse_rings_enabled &&
           a.glow_enabled == b.glow_enabled && a.sparks_enabled == b.sparks_enabled &&
           a.idle_fps_sleep == b.idle_fps_sleep && a.enabled == b.enabled && a.toggle_hotkey == b.toggle_hotkey;
}
void configuration() {
    ct::Config defaults, parsed;
    std::string error;
    CHECK(ct::color_hex(defaults.primary) == "#FB4934");
    CHECK(ct::color_hex(defaults.core) == "#FFF5E4");
    CHECK(ct::parse_color("#fB4934") == std::optional<ct::Color>(defaults.primary));
    CHECK(!ct::parse_color("#FFF"));
    CHECK(!ct::parse_color("#GG4934"));
    CHECK(defaults.mode == ct::TrailMode::Ribbon && defaults.fade_duration_ms == 150);
    CHECK(defaults.max_thickness_px == 4 && defaults.max_trail_length_px == 300 && defaults.speed_sensitivity == 0);
    CHECK(!defaults.glow_enabled && !defaults.sparks_enabled && !defaults.pulse_rings_enabled);
    CHECK(defaults.enabled && defaults.idle_fps_sleep && defaults.toggle_hotkey == "Ctrl+Alt+T");
    CHECK(ct::serialize_config(defaults).find("\"config_version\": 2") != std::string::npos);
    CHECK(ct::parse_config(ct::serialize_config(defaults), parsed, error));
    CHECK(same_config(defaults, parsed));

    // Unversioned and v1 files use the old defaults, including omitted fields;
    // v2 partial files explicitly use the new first-run profile.
    ct::Config legacy = defaults;
    legacy.mode = ct::TrailMode::Hybrid; legacy.fade_duration_ms = 350; legacy.max_thickness_px = 12;
    legacy.max_trail_length_px = 1200; legacy.speed_sensitivity = 1;
    legacy.glow_enabled = true; legacy.sparks_enabled = true;
    CHECK(ct::parse_config("{}", parsed, error));
    CHECK(same_config(legacy, parsed));
    CHECK(ct::parse_config(R"({"config_version":1})", parsed, error));
    CHECK(same_config(legacy, parsed));
    CHECK(ct::parse_config(R"({"config_version":2})", parsed, error));
    CHECK(same_config(defaults, parsed));
    CHECK(ct::parse_config(R"({"config_version":2,"mode":"Dotted","enabled":false})", parsed, error));
    ct::Config partial = defaults; partial.mode = ct::TrailMode::Dotted; partial.enabled = false;
    CHECK(same_config(partial, parsed));
    CHECK(ct::parse_config(R"({"mode":"Ribbon","glow_enabled":false})", parsed, error));
    partial = legacy; partial.mode = ct::TrailMode::Ribbon; partial.glow_enabled = false;
    CHECK(same_config(partial, parsed));
    CHECK(ct::parse_config(ct::serialize_config(partial), parsed, error));
    CHECK(same_config(partial, parsed)); // Saving migrates the effective settings, not the defaults.
    CHECK(ct::parse_config(R"({"mode":"Hybrid","primary_color":"#FB4934","core_color":"#FFF5E4","fade_duration_ms":350,"max_thickness_px":12,"glow_intensity":1.2,"max_trail_length_px":1200,"particle_size_px":6,"particle_spacing_px":16,"speed_sensitivity":1,"glow_enabled":true,"sparks_enabled":true,"pulse_rings_enabled":false,"idle_fps_sleep":true,"enabled":true,"toggle_hotkey":"Ctrl+Alt+T"})", parsed, error));
    CHECK(same_config(legacy, parsed));
    CHECK(ct::parse_config(R"({"fade_duration_ms":100,"max_thickness_px":2,"glow_intensity":0,"max_trail_length_px":100,"sparks_enabled":false})", parsed, error));
    CHECK(parsed.fade_duration_ms == 100 && parsed.max_thickness_px == 2 && parsed.glow_intensity == 0);
    CHECK(parsed.max_trail_length_px == ct::kMinTrailLengthPx && !parsed.sparks_enabled);
    CHECK(ct::parse_config(R"({"fade_duration_ms":1500,"max_thickness_px":32,"glow_intensity":2,"max_trail_length_px":10000})", parsed, error));
    CHECK(parsed.fade_duration_ms == 1500 && parsed.max_thickness_px == 32 && parsed.glow_intensity == 2);
    CHECK(parsed.max_trail_length_px == ct::kMaxTrailLengthPx);
    CHECK(ct::parse_config(R"({"particle_size_px":2,"particle_spacing_px":4,"speed_sensitivity":0,"pulse_rings_enabled":true})", parsed, error));
    CHECK(parsed.particle_size_px == 2 && parsed.particle_spacing_px == 4 && parsed.speed_sensitivity == 0 && parsed.pulse_rings_enabled);
    CHECK(ct::parse_config(R"({"particle_size_px":32,"particle_spacing_px":100,"speed_sensitivity":2})", parsed, error));
    CHECK(parsed.particle_size_px == 32 && parsed.particle_spacing_px == 100 && parsed.speed_sensitivity == 2);
    for (int i = 0; i < ct::kTrailModeCount; ++i) {
        ct::Config mode; mode.mode = static_cast<ct::TrailMode>(i);
        CHECK(ct::parse_config(ct::serialize_config(mode), parsed, error));
        CHECK(same_config(mode, parsed));
    }
    CHECK(ct::parse_config(R"({"mode":"Ribbon","fade_duration_ms":1500,"max_thickness_px":2.0,"glow_intensity":0,"idle_fps_sleep":false,"enabled":false,"toggle_hotkey":"alt + control + f12","future":{"nested":[true,null,{"s":"\\uD83D\\uDE00"}]}})", parsed, error));
    CHECK(parsed.mode == ct::TrailMode::Ribbon);
    CHECK(parsed.fade_duration_ms == 1500 && close(parsed.max_thickness_px, 2) && close(parsed.glow_intensity, 0));
    CHECK(!parsed.idle_fps_sleep && !parsed.enabled && parsed.toggle_hotkey == "Ctrl+Alt+F12");
    const char* invalid[] = {
        "", "[]", "{", "{\"mode\":\"laser\"}", "{\"mode\":null}",
        "{\"config_version\":0}", "{\"config_version\":3}", "{\"config_version\":1.5}",
        "{\"config_version\":true}", "{\"config_version\":null}", "{\"config_version\":\"2\"}",
        "{\"fade_duration_ms\":99}", "{\"fade_duration_ms\":1501}", "{\"fade_duration_ms\":350.5}",
        "{\"max_thickness_px\":1.9}", "{\"max_thickness_px\":32.1}",
        "{\"glow_intensity\":2.1}", "{\"glow_intensity\":-0.1}",
        "{\"max_trail_length_px\":99}", "{\"max_trail_length_px\":10001}",
        "{\"max_trail_length_px\":100.5}", "{\"max_trail_length_px\":null}",
        "{\"particle_size_px\":1}", "{\"particle_size_px\":33}", "{\"particle_size_px\":3.5}",
        "{\"particle_spacing_px\":3}", "{\"particle_spacing_px\":101}", "{\"particle_spacing_px\":null}",
        "{\"speed_sensitivity\":-0.1}", "{\"speed_sensitivity\":2.1}", "{\"pulse_rings_enabled\":1}",
        "{\"glow_enabled\":1}", "{\"sparks_enabled\":null}",
        "{\"idle_fps_sleep\":1}", "{\"enabled\":\"true\"}", "{\"primary_color\":\"#12GG00\"}",
        "{\"toggle_hotkey\":\"T\"}", "{\"toggle_hotkey\":\"Ctrl+Alt\"}",
        "{\"mode\":\"Hybrid\",\"mode\":\"Sparks\"}", "{\"a\":01}",
        "{\"a\":1e9999}", "{\"a\":true,}", "{\"a\":\"\\uD800\"}", "{} trailing"
    };
    ct::Config unchanged = parsed;
    for (const char* value : invalid) {
        CHECK(!ct::parse_config(value, parsed, error));
        CHECK(!error.empty());
        CHECK(same_config(parsed, unchanged));
    }
    CHECK(ct::parse_config("\xef\xbb\xbf { \"mode\": \"Sparks\" }", parsed, error));
    CHECK(parsed.mode == ct::TrailMode::Sparks);
    // Ordinary escaped string literals avoid MSVC interpreting surrogate
    // escapes in raw string literals as invalid universal-character-names.
    CHECK(ct::parse_config("{\"future\":\"\\uD83D\\uDE00\",\"mode\":\"Hybrid\"}", parsed, error));
    CHECK(!ct::parse_config("{\"future\":\"\\uDE00\"}", parsed, error));
    CHECK(!ct::parse_config(std::string(1024 * 1024 + 1, ' '), parsed, error));
    for (int i = 0; i < 5; ++i) {
        ct::Config p;
        p.enabled = false; p.idle_fps_sleep = false; p.toggle_hotkey = "Shift+F5";
        p.glow_enabled = false; p.sparks_enabled = false; p.max_trail_length_px = 500;
        p.pulse_rings_enabled = true; p.speed_sensitivity = 1.5f;
        ct::apply_preset(p, static_cast<ct::Preset>(i));
        CHECK(!p.enabled && !p.idle_fps_sleep && p.toggle_hotkey == "Shift+F5");
        CHECK(!p.glow_enabled && !p.sparks_enabled && p.max_trail_length_px == 500);
        CHECK(p.pulse_rings_enabled && p.speed_sensitivity == 1.5f);
        CHECK(ct::parse_config(ct::serialize_config(p), parsed, error));
        CHECK(same_config(p, parsed));
    }
    ct::apply_preset(parsed, ct::Preset::FrostRibbon);
    CHECK(parsed.mode == ct::TrailMode::Ribbon && parsed.primary == (ct::Color{131, 211, 255}));
    ct::Config reduced = legacy;
    ct::apply_preset(reduced, ct::Preset::ReducedEffects);
    CHECK(same_config(reduced, defaults)); // Fresh install and Subtle agree on the profile.
    ct::Config expressive = defaults;
    expressive.primary = {1, 2, 3}; expressive.core = {4, 5, 6}; expressive.enabled = false;
    expressive.idle_fps_sleep = false; expressive.toggle_hotkey = "Shift+F5"; expressive.pulse_rings_enabled = true;
    expressive.particle_size_px = 17; expressive.particle_spacing_px = 33;
    ct::apply_preset(expressive, ct::Preset::Expressive);
    CHECK(expressive.mode == ct::TrailMode::Hybrid && expressive.glow_enabled && expressive.sparks_enabled);
    CHECK(expressive.fade_duration_ms == 350 && expressive.max_thickness_px == 12 && expressive.glow_intensity == 1.2f);
    CHECK(expressive.max_trail_length_px == 1200 && expressive.speed_sensitivity == 1);
    CHECK(expressive.primary == (ct::Color{1, 2, 3}) && expressive.core == (ct::Color{4, 5, 6}));
    CHECK(!expressive.enabled && !expressive.idle_fps_sleep && expressive.toggle_hotkey == "Shift+F5");
    CHECK(expressive.pulse_rings_enabled && expressive.particle_size_px == 17 && expressive.particle_spacing_px == 33);
    CHECK(ct::parse_config(ct::serialize_config(expressive), parsed, error));
    CHECK(same_config(expressive, parsed));
    ct::apply_preset(expressive, ct::Preset::ReducedEffects);
    CHECK(expressive.mode == ct::TrailMode::Ribbon && !expressive.glow_enabled && !expressive.sparks_enabled);
    CHECK(!expressive.pulse_rings_enabled && expressive.speed_sensitivity == 0);
    CHECK(expressive.fade_duration_ms == 150 && expressive.max_thickness_px == 4 && expressive.max_trail_length_px == 300);
    CHECK(!expressive.enabled && !expressive.idle_fps_sleep && expressive.toggle_hotkey == "Shift+F5");
    CHECK(expressive.primary == (ct::Color{1, 2, 3}) && expressive.core == (ct::Color{4, 5, 6}));
    CHECK(ct::parse_config(ct::serialize_config(expressive), parsed, error));
    CHECK(same_config(expressive, parsed));
}
void first_run_trail() {
    const ct::Config c;
    ct::TrailModel trail;
    trail.add({{100, 100}, 0}, c); trail.add({{200, 100}, 0.01}, c);
    trail.pulse({200, 100}, 0.01, c);
    std::vector<ct::Vertex> vertices;
    trail.build(0.01, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty() && trail.particle_count() == 0 && trail.pulse_count() == 0);
    for (const auto& v : vertices) CHECK(v.kind == 0); // ribbon only
    trail.update(0.161, c);
    trail.build(0.161, c, {0, 0, 1920, 1080}, vertices);
    CHECK(vertices.empty() && trail.point_count() == 0);
}
void startup_template() {
    CHECK(ct::startup_task_name(L"S-1-5-21-123") == L"CursorTrail-S-1-5-21-123");
    const auto xml = ct::startup_task_xml(L"S-1-5-21-123", L"C:\\Users\\A&B <test>\\CursorTrail.exe", L"C:\\Users\\A&B <test>");
    CHECK(xml.find(L"<UserId>S-1-5-21-123</UserId>") != std::wstring::npos);
    CHECK(xml.find(L"<Command>C:\\Users\\A&amp;B &lt;test&gt;\\CursorTrail.exe</Command>") != std::wstring::npos);
    CHECK(xml.find(L"<WorkingDirectory>C:\\Users\\A&amp;B &lt;test&gt;</WorkingDirectory>") != std::wstring::npos);
    CHECK(xml.find(L"<LogonTrigger>") != std::wstring::npos);
    CHECK(xml.find(L"<LogonType>InteractiveToken</LogonType>") != std::wstring::npos);
    CHECK(xml.find(L"<RunLevel>LeastPrivilege</RunLevel>") != std::wstring::npos);
    CHECK(xml.find(L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>") != std::wstring::npos);
    CHECK(xml.find(L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>") != std::wstring::npos);
    CHECK(xml.find(L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>") != std::wstring::npos);
}
void hotkeys() {
    auto key = ct::parse_hotkey("  aLt + Control + t ");
    CHECK(key.has_value());
    if (key) {
        CHECK(key->modifiers == (ct::Hotkey::Ctrl | ct::Hotkey::Alt) && key->key == 'T');
        CHECK(ct::format_hotkey(*key) == "Ctrl+Alt+T");
    }
    auto f24 = ct::parse_hotkey("Win+Shift+F24");
    CHECK(f24 && ct::format_hotkey(*f24) == "Shift+Win+F24");
    CHECK(!ct::parse_hotkey("Ctrl+Ctrl+T"));
    CHECK(!ct::parse_hotkey("Ctrl+T+Q"));
    CHECK(!ct::parse_hotkey("Ctrl++T"));
    CHECK(!ct::parse_hotkey("Ctrl+F25"));
    CHECK(!ct::parse_hotkey("Alt+Space"));
    CHECK(!ct::parse_hotkey("F1"));
}
void file_io() {
    auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    auto dir = std::filesystem::temp_directory_path() / ("cursortrail-tests-" + std::to_string(unique));
    std::filesystem::create_directories(dir);
    auto path = dir / "config.json";
    ct::Config config, loaded;
    std::string error;
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Missing);
    auto initial = ct::load_config_with_recovery(path, loaded);
    CHECK(initial.primary.status == ct::LoadStatus::Missing && !initial.used_backup);
    CHECK(same_config(ct::Config{}, loaded)); // no prior file: use the subtle first-run profile
    CHECK(ct::save_config(path, config, error));
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Loaded);
    CHECK(same_config(config, loaded));
    auto backup = ct::config_backup_path(path);
    ct::Config backed_up;
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded);
    CHECK(same_config(config, backed_up));
    config.fade_duration_ms = 900;
    config.primary = {0, 1, 255};
    CHECK(ct::save_config(path, config, error));
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Loaded);
    CHECK(same_config(config, loaded));
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded);
    CHECK(same_config(ct::Config{}, backed_up)); // previous valid version
    CHECK(ct::backup_valid_config(path, error));
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded && same_config(config, backed_up));
    std::filesystem::remove(path);
    ct::Config recovered;
    auto recovery = ct::load_config_with_recovery(path, recovered);
    CHECK(recovery.primary.status == ct::LoadStatus::Missing && recovery.used_backup);
    CHECK(same_config(config, recovered));
    CHECK(ct::save_config(path, recovered, error));
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Loaded && same_config(config, loaded));
    CHECK(!std::filesystem::exists(dir / "config.json.tmp"));
    CHECK(!std::filesystem::exists(dir / "config.json.bak.tmp"));
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << "{ broken"; }
    ct::Config before = loaded;
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Invalid);
    CHECK(same_config(before, loaded));
    recovered = ct::Config{};
    recovery = ct::load_config_with_recovery(path, recovered);
    CHECK(recovery.primary.status == ct::LoadStatus::Invalid && recovery.used_backup);
    CHECK(same_config(before, recovered));
    CHECK(!ct::backup_valid_config(path, error));
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded && same_config(before, backed_up));
    CHECK(ct::save_config(path, config, error));
    std::ifstream invalid(dir / "config.json.invalid", std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(invalid)), {}) == "{ broken");
    invalid.close();
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded && same_config(before, backed_up));
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << "{ broken again"; }
    CHECK(ct::save_config(path, config, error));
    std::ifstream invalid2(dir / "config.json.invalid.1", std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(invalid2)), {}) == "{ broken again");
    invalid2.close();
    // A backup failure must not overwrite a readable current configuration.
    std::filesystem::remove(backup);
    std::filesystem::create_directory(backup);
    ct::Config replacement = config; replacement.fade_duration_ms = 100;
    CHECK(!ct::save_config(path, replacement, error));
    CHECK(ct::load_config(path, loaded).status == ct::LoadStatus::Loaded && same_config(config, loaded));
    std::filesystem::remove(backup);
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << "not JSON"; }
    { std::ofstream f(backup, std::ios::binary | std::ios::trunc); f << "invalid backup"; }
    recovered = config;
    recovery = ct::load_config_with_recovery(path, recovered);
    CHECK(recovery.primary.status == ct::LoadStatus::Invalid && !recovery.used_backup);
    CHECK(same_config(config, recovered)); // failure leaves the caller's settings intact
    CHECK(ct::save_config(path, replacement, error));
    std::ifstream bad_backup(dir / "config.json.bak.invalid", std::ios::binary);
    CHECK(std::string((std::istreambuf_iterator<char>(bad_backup)), {}) == "invalid backup");
    bad_backup.close();
    CHECK(ct::load_config(backup, backed_up).status == ct::LoadStatus::Loaded && same_config(replacement, backed_up));
    CHECK(!ct::save_config(dir / "missing" / "config.json", config, error));
    CHECK(!error.empty());

    // An existing legacy partial file and its backup must win over fresh
    // defaults, including when the primary is missing or invalid.
    const auto legacy_dir = dir / "legacy";
    std::filesystem::create_directories(legacy_dir);
    const auto legacy_path = legacy_dir / "config.json";
    const auto legacy_backup = ct::config_backup_path(legacy_path);
    { std::ofstream f(legacy_path); f << R"({"mode":"Dotted","enabled":false,"primary_color":"#010203"})"; }
    ct::Config legacy;
    auto legacy_result = ct::load_config_with_recovery(legacy_path, legacy);
    CHECK(legacy_result.primary.status == ct::LoadStatus::Loaded && !legacy_result.used_backup);
    CHECK(legacy.mode == ct::TrailMode::Dotted && !legacy.enabled && legacy.primary == (ct::Color{1, 2, 3}));
    CHECK(legacy.glow_enabled && legacy.sparks_enabled && legacy.speed_sensitivity == 1);
    CHECK(legacy.fade_duration_ms == 350 && legacy.max_thickness_px == 12 && legacy.max_trail_length_px == 1200);
    CHECK(ct::backup_valid_config(legacy_path, error));
    std::filesystem::remove(legacy_path);
    recovered = ct::Config{};
    legacy_result = ct::load_config_with_recovery(legacy_path, recovered);
    CHECK(legacy_result.primary.status == ct::LoadStatus::Missing && legacy_result.used_backup);
    CHECK(same_config(legacy, recovered));
    CHECK(ct::save_config(legacy_path, recovered, error));
    CHECK(ct::load_config(legacy_path, loaded).status == ct::LoadStatus::Loaded && same_config(legacy, loaded));
    CHECK(ct::load_config(legacy_backup, backed_up).status == ct::LoadStatus::Loaded && same_config(legacy, backed_up));
    { std::ofstream f(legacy_path, std::ios::trunc); f << "{ broken"; }
    recovered = ct::Config{};
    legacy_result = ct::load_config_with_recovery(legacy_path, recovered);
    CHECK(legacy_result.primary.status == ct::LoadStatus::Invalid && legacy_result.used_backup);
    CHECK(same_config(legacy, recovered));
    std::filesystem::remove_all(dir);
}
void ring() {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    ct::SpscRing<int, 4> q;
    int value = 0;
    CHECK(!q.pop(value));
    CHECK(q.push(1)); CHECK(q.push(2)); CHECK(q.push(3)); CHECK(q.push(4));
    CHECK(!q.push(5));
    CHECK(q.pop(value) && value == 1);
    CHECK(q.push(5));
    for (int i = 2; i <= 5; ++i) CHECK(q.pop(value) && value == i);
    CHECK(!q.pop(value));
    ct::MouseQueue mouse;
    for (int i = 0; i < 8192; ++i) CHECK(mouse.push({static_cast<float>(i), 0, i, 1}));
    CHECK(!mouse.push({9000, 0, 9000, 1}));
    CHECK(mouse.take_overflow());
    CHECK(!mouse.take_overflow());
    ct::MouseSample sample{};
    for (int i = 0; i < 8192; ++i) CHECK(mouse.pop(sample) && sample.qpc == i);

    ct::SpscRing<int, 256> concurrent;
    constexpr int count = 200000;
    std::thread producer([&] {
        for (int i = 0; i < count; ++i) while (!concurrent.push(i)) std::this_thread::yield();
    });
    for (int i = 0; i < count; ++i) {
        while (!concurrent.pop(value)) std::this_thread::yield();
        CHECK(value == i);
    }
    producer.join();
    CHECK(!concurrent.pop(value));
}
void input_stroke_restart() {
    ct::MouseQueue queue;
    ct::SamplePublisher publisher(queue, 1000000);
    ct::MouseSample sample{};
    ct::Config config; config.mode = ct::TrailMode::Ribbon; config.fade_duration_ms = 100;
    ct::TrailModel trail;
    publisher.reset(true, 7);
    CHECK(publisher.observe(100, 100, 1000));
    CHECK(queue.pop(sample) && sample.epoch == 7 && sample.qpc == 1000);
    trail.add({{sample.x, sample.y}, sample.qpc / 1000000.0}, config);
    CHECK(!publisher.observe(100, 100, 50000)); // no movement, no sample
    CHECK(publisher.click(100, 100, 50000));
    CHECK(queue.pop(sample) && sample.click && sample.x == 100 && sample.epoch == 7);
    CHECK(!queue.pop(sample)); // a stationary click does not create a movement sample
    trail.update(0.2, config);
    CHECK(trail.point_count() == 0); // the renderer can now sleep
    CHECK(publisher.observe(150, 100, 200000));
    CHECK(queue.pop(sample) && sample.x == 100 && sample.y == 100 && sample.qpc > 1000 && sample.qpc < 200000);
    trail.add({{sample.x, sample.y}, sample.qpc / 1000000.0}, config);
    CHECK(queue.pop(sample) && sample.x == 150 && sample.qpc == 200000 && sample.epoch == 7);
    trail.add({{sample.x, sample.y}, sample.qpc / 1000000.0}, config);
    std::vector<ct::Vertex> vertices;
    trail.build(0.2, config, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty()); // even a single raw packet after idle leaves a stroke
    CHECK(!queue.pop(sample));
    publisher.reset(false, 8);
    CHECK(!publisher.observe(160, 100, 210000));
    CHECK(!publisher.click(160, 100, 210000));
    CHECK(!queue.pop(sample));
    publisher.reset(true, 9);
    CHECK(publisher.observe(160, 100, 220000));
    CHECK(queue.pop(sample) && sample.epoch == 9 && sample.x == 160);
    CHECK(!queue.pop(sample));
}
void splines_and_trail() {
    ct::Vec2 a{0, 0}, b{10, 20}, c{20, 20}, d{30, 0};
    auto start = ct::catmull_rom(a, b, c, d, 0);
    auto end = ct::catmull_rom(a, b, c, d, 1);
    auto middle = ct::catmull_rom(a, b, c, d, 0.5f);
    CHECK(close(start.x, b.x) && close(start.y, b.y));
    CHECK(close(end.x, c.x) && close(end.y, c.y));
    CHECK(close(middle.x, 15) && middle.y > 20);
    ct::Config config;
    config.mode = ct::TrailMode::Ribbon;
    config.fade_duration_ms = 1500; config.speed_sensitivity = 1; config.glow_enabled = true;
    ct::TrailModel trail;
    trail.add({{100, 100}, 0.0}, config);
    trail.add({{300, 100}, 0.02}, config);
    std::vector<ct::Vertex> fresh, stationary;
    ct::DesktopBounds bounds{0, 0, 1920, 1080};
    trail.build(0.02, config, bounds, fresh);
    CHECK(fresh.size() > 300);  // a 200 px flick is subdivided, not a single polygon.
    if (!fresh.empty()) CHECK(fresh.back().opacity > 0);
    trail.build(0.13, config, bounds, stationary);
    CHECK(!stationary.empty());
    if (!stationary.empty()) CHECK(stationary.back().opacity < 0.0001f);  // stationary tip tapers away
    ct::TrailModel slow_ribbon, fast_ribbon;
    slow_ribbon.add({{100, 100}, 0}, config);
    slow_ribbon.add({{110, 100}, 0.05}, config);
    fast_ribbon.add({{100, 100}, 0}, config);
    fast_ribbon.add({{110, 100}, 0.01}, config);
    std::vector<ct::Vertex> slow_vertices, fast_vertices;
    slow_ribbon.build(0.05, config, bounds, slow_vertices);
    fast_ribbon.build(0.01, config, bounds, fast_vertices);
    CHECK(slow_vertices.size() >= 6 && fast_vertices.size() >= 6);
    auto tip_width = [](const std::vector<ct::Vertex>& v) {
        const auto& a = v[v.size() - 4]; const auto& b = v[v.size() - 1];
        return std::hypot(a.x - b.x, a.y - b.y);
    };
    if (slow_vertices.size() >= 6 && fast_vertices.size() >= 6) {
        CHECK(tip_width(fast_vertices) > tip_width(slow_vertices) * 4.8f);
        CHECK(tip_width(fast_vertices) < tip_width(slow_vertices) * 5.2f);
    }
    for (const auto& v : fresh) {
        CHECK(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.opacity));
        CHECK(v.kind == 0 && v.opacity >= 0 && v.opacity <= 1);
    }
    // Warp detection breaks the stroke instead of spanning an entire desktop.
    trail.add({{10000, 100}, 0.03}, config);
    trail.build(0.03, config, bounds, fresh);
    for (const auto& v : fresh) CHECK(v.x < 500);
    trail.add({{std::numeric_limits<float>::quiet_NaN(), 0}, 0.04}, config);
    std::size_t before = trail.point_count();
    trail.add({{0, 0}, 0.01}, config); // out-of-order sample
    CHECK(trail.point_count() == before);
    trail.update(2.0, config);
    trail.build(2.0, config, bounds, fresh);
    CHECK(trail.point_count() == 0 && fresh.empty());

    ct::TrailModel negative;
    negative.add({{-900, -200}, 1.0}, config);
    negative.add({{-800, -200}, 1.01}, config);
    negative.build(1.01, config, {-1000, -300, 1920, 1080}, fresh);
    CHECK(!fresh.empty());
    for (const auto& v : fresh) CHECK(v.x >= 90 && v.x <= 210 && v.y > 0);
}
void accessibility_and_length() {
    ct::Config c;
    c.mode = ct::TrailMode::Ribbon; c.fade_duration_ms = 1500; c.max_trail_length_px = 200;
    ct::TrailModel trail;
    trail.add({{0, 100}, 0}, c);
    trail.add({{600, 100}, 0.01}, c);
    std::vector<ct::Vertex> vertices;
    trail.build(0.01, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty());
    for (const auto& v : vertices) CHECK(v.x >= 399.9f && v.x <= 600.1f);
    c.max_trail_length_px = 100;
    trail.update(0.01, c); // shrinking the setting trims an existing trail immediately
    trail.build(0.01, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty());
    for (const auto& v : vertices) CHECK(v.x >= 499.9f && v.x <= 600.1f);

    c.max_trail_length_px = 10000; c.glow_enabled = true;
    ct::TrailModel glow;
    glow.add({{100, 100}, 0}, c); glow.add({{200, 100}, 0.01}, c);
    std::vector<ct::Vertex> with_glow, without_glow;
    glow.build(0.01, c, {0, 0, 1920, 1080}, with_glow);
    c.glow_enabled = false;
    glow.build(0.01, c, {0, 0, 1920, 1080}, without_glow);
    CHECK(with_glow.size() == without_glow.size() && with_glow.size() >= 6);
    if (with_glow.size() >= 6 && with_glow.size() == without_glow.size())
        CHECK(std::abs(with_glow.back().y - 100) > std::abs(without_glow.back().y - 100));

    c.mode = ct::TrailMode::Sparks; c.sparks_enabled = true; c.max_trail_length_px = 100;
    ct::TrailModel sparks;
    sparks.add({{0, 100}, 0}, c); sparks.add({{500, 100}, 0.01}, c);
    CHECK(sparks.particle_count() > 0);
    sparks.build(0.01, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty());
    for (std::size_t i = 0; i + 1 < vertices.size(); i += 6) {
        const float center_x = (vertices[i].x + vertices[i + 1].x) / 2;
        CHECK(center_x >= 399.9f && center_x <= 500.1f);
    }
    c.sparks_enabled = false;
    sparks.update(0.01, c);
    CHECK(sparks.particle_count() == 0);
    sparks.build(0.01, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty()); // sparks-only mode falls back to a ribbon
    for (const auto& v : vertices) CHECK(v.kind == 0);
}
void trail_styles_and_motion() {
    ct::Config c;
    c.mode = ct::TrailMode::Dotted; c.fade_duration_ms = 1500; c.max_trail_length_px = 10000;
    c.glow_enabled = false; c.speed_sensitivity = 0; c.particle_size_px = 6; c.particle_spacing_px = 20;
    ct::TrailModel dotted;
    dotted.add({{0, 100}, 0}, c); dotted.add({{100, 100}, 0.01}, c);
    std::vector<ct::Vertex> dense, sparse, large, faded;
    const ct::DesktopBounds bounds{0, 0, 1920, 1080};
    dotted.build(0.01, c, bounds, dense);
    CHECK(dense.size() == 6 * 6);
    for (std::size_t i = 0; i + 1 < dense.size(); i += 6) {
        const float center = (dense[i].x + dense[i + 1].x) / 2;
        CHECK(close(center, 20.0f * static_cast<float>(i / 6)));
        CHECK(dense[i].kind == 2 && close(dense[i + 1].x - dense[i].x, 6));
    }
    c.particle_spacing_px = 40;
    dotted.build(0.01, c, bounds, sparse);
    CHECK(sparse.size() == 3 * 6);
    c.particle_spacing_px = 20; c.particle_size_px = 12;
    dotted.build(0.01, c, bounds, large);
    CHECK(large.size() == dense.size());
    if (large.size() >= 2) CHECK(close(large[1].x - large[0].x, 12));
    dotted.build(1.0, c, bounds, faded);
    CHECK(faded.size() == large.size());
    if (!faded.empty()) CHECK(faded.back().opacity < large.back().opacity);

    // Dot placement is independent of how many raw packets described the path.
    ct::TrailModel subdivided;
    for (int i = 0; i <= 10; ++i) subdivided.add({{static_cast<float>(i * 10), 100}, i * 0.001}, c);
    std::vector<ct::Vertex> segmented;
    subdivided.build(0.01, c, bounds, segmented);
    CHECK(segmented.size() == large.size());
    for (std::size_t i = 0; i < segmented.size() && i < large.size(); ++i) CHECK(close(segmented[i].x, large[i].x));

    // Spatial trimming and cursor warps must not leave a bridge of dots.
    c.max_trail_length_px = 100;
    ct::TrailModel clipped;
    clipped.add({{0, 100}, 0}, c); clipped.add({{300, 100}, 0.01}, c);
    clipped.build(0.01, c, bounds, segmented);
    CHECK(!segmented.empty());
    for (std::size_t i = 0; i + 1 < segmented.size(); i += 6)
        CHECK((segmented[i].x + segmented[i + 1].x) / 2 >= 200);
    c.max_trail_length_px = 10000;
    clipped.add({{10000, 100}, 0.02}, c); clipped.add({{10060, 100}, 0.03}, c);
    clipped.build(0.03, c, bounds, segmented);
    for (std::size_t i = 0; i + 1 < segmented.size(); i += 6) {
        const float center = (segmented[i].x + segmented[i + 1].x) / 2;
        CHECK(center <= 300 || center >= 10000);
    }

    // Zero sensitivity yields the same width for slow and fast motion. At the
    // legacy default the ribbon responds to speed, and high sensitivity amplifies it.
    c.mode = ct::TrailMode::Ribbon; c.max_thickness_px = 10;
    ct::TrailModel slow, fast;
    slow.add({{0, 100}, 0}, c); slow.add({{10, 100}, 0.05}, c);
    fast.add({{0, 100}, 0}, c); fast.add({{10, 100}, 0.01}, c);
    auto tip_width = [](const std::vector<ct::Vertex>& v) {
        return v.size() < 6 ? 0.0f : std::hypot(v[v.size() - 4].x - v.back().x, v[v.size() - 4].y - v.back().y);
    };
    std::vector<ct::Vertex> sv, fv;
    slow.build(0.05, c, bounds, sv); fast.build(0.01, c, bounds, fv);
    CHECK(tip_width(sv) > 0 && close(tip_width(sv), tip_width(fv)));
    c.speed_sensitivity = 1;
    slow.build(0.05, c, bounds, sv); fast.build(0.01, c, bounds, fv);
    const float ratio = tip_width(fv) / tip_width(sv);
    CHECK(ratio > 4.8f && ratio < 5.2f);
    c.speed_sensitivity = 2;
    slow.build(0.05, c, bounds, sv); fast.build(0.01, c, bounds, fv);
    CHECK(tip_width(fv) / tip_width(sv) > ratio * 4.5f);

    // Each style emits its intended shader primitive, and ages out to idle.
    for (int i = 0; i < ct::kTrailModeCount; ++i) {
        ct::Config style; style.mode = static_cast<ct::TrailMode>(i); style.fade_duration_ms = 1000;
        style.sparks_enabled = true;
        ct::TrailModel model;
        model.add({{0, 100}, 0}, style); model.add({{200, 100}, 0.01}, style);
        std::vector<ct::Vertex> v;
        model.build(0.01, style, bounds, v);
        if (style.mode == ct::TrailMode::None) CHECK(v.empty()); else CHECK(!v.empty());
        auto has = [&](float kind) {
            for (const auto& vertex : v) if (vertex.kind == kind) return true;
            return false;
        };
        switch (style.mode) {
            case ct::TrailMode::Ribbon: CHECK(has(0)); break;
            case ct::TrailMode::Sparks: CHECK(has(1) && !has(0)); break;
            case ct::TrailMode::Hybrid: CHECK(has(0) && has(1)); break;
            case ct::TrailMode::Dotted: case ct::TrailMode::Orbit: CHECK(has(2)); break;
            case ct::TrailMode::Comet: CHECK(has(0) && has(6)); break;
            case ct::TrailMode::Neon: CHECK(has(0)); break;
            case ct::TrailMode::Ink: CHECK(has(4)); break;
            case ct::TrailMode::Pixel: CHECK(has(3)); break;
            case ct::TrailMode::Sparkle: CHECK(has(1) && !has(0)); break;
            case ct::TrailMode::None: CHECK(v.empty()); break;
        }
        for (const auto& vertex : v)
            CHECK(std::isfinite(vertex.x) && std::isfinite(vertex.y) && vertex.opacity >= 0 && vertex.opacity <= 1);
        model.update(2.0, style); model.build(2.0, style, bounds, v);
        CHECK(v.empty());
    }
    c.mode = ct::TrailMode::Sparkle; c.sparks_enabled = false;
    ct::TrailModel safe;
    safe.add({{0, 100}, 0}, c); safe.add({{200, 100}, 0.01}, c);
    safe.build(0.01, c, bounds, dense);
    CHECK(!dense.empty());
    for (const auto& v : dense) CHECK(v.kind == 0); // accessibility fallback
    c.mode = ct::TrailMode::Dotted;
    safe.build(0.01, c, bounds, dense);
    CHECK(!dense.empty());
    for (const auto& v : dense) CHECK(v.kind == 2); // dots are not sparks
}

void short_strokes_and_fade_continuity() {
    ct::Config c;
    c.fade_duration_ms = 1000; c.max_trail_length_px = 10000;
    c.particle_spacing_px = 40; c.speed_sensitivity = 0; c.glow_enabled = false; c.sparks_enabled = true;
    const ct::DesktopBounds bounds{0, 0, 1920, 1080};
    const ct::TrailMode styles[] = {ct::TrailMode::Dotted, ct::TrailMode::Pixel, ct::TrailMode::Sparkle};
    std::vector<ct::Vertex> vertices, faded;
    auto center_x = [](const std::vector<ct::Vertex>& v, std::size_t i) {
        return (v[i].x + v[i + 1].x) / 2;
    };
    for (ct::TrailMode style : styles) {
        c.mode = style;
        ct::TrailModel short_stroke;
        short_stroke.add({{0, 100}, 0}, c);
        short_stroke.build(0, c, bounds, vertices);
        CHECK(vertices.empty()); // registering an anchor is not movement
        short_stroke.add({{10, 100}, 0.01}, c); // shorter than even one spacing interval
        short_stroke.build(0.01, c, bounds, vertices);
        CHECK(vertices.size() == 6);
        if (vertices.size() >= 2) CHECK(close(center_x(vertices, 0), 0));
        short_stroke.update(0.5, c);
        short_stroke.build(0.5, c, bounds, faded);
        CHECK(faded.size() == 6);
        if (!vertices.empty() && !faded.empty()) CHECK(faded[0].opacity < vertices[0].opacity);
        short_stroke.update(2.0, c);
        short_stroke.build(2.0, c, bounds, faded);
        CHECK(faded.empty());
    }

    // A pause begins a separate stroke with its own evenly spaced marks.
    c.mode = ct::TrailMode::Dotted;
    ct::TrailModel restarted;
    restarted.add({{0, 100}, 0}, c); restarted.add({{10, 100}, 0.01}, c);
    restarted.add({{15, 100}, 0.3}, c);
    restarted.build(0.3, c, bounds, vertices);
    CHECK(vertices.size() == 12);
    if (vertices.size() == 12) {
        CHECK(close(center_x(vertices, 0), 0));
        CHECK(close(center_x(vertices, 6), 10));
    }

    // An expired first sample must not remove newer marks between it and the
    // next still-live sample, even when the input polling interval is long.
    c.particle_spacing_px = 20;
    for (ct::TrailMode style : {ct::TrailMode::Dotted, ct::TrailMode::Pixel}) {
        c.mode = style;
        ct::TrailModel trail;
        trail.add({{0, 100}, 0}, c); trail.add({{100, 100}, 0.08}, c);
        trail.update(1.025, c);
        trail.build(1.025, c, bounds, vertices);
        CHECK(vertices.size() == 4 * 6);
        for (std::size_t i = 0; i + 1 < vertices.size(); i += 6) {
            CHECK(close(center_x(vertices, i), 40.0f + 20.0f * static_cast<float>(i / 6)));
            CHECK(vertices[i].opacity > 0 && vertices[i].opacity < 0.02f);
        }
        trail.update(1.081, c);
        trail.build(1.081, c, bounds, vertices);
        CHECK(vertices.empty());
    }

    // The same time clipping keeps a fading ribbon from disappearing early.
    c.mode = ct::TrailMode::Ribbon;
    ct::TrailModel ribbon;
    ribbon.add({{0, 100}, 0}, c); ribbon.add({{100, 100}, 0.08}, c);
    ribbon.update(1.025, c);
    ribbon.build(1.025, c, bounds, vertices);
    CHECK(!vertices.empty());
    ribbon.update(1.081, c);
    ribbon.build(1.081, c, bounds, vertices);
    CHECK(vertices.empty());
}

void stroke_spacing_and_clipping() {
    ct::Config c;
    c.fade_duration_ms = 1500; c.max_trail_length_px = 10000; c.particle_spacing_px = 20;
    c.speed_sensitivity = 0; c.glow_enabled = false; c.sparks_enabled = true;
    const ct::DesktopBounds bounds{0, 0, 1920, 1080};
    std::vector<ct::Vertex> single_vertices, many_vertices;
    auto center_x = [](const std::vector<ct::Vertex>& v, std::size_t i) {
        return (v[i].x + v[i + 1].x) / 2;
    };
    // Even at grid boundaries, packet subdivision must neither duplicate nor
    // shift marks. The first mark is anchored to the start of the stroke.
    for (ct::TrailMode style : {ct::TrailMode::Dotted, ct::TrailMode::Pixel, ct::TrailMode::Sparkle}) {
        c.mode = style;
        ct::TrailModel single, many;
        single.add({{0, 100}, 0}, c); single.add({{200, 100}, 0.02}, c);
        for (int i = 0; i <= 200; ++i)
            many.add({{static_cast<float>(i), 100}, i * 0.0001}, c);
        single.build(0.02, c, bounds, single_vertices);
        many.build(0.02, c, bounds, many_vertices);
        const std::size_t expected = style == ct::TrailMode::Sparkle ? 3 : 11;
        CHECK(single_vertices.size() == expected * 6);
        CHECK(single_vertices.size() == many_vertices.size());
        for (std::size_t i = 0; i < single_vertices.size() && i < many_vertices.size(); ++i) {
            CHECK(close(single_vertices[i].x, many_vertices[i].x));
            CHECK(close(single_vertices[i].y, many_vertices[i].y));
            CHECK(close(single_vertices[i].opacity, many_vertices[i].opacity));
            CHECK(single_vertices[i].kind == many_vertices[i].kind);
        }
    }

    // The new stroke starts a fresh grid after a pause or a cursor warp.
    c.mode = ct::TrailMode::Dotted; c.particle_spacing_px = 40;
    ct::TrailModel restarts;
    restarts.add({{0, 100}, 0}, c); restarts.add({{10, 100}, 0.01}, c);
    restarts.add({{110, 100}, 0.3}, c);
    restarts.add({{10000, 100}, 0.31}, c); restarts.add({{10085, 100}, 0.32}, c);
    restarts.build(0.32, c, bounds, single_vertices);
    const float centers[] = {0, 10, 50, 90, 10000, 10040, 10080};
    CHECK(single_vertices.size() == std::size(centers) * 6);
    for (std::size_t i = 0; i < std::size(centers) && i * 6 + 1 < single_vertices.size(); ++i)
        CHECK(close(center_x(single_vertices, i * 6), centers[i]));

    // Shortening the path or changing spacing retains the original stroke grid.
    c.max_trail_length_px = 100;
    ct::TrailModel clipped;
    clipped.add({{0, 100}, 0}, c); clipped.add({{300, 100}, 0.01}, c);
    clipped.build(0.01, c, bounds, single_vertices);
    CHECK(single_vertices.size() == 3 * 6);
    for (std::size_t i = 0; i + 1 < single_vertices.size(); i += 6)
        CHECK(close(center_x(single_vertices, i), 200.0f + 40.0f * static_cast<float>(i / 6)));
    c.particle_spacing_px = 30;
    clipped.build(0.01, c, bounds, single_vertices);
    CHECK(single_vertices.size() == 4 * 6);
    for (std::size_t i = 0; i + 1 < single_vertices.size(); i += 6)
        CHECK(close(center_x(single_vertices, i), 210.0f + 30.0f * static_cast<float>(i / 6)));

    // Repeated frame updates and a single update clip the same portion of the
    // path. Clipping must never connect across an expired stroke/warp boundary.
    c.fade_duration_ms = 1000; c.max_trail_length_px = 10000; c.particle_spacing_px = 20;
    ct::TrailModel once, repeated;
    once.add({{0, 100}, 0}, c); once.add({{100, 100}, 0.08}, c);
    repeated.add({{0, 100}, 0}, c); repeated.add({{100, 100}, 0.08}, c);
    once.update(1.025, c);
    for (int i = 1; i <= 25; ++i) repeated.update(1.0 + i * 0.001, c);
    once.build(1.025, c, bounds, single_vertices);
    repeated.build(1.025, c, bounds, many_vertices);
    CHECK(single_vertices.size() == many_vertices.size() && single_vertices.size() == 4 * 6);
    for (std::size_t i = 0; i < single_vertices.size() && i < many_vertices.size(); ++i) {
        CHECK(close(single_vertices[i].x, many_vertices[i].x, 0.001f));
        CHECK(close(single_vertices[i].opacity, many_vertices[i].opacity, 0.0001f));
    }
    ct::TrailModel warp;
    warp.add({{0, 100}, 0}, c); warp.add({{100, 100}, 0.05}, c); warp.add({{10000, 100}, 0.07}, c);
    warp.update(1.06, c);
    warp.build(1.06, c, bounds, single_vertices);
    CHECK(single_vertices.empty());

    // The bounded sprite budget must include one start mark per stroke, not
    // just the maximum spatial length divided by the minimum spacing.
    c.fade_duration_ms = 1500; c.particle_spacing_px = 4;
    ct::TrailModel many_strokes;
    constexpr int stroke_count = 1023;
    double time = 0;
    for (int i = 0; i < stroke_count; ++i) {
        const float start = i % 2 ? 10000.0f : 0.0f;
        many_strokes.add({{start, 100}, time}, c); time += 0.0005;
        many_strokes.add({{start + 8.5f, 100}, time}, c); time += 0.0005;
    }
    many_strokes.update(time, c);
    many_strokes.build(time, c, bounds, single_vertices);
    CHECK(many_strokes.point_count() <= 2048);
    CHECK(single_vertices.size() == static_cast<std::size_t>(stroke_count) * 3 * 6);
    if (single_vertices.size() >= 6) CHECK(close(center_x(single_vertices, single_vertices.size() - 6), 8));
}

void packet_rate_spacing_properties() {
    std::uint32_t random_state = 123456789u;
    auto next = [&] {
        random_state ^= random_state << 13; random_state ^= random_state >> 17; random_state ^= random_state << 5;
        return random_state;
    };
    for (int trial = 0; trial < 2000; ++trial) {
        ct::Config c; c.mode = ct::TrailMode::Dotted; c.fade_duration_ms = 1000; c.speed_sensitivity = 0;
        c.glow_enabled = false; c.max_trail_length_px = 10000; c.particle_spacing_px = 4 + static_cast<int>(next() % 97);
        const float distance = 100.0f + static_cast<float>(next() % 500);
        const int packets = 2 + static_cast<int>(next() % 250);
        ct::TrailModel one_packet, many_packets;
        one_packet.add({{0, 100}, 0}, c); one_packet.add({{distance, 100}, 0.08}, c);
        many_packets.add({{0, 100}, 0}, c);
        for (int i = 1; i <= packets; ++i) {
            const float x = distance * (static_cast<float>(i) / packets);
            many_packets.add({{x, 100}, 0.08 * static_cast<double>(x) / distance}, c);
        }
        const double now = next() % 3 == 0 ? 0.08 : 1.0 + static_cast<double>(next() % 79) / 1000.0;
        one_packet.update(now, c); many_packets.update(now, c);
        std::vector<ct::Vertex> one, many;
        one_packet.build(now, c, {0, 0, 1920, 1080}, one);
        many_packets.build(now, c, {0, 0, 1920, 1080}, many);
        bool equivalent = one.size() == many.size();
        for (std::size_t i = 0; equivalent && i < one.size(); ++i)
            equivalent = close(one[i].x, many[i].x, 0.002f) && close(one[i].opacity, many[i].opacity, 0.0002f);
        if (!equivalent) std::cerr << "Packet-spacing trial " << trial << " failed\n";
        CHECK(equivalent);
    }
}

void pulse_rings() {
    ct::Config c; c.mode = ct::TrailMode::None; c.fade_duration_ms = 1000; c.pulse_rings_enabled = true;
    ct::TrailModel model;
    model.pulse({50, 60}, 1.0, c); // no movement is necessary
    CHECK(model.pulse_count() == 1 && model.point_count() == 0);
    std::vector<ct::Vertex> first, later;
    model.build(1.0, c, {0, 0, 1920, 1080}, first);
    model.build(1.5, c, {0, 0, 1920, 1080}, later);
    CHECK(first.size() == 6 && later.size() == 6);
    if (first.size() >= 2 && later.size() >= 2) {
        CHECK(first[0].kind == 5 && later[0].kind == 5);
        CHECK(later[1].x - later[0].x > first[1].x - first[0].x);
        CHECK(later[0].opacity < first[0].opacity);
    }
    model.update(2.01, c); CHECK(model.pulse_count() == 0);
    for (int i = 0; i < 100; ++i) model.pulse({50, 60}, 3.0, c);
    CHECK(model.pulse_count() <= 64);
    c.pulse_rings_enabled = false;
    model.update(3.0, c); CHECK(model.pulse_count() == 0);
    model.pulse({50, 60}, 3.0, c); CHECK(model.pulse_count() == 0);
    c.pulse_rings_enabled = true;
    model.pulse({50, 60}, 3.0, c); model.clear(); CHECK(model.pulse_count() == 0);
}

void particles() {
    ct::Config c; c.mode = ct::TrailMode::Sparks; c.fade_duration_ms = 1000;
    c.sparks_enabled = true; c.glow_enabled = true; c.speed_sensitivity = 1; c.max_trail_length_px = 1200;
    ct::Config dense_config = c, sparse_config = c;
    dense_config.particle_spacing_px = 4; sparse_config.particle_spacing_px = 100;
    ct::TrailModel dense, sparse;
    dense.add({{0, 0}, 0}, dense_config); dense.add({{100, 0}, 0.01}, dense_config);
    sparse.add({{0, 0}, 0}, sparse_config); sparse.add({{100, 0}, 0.01}, sparse_config);
    CHECK(dense.particle_count() > sparse.particle_count() && sparse.particle_count() > 0);
    ct::TrailModel slow, fast;
    slow.add({{0, 0}, 0}, c); fast.add({{0, 0}, 0}, c);
    for (int i = 1; i <= 100; ++i) {
        slow.add({{static_cast<float>(i), 0}, i * 0.01}, c);
        fast.add({{static_cast<float>(i * 10), 0}, i * 0.01}, c);
    }
    CHECK(fast.particle_count() > slow.particle_count());
    CHECK(fast.particle_count() > 0);
    std::vector<ct::Vertex> vertices;
    fast.build(1.0, c, {0, 0, 1920, 1080}, vertices);
    CHECK(!vertices.empty() && vertices.size() % 6 == 0);
    for (const auto& v : vertices) CHECK(v.kind == 1 && v.opacity >= 0 && v.opacity <= 1);
    // Size and lifetime changes apply to particles already on screen.
    ct::Config thin = c, thick = c;
    thin.max_thickness_px = 2; thick.max_thickness_px = 32;
    std::vector<ct::Vertex> thin_vertices, thick_vertices;
    fast.build(1.0, thin, {0, 0, 1920, 1080}, thin_vertices);
    fast.build(1.0, thick, {0, 0, 1920, 1080}, thick_vertices);
    CHECK(!thin_vertices.empty() && thin_vertices.size() == thick_vertices.size());
    if (thin_vertices.size() >= 2 && thick_vertices.size() >= 2)
        CHECK((thick_vertices[1].x - thick_vertices[0].x) > (thin_vertices[1].x - thin_vertices[0].x) * 10);
    ct::Config small_config = c, large_config = c;
    small_config.particle_size_px = 2; large_config.particle_size_px = 24;
    fast.build(1.0, small_config, {0, 0, 1920, 1080}, thin_vertices);
    fast.build(1.0, large_config, {0, 0, 1920, 1080}, thick_vertices);
    CHECK(thin_vertices.size() == thick_vertices.size() && thin_vertices.size() >= 2);
    if (thin_vertices.size() >= 2 && thick_vertices.size() >= 2)
        CHECK((thick_vertices[1].x - thick_vertices[0].x) > (thin_vertices[1].x - thin_vertices[0].x) * 10);
    c.fade_duration_ms = 100;
    fast.update(1.101, c); // no particle lives longer than the configured duration
    CHECK(fast.particle_count() == 0);
    fast.update(3.0, c);
    fast.build(3.0, c, {0, 0, 1920, 1080}, vertices);
    CHECK(fast.particle_count() == 0 && vertices.empty());
    c.mode = ct::TrailMode::Hybrid;
    ct::TrailModel capped;
    for (int i = 0; i < 4000; ++i) capped.add({{static_cast<float>(i % 2000), static_cast<float>(i / 2000)}, i * 0.001}, c);
    CHECK(capped.point_count() <= 2048 && capped.particle_count() <= 768);
    capped.build(4.0, c, {0, 0, 1920, 1080}, vertices);
    CHECK(vertices.size() <= (30000 - 1 + 768) * 6);
    for (const auto& v : vertices) CHECK(std::isfinite(v.x) && std::isfinite(v.y));
    capped.clear(); CHECK(capped.point_count() == 0 && capped.particle_count() == 0);
}
}  // namespace
int main() {
    configuration(); first_run_trail(); startup_template(); hotkeys(); file_io(); ring(); input_stroke_restart();
    splines_and_trail(); accessibility_and_length(); trail_styles_and_motion();
    short_strokes_and_fade_continuity(); stroke_spacing_and_clipping(); packet_rate_spacing_properties();
    pulse_rings(); particles();
    if (failures) { std::cerr << failures << " check(s) failed\n"; return 1; }
    std::cout << "All CursorTrail core checks passed.\n";
    return 0;
}
