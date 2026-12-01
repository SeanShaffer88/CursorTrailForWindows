#include "trail.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ct {
namespace {
constexpr std::size_t kMaxPoints = 2048;
constexpr std::size_t kMaxParticles = 768;
constexpr std::size_t kMaxRings = 64;
constexpr std::size_t kMaxCenters = 30000;
// 10,000 px at 4 px spacing plus a mark per retained stroke remains bounded.
constexpr std::size_t kMaxPathSprites = 4096;

Vec2 vec_add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 mul(Vec2 a, float s) { return {a.x * s, a.y * s}; }
float length(Vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
float unit(float value) { return std::clamp(value, 0.0f, 1.0f); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
Vec2 mix(Vec2 a, Vec2 b, float t) { return vec_add(a, mul(sub(b, a), t)); }
float speed_scale(float speed, float sensitivity) {
    const float v = unit(speed / 1100.0f);
    const float s = std::clamp(sensitivity, 0.0f, 2.0f);
    // 1 preserves the original response; 0 makes width/brightness independent
    // of speed, while values above 1 accentuate the contrast.
    return s <= 1.0f ? mix(0.65f, v, s) : std::pow(v, s);
}

void triangle(std::vector<Vertex>& out, const Vertex& a, const Vertex& b, const Vertex& c) {
    out.push_back(a); out.push_back(b); out.push_back(c);
}
void quad(std::vector<Vertex>& out, const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d) {
    triangle(out, a, b, c); triangle(out, c, b, d);
}
}  // namespace

Vec2 catmull_rom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t) {
    const float t2 = t * t, t3 = t2 * t;
    auto component = [=](float a, float b, float c, float d) {
        return 0.5f * ((2 * b) + (-a + c) * t + (2 * a - 5 * b + 4 * c - d) * t2 +
                       (-a + 3 * b - 3 * c + d) * t3);
    };
    return {component(p0.x, p1.x, p2.x, p3.x), component(p0.y, p1.y, p2.y, p3.y)};
}

float TrailModel::random_unit() {
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<float>(random_ & 0x00ffffffu) / 16777215.0f;
}

void TrailModel::clear() {
    points_.clear(); particles_.clear(); rings_.clear(); path_distance_ = 0; emission_ = 0;
}

void TrailModel::emit(Vec2 from, Vec2 to, double time, float speed, double path_start, const Config& config) {
    if ((config.mode != TrailMode::Sparks && config.mode != TrailMode::Hybrid) || !config.sparks_enabled) {
        emission_ = 0; return;
    }
    Vec2 delta = sub(to, from);
    float distance = length(delta);
    if (distance < 0.001f) return;
    const float scale = speed_scale(speed, config.speed_sensitivity);
    // A constant spatial density makes particles per second proportional to
    // cursor speed, and naturally emits nothing while stationary.
    const float density = 16.0f / static_cast<float>(std::clamp(config.particle_spacing_px, 4, 100));
    emission_ += distance * (config.mode == TrailMode::Sparks ? 0.10f : 0.065f) * density;
    const int count = std::min(24, static_cast<int>(emission_));
    // Do not retain an unbounded backlog after an exceptionally long movement.
    emission_ = std::min(emission_ - count, 1.0f);
    Vec2 direction = mul(delta, 1.0f / distance);
    for (int i = 0; i < count && particles_.size() < kMaxParticles; ++i) {
        const float t = (i + random_unit()) / std::max(1, count);
        const float backward = 15.0f + std::min(speed, 1600.0f) * 0.07f;
        Vec2 velocity{-direction.x * backward + (random_unit() - 0.5f) * 75.0f,
                      -direction.y * backward + (random_unit() - 0.5f) * 75.0f - 20.0f};
        float life_scale = 0.55f + random_unit() * 0.45f;
        float size_scale = (0.25f + random_unit() * 0.32f) * scale;
        particles_.push_back({mix(from, to, t), velocity, time, life_scale, size_scale,
                              0.55f + random_unit() * 0.45f, path_start + distance * t});
    }
}

void TrailModel::add(TrailSample sample, const Config& config) {
    if (!std::isfinite(sample.position.x) || !std::isfinite(sample.position.y) || !std::isfinite(sample.seconds)) return;
    if (points_.empty()) {
        points_.push_back({sample.position, sample.seconds, 0, true, path_distance_, path_distance_});
        return;
    }
    Point previous = points_.back();
    double dt = sample.seconds - previous.time;
    if (dt <= 0) return;
    float distance = length(sub(sample.position, previous.pos));
    if (distance < 0.01f) return;
    // A large cursor warp is not a physical flick and should not draw across the desktop.
    if (distance > 4096.0f) {
        points_.push_back({sample.position, sample.seconds, 0, true, path_distance_, path_distance_});
        emission_ = 0;
    } else {
        // A fresh stroke after a pause begins at the last known cursor position without
        // connecting to the old, still-fading stroke.
        if (dt > 0.10) {
            previous = {previous.pos, sample.seconds - std::min(1.0 / 120.0, dt / 2), 0, true,
                        path_distance_, path_distance_};
            points_.push_back(previous);
            dt = sample.seconds - previous.time;
            emission_ = 0;
        }
        const float instantaneous = std::min(6000.0f, distance / static_cast<float>(std::max(dt, 0.0001)));
        const float smoothed = std::min(6000.0f, previous.speed * 0.25f + instantaneous * 0.75f);
        const double path_start = path_distance_;
        path_distance_ += distance;
        points_.push_back({sample.position, sample.seconds, smoothed, false, path_distance_, previous.stroke_start_distance});
        emit(previous.pos, sample.position, sample.seconds, smoothed, path_start, config);
    }
    while (points_.size() > kMaxPoints) points_.pop_front();
    if (!points_.empty()) points_.front().break_before = true;
    trim_length(config);
}

void TrailModel::trim_length(const Config& config) {
    const double cutoff = path_distance_ - std::clamp(config.max_trail_length_px, kMinTrailLengthPx, kMaxTrailLengthPx);
    if (cutoff <= 0) return;
    while (points_.size() > 1 && points_[1].path_distance <= cutoff) points_.pop_front();
    if (points_.size() > 1 && points_.front().path_distance < cutoff && !points_[1].break_before) {
        Point& start = points_.front();
        const Point& end = points_[1];
        const double span = end.path_distance - start.path_distance;
        if (span > 0) {
            const float t = static_cast<float>((cutoff - start.path_distance) / span);
            start.pos = mix(start.pos, end.pos, t);
            start.time += (end.time - start.time) * t;
            start.speed = mix(start.speed, end.speed, t);
            start.path_distance = cutoff;
        }
    }
    if (!points_.empty()) points_.front().break_before = true;
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [=](const Particle& p) {
        return p.path_distance < cutoff;
    }), particles_.end());
}

