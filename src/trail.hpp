#pragma once

#include "config.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace ct {

struct Vec2 { float x = 0, y = 0; };
struct DesktopBounds { int x = 0, y = 0, width = 1, height = 1; };
struct TrailSample { Vec2 position; double seconds = 0; };

// Matches the D3D input layout. UV is transverse for ribbons and 2D for sparks.
struct Vertex {
    float x, y;
    float u, v;
    float opacity;
    float kind;  // 0 = ribbon, 1 = particle
};

Vec2 catmull_rom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t);

class TrailModel {
public:
    void clear();
    void add(TrailSample sample, const Config& config);
    void update(double now, const Config& config);
    void build(double now, const Config& config, DesktopBounds bounds, std::vector<Vertex>& out) const;
    std::size_t point_count() const { return points_.size(); }
    std::size_t particle_count() const { return particles_.size(); }
private:
    struct Point { Vec2 pos; double time; float speed; bool break_before; double path_distance; };
    struct Particle { Vec2 origin, velocity; double born; float life_scale, size_scale, brightness; double path_distance; };
    std::deque<Point> points_;
    std::vector<Particle> particles_;
    double path_distance_ = 0;
    float emission_ = 0;
    std::uint32_t random_ = 0x9e3779b9u;
    float random_unit();
    void emit(Vec2 from, Vec2 to, double time, float speed, double path_start, const Config& config);
    void trim_length(const Config& config);
};

}  // namespace ct
