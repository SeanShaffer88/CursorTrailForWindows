#include "config.hpp"
#include "input.hpp"
#include "startup_template.hpp"
#include "trail.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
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
    CHECK(ct::parse_config(ct::serialize_config(defaults), parsed, error));
    CHECK(same_config(defaults, parsed));
    CHECK(ct::parse_config("{}", parsed, error));
    CHECK(same_config(defaults, parsed));
    // Old and partial configurations inherit every omitted field's default.
    CHECK(ct::parse_config(R"({"mode":"Ribbon","glow_enabled":false})", parsed, error));
    ct::Config partial = defaults; partial.mode = ct::TrailMode::Ribbon; partial.glow_enabled = false;
    CHECK(same_config(partial, parsed));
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
    ct::Config reduced; reduced.enabled = false; reduced.toggle_hotkey = "Shift+F5"; reduced.pulse_rings_enabled = true;
    const auto color = reduced.primary;
    ct::apply_preset(reduced, ct::Preset::ReducedEffects);
    CHECK(reduced.mode == ct::TrailMode::Ribbon && !reduced.glow_enabled && !reduced.sparks_enabled);
    CHECK(!reduced.pulse_rings_enabled && reduced.speed_sensitivity == 0);
    CHECK(reduced.fade_duration_ms == 150 && reduced.max_trail_length_px == 300);
    CHECK(!reduced.enabled && reduced.toggle_hotkey == "Shift+F5" && reduced.primary == color);
    CHECK(ct::parse_config(ct::serialize_config(reduced), parsed, error));
    CHECK(same_config(reduced, parsed));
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
    config.fade_duration_ms = 1500;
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

    c.max_trail_length_px = 10000;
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
    CHECK(dense.size() == 5 * 6);
    for (std::size_t i = 0; i + 1 < dense.size(); i += 6) {
        const float center = (dense[i].x + dense[i + 1].x) / 2;
        CHECK(close(center, 20.0f * static_cast<float>(i / 6 + 1)));
        CHECK(dense[i].kind == 2 && close(dense[i + 1].x - dense[i].x, 6));
    }
    c.particle_spacing_px = 40;
    dotted.build(0.01, c, bounds, sparse);
    CHECK(sparse.size() == 2 * 6);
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
    configuration(); startup_template(); hotkeys(); file_io(); ring(); input_stroke_restart(); splines_and_trail(); accessibility_and_length(); trail_styles_and_motion(); pulse_rings(); particles();
    if (failures) { std::cerr << failures << " check(s) failed\n"; return 1; }
    std::cout << "All CursorTrail core checks passed.\n";
    return 0;
}