void TrailModel::pulse(Vec2 position, double time, const Config& config) {
    if (!config.pulse_rings_enabled || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(time)) return;
    if (rings_.size() == kMaxRings) rings_.erase(rings_.begin());
    rings_.push_back({position, time});
}

void TrailModel::update(double now, const Config& config) {
    const double lifetime = std::clamp(config.fade_duration_ms, 100, 1500) / 1000.0;
    const double cutoff = now - lifetime;
    while (points_.size() > 1 && points_[1].time <= cutoff) points_.pop_front();
    if (!points_.empty() && points_.front().time <= cutoff) {
        if (points_.size() > 1 && !points_[1].break_before && points_[1].time > points_.front().time) {
            // Keep the live part of a segment when its first sample expires.
            // Otherwise newer marks and ribbon geometry vanish with that sample.
            Point& start = points_.front();
            const Point& end = points_[1];
            const double fraction = std::clamp((cutoff - start.time) / (end.time - start.time), 0.0, 1.0);
            const float t = static_cast<float>(fraction);
            start.pos = mix(start.pos, end.pos, t);
            start.speed = mix(start.speed, end.speed, t);
            start.path_distance += (end.path_distance - start.path_distance) * fraction;
            start.time = cutoff;
        } else {
            points_.pop_front();
        }
    }
    if (!points_.empty()) points_.front().break_before = true;
    if (!config.sparks_enabled) { particles_.clear(); emission_ = 0; }
    else particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [=](const Particle& p) {
        return now - p.born >= lifetime * p.life_scale;
    }), particles_.end());
    if (!config.pulse_rings_enabled) rings_.clear();
    else rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [=](const Ring& r) {
        return now - r.born >= lifetime;
    }), rings_.end());
    trim_length(config); // applies a shorter limit immediately, even without new input
}

void TrailModel::build(double now, const Config& config, DesktopBounds bounds, std::vector<Vertex>& out) const {
    out.clear();
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const float lifetime = static_cast<float>(std::clamp(config.fade_duration_ms, 100, 1500)) / 1000.0f;
    const float thickness = std::clamp(config.max_thickness_px, 2.0f, 32.0f);
    const float size = static_cast<float>(std::clamp(config.particle_size_px, 2, 32));
    const float glow = config.glow_enabled ? std::clamp(config.glow_intensity, 0.0f, 2.0f) : 0.0f;
    auto sprite = [&](Vec2 center, float radius, float opacity, float kind) {
        if (radius <= 0 || opacity <= 0.0001f) return;
        center.x -= bounds.x; center.y -= bounds.y;
        auto vertex = [&](float x, float y, float u, float v) { return Vertex{x, y, u, v, unit(opacity), kind}; };
        quad(out, vertex(center.x - radius, center.y - radius, -1, -1),
             vertex(center.x + radius, center.y - radius, 1, -1),
             vertex(center.x - radius, center.y + radius, -1, 1),
             vertex(center.x + radius, center.y + radius, 1, 1));
    };

    // Sparks and Sparkle fall back to a ribbon when the accessibility switch is off.
    const bool fallback = !config.sparks_enabled && (config.mode == TrailMode::Sparks || config.mode == TrailMode::Sparkle);
    const bool band = fallback || config.mode == TrailMode::Ribbon || config.mode == TrailMode::Hybrid ||
                      config.mode == TrailMode::Comet || config.mode == TrailMode::Neon || config.mode == TrailMode::Ink;
    if (band && points_.size() >= 2) {
        struct Center { Vec2 pos; float radius, opacity; bool start; };
        std::vector<Center> centers;
        centers.reserve(std::min(kMaxCenters, points_.size() * 4));
        for (std::size_t i = 0; i + 1 < points_.size() && centers.size() < kMaxCenters; ++i) {
            const Point& p1 = points_[i];
            const Point& p2 = points_[i + 1];
            if (p2.break_before) continue;
            const Point& p0 = (i > 0 && !p1.break_before) ? points_[i - 1] : p1;
            const Point& p3 = (i + 2 < points_.size() && !points_[i + 2].break_before) ? points_[i + 2] : p2;
            const int steps = std::clamp(static_cast<int>(std::ceil(length(sub(p2.pos, p1.pos)) / 3.0f)), 1, 512);
            bool new_stroke = centers.empty() || p1.break_before;
            for (int step = new_stroke ? 0 : 1; step <= steps && centers.size() < kMaxCenters; ++step) {
                float t = static_cast<float>(step) / steps;
                double time = p1.time + (p2.time - p1.time) * t;
                float age = static_cast<float>(std::max(0.0, now - time));
                float fade = std::pow(unit(1.0f - age / lifetime), 1.35f);
                float velocity = speed_scale(mix(p1.speed, p2.speed, t), config.speed_sensitivity);
                float tip = 1.0f;
                if (i + 2 == points_.size()) {
                    float stationary = unit(1.0f - static_cast<float>(std::max(0.0, now - p2.time)) / 0.09f);
                    tip = mix(1.0f, stationary, t);
                }
                float radius = thickness * 0.5f * velocity * fade * tip * (1.0f + 2.2f * glow);
                float opacity = fade * std::sqrt(velocity) * tip;
                if (!fallback && config.mode == TrailMode::Neon) {
                    radius = thickness * 0.30f * (0.5f + 0.5f * velocity) * tip * (1.0f + 2.2f * glow);
                    opacity = fade * (0.65f + 0.35f * velocity) * tip;
                } else if (!fallback && config.mode == TrailMode::Ink) {
                    radius = thickness * 0.85f * (0.4f + 0.6f * velocity) * fade * tip;
                    opacity = 0.8f * fade * (0.5f + 0.5f * velocity) * tip;
                } else if (!fallback && config.mode == TrailMode::Comet) {
                    radius *= 0.7f;
                }
                centers.push_back({catmull_rom(p0.pos, p1.pos, p2.pos, p3.pos, t), radius, opacity,
                                   new_stroke && step == 0});
            }
        }
        const float kind = !fallback && config.mode == TrailMode::Ink ? 4.0f : 0.0f;
        for (std::size_t i = 1; i < centers.size(); ++i) {
            const Center& a = centers[i - 1];
            const Center& b = centers[i];
            if (b.start || (a.opacity <= 0.0001f && b.opacity <= 0.0001f)) continue;
            auto normal_at = [&](std::size_t index) {
                Vec2 before = (index > 0 && !centers[index].start) ? centers[index - 1].pos : centers[index].pos;
                Vec2 after = (index + 1 < centers.size() && !centers[index + 1].start) ? centers[index + 1].pos : centers[index].pos;
                Vec2 tangent = sub(after, before);
                float distance = length(tangent);
                if (distance < 0.0001f) return Vec2{0, 1};
                return Vec2{-tangent.y / distance, tangent.x / distance};
            };
            Vec2 na = mul(normal_at(i - 1), a.radius);
            Vec2 nb = mul(normal_at(i), b.radius);
            auto vert = [&](Vec2 pos, float v, float opacity) {
                return Vertex{pos.x - bounds.x, pos.y - bounds.y, 0, v, opacity, kind};
            };
            quad(out, vert(vec_add(a.pos, na), -1, a.opacity), vert(sub(a.pos, na), 1, a.opacity),
                 vert(vec_add(b.pos, nb), -1, b.opacity), vert(sub(b.pos, nb), 1, b.opacity));
        }
    }

    // Each stroke has its own distance grid. Its first mark appears as soon as
    // movement begins, and later marks stay stable across raw-input packet rates.
    const bool path_sprites = config.mode == TrailMode::Dotted || config.mode == TrailMode::Pixel ||
                              (config.mode == TrailMode::Sparkle && config.sparks_enabled);
    if (path_sprites) {
        const float spacing = static_cast<float>(std::clamp(config.particle_spacing_px, 4, 100)) *
                              (config.mode == TrailMode::Sparkle ? 4.0f : 1.0f);
        const float kind = config.mode == TrailMode::Dotted ? 2.0f : config.mode == TrailMode::Pixel ? 3.0f : 1.0f;
        auto mark = [&](const Point& a, const Point& b, float t) {
            const float age = static_cast<float>(std::max(0.0, now - (a.time + (b.time - a.time) * t)));
            const float fade = std::pow(unit(1.0f - age / lifetime), 1.35f);
            const float velocity = speed_scale(mix(a.speed, b.speed, t), config.speed_sensitivity);
            float radius = size * 0.5f;
            if (kind == 2.0f) radius *= 1.0f + glow * 0.6f;
            if (kind == 1.0f) radius *= 1.2f + glow * 0.5f;
            sprite(mix(a.pos, b.pos, t), radius, fade * (0.55f + 0.45f * velocity), kind);
        };
        std::size_t count = 0;
        for (std::size_t i = 0; i + 1 < points_.size() && count < kMaxPathSprites; ++i) {
            const Point& a = points_[i]; const Point& b = points_[i + 1];
            const double span = b.path_distance - a.path_distance;
            if (b.break_before || span <= 0.0001) continue;
            // Use the same distance tolerance at both ends of a segment. A mark
            // accepted at the previous endpoint must not be emitted a second time.
            constexpr double grid_epsilon = 0.00001;
            const double distance = a.path_distance - a.stroke_start_distance;
            const double phase = distance / spacing;
            if (a.break_before && std::abs(distance - std::round(phase) * spacing) <= grid_epsilon) {
                mark(a, b, 0);
                ++count;
            }
            double grid = a.stroke_start_distance + (std::floor((distance + grid_epsilon) / spacing) + 1.0) * spacing;
            for (; grid <= b.path_distance + grid_epsilon && count < kMaxPathSprites; grid += spacing, ++count) {
                const float t = unit(static_cast<float>((grid - a.path_distance) / span));
                mark(a, b, t);
            }
        }
    }

    if (config.mode == TrailMode::Orbit && !points_.empty()) {
        const Point& tip = points_.back();
        const float fade = unit(1.0f - static_cast<float>(std::max(0.0, now - tip.time)) / lifetime);
        constexpr double tau = 6.283185307179586;
        const float angle = static_cast<float>(std::fmod(now * 2.8, tau));
        const float orbit = 8.0f + size * 1.5f;
        for (int i = 0; i < 3; ++i) {
            const float a = angle + static_cast<float>(i * tau / 3.0);
            sprite({tip.pos.x + std::cos(a) * orbit, tip.pos.y + std::sin(a) * orbit},
                   size * 0.35f * (1.0f + glow * 0.6f), fade * 0.58f, 2.0f);
        }
    }
    if (config.mode == TrailMode::Comet && !points_.empty()) {
        const Point& tip = points_.back();
        const float fade = unit(1.0f - static_cast<float>(std::max(0.0, now - tip.time)) / lifetime);
        sprite(tip.pos, std::max(size, thickness * 0.65f) * (1.0f + glow * 0.5f), fade, 6.0f);
    }
    if ((config.mode == TrailMode::Sparks || config.mode == TrailMode::Hybrid) && config.sparks_enabled) {
        // Analytic drag and gravity: the result is independent of frame rate.
        constexpr float drag = 3.2f, gravity = 90.0f;
        for (const Particle& p : particles_) {
            float age = static_cast<float>(std::max(0.0, now - p.born));
            float life = lifetime * p.life_scale;
            if (age >= life || life <= 0) continue;
            float travel = (1.0f - std::exp(-drag * age)) / drag;
            Vec2 center = vec_add(p.origin, mul(p.velocity, travel));
            center.y += gravity * (age / drag - travel / drag);
            float fade = unit(1.0f - age / life);
            float opacity = p.brightness * fade * fade;
            float radius = thickness * p.size_scale * (size / 6.0f) * (1.0f + glow * 1.5f) * (0.45f + fade * 0.55f);
            sprite(center, radius, opacity, 1.0f);
        }
    }
    if (config.pulse_rings_enabled) {
        for (const Ring& ring : rings_) {
            const float age = static_cast<float>(std::max(0.0, now - ring.born));
            const float progress = unit(age / lifetime);
            const float fade = (1.0f - progress) * (1.0f - progress);
            const float radius = (12.0f + size * 2.0f) * (0.25f + 0.75f * progress);
            sprite(ring.center, radius, fade * 0.8f, 5.0f);
        }
    }
}

}  // namespace ct
