// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

namespace gravityapi {

struct Vec3 {
    double x{}, y{}, z{};
    Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(double k) const { return {x * k, y * k, z * k}; }
    Vec3 &operator+=(const Vec3 &o) { return *this = *this + o; }
    [[nodiscard]] double dot(const Vec3 &o) const { return x * o.x + y * o.y + z * o.z; }
    [[nodiscard]] Vec3 cross(const Vec3 &o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    [[nodiscard]] double len2() const { return dot(*this); }
    [[nodiscard]] double len() const { return std::sqrt(len2()); }
    [[nodiscard]] Vec3 unit() const { const double l = len(); return l < 1e-12 ? Vec3{} : *this * (1 / l); }
    [[nodiscard]] bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};

/// Java's Direction, same numbers (get3DDataValue).
enum class Dir : int { Down, Up, North, South, West, East };
inline constexpr std::array<Dir, 6> kDirs{Dir::Down, Dir::Up, Dir::North, Dir::South, Dir::West, Dir::East};
inline constexpr std::array<const char *, 6> kDirNames{"down", "up", "north", "south", "west", "east"};

inline Vec3 vec(Dir d) {
    switch (d) {
    case Dir::Down: return {0, -1, 0};
    case Dir::Up: return {0, 1, 0};
    case Dir::North: return {0, 0, -1};
    case Dir::South: return {0, 0, 1};
    case Dir::West: return {-1, 0, 0};
    default: return {1, 0, 0};
    }
}
inline Dir opposite(Dir d) { return static_cast<Dir>(static_cast<int>(d) ^ 1); }
inline int axisOf(Dir d) { return d <= Dir::Up ? 1 : d <= Dir::South ? 2 : 0; }
inline bool positive(Dir d) { return d == Dir::Up || d == Dir::South || d == Dir::East; }
inline const char *name(Dir d) { return kDirNames[static_cast<size_t>(d)]; }
std::optional<Dir> parseDir(const std::string &s);

inline Dir nearestDir(const Vec3 &v) {
    Dir best = Dir::North;
    double most = -1e30;
    for (Dir d : kDirs) if (const double k = v.dot(vec(d)); k > most + 1e-9) { most = k; best = d; }
    return best;
}

struct Quat {
    double x{}, y{}, z{}, w{1};
    static Quat axisAngle(Vec3 a, double rad) {
        a = a.unit();
        const double s = std::sin(rad / 2);
        return {a.x * s, a.y * s, a.z * s, std::cos(rad / 2)};
    }
    /// Shortest turn that carries unit vector `a` onto `b`.
    static Quat between(const Vec3 &a, const Vec3 &b);
    Quat operator*(const Quat &o) const {
        return {w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z};
    }
    [[nodiscard]] Quat conj() const { return {-x, -y, -z, w}; }
    [[nodiscard]] double dot(const Quat &o) const { return x * o.x + y * o.y + z * o.z + w * o.w; }
    [[nodiscard]] Quat unit() const {
        const double l = std::sqrt(dot(*this));
        return l < 1e-9 ? Quat{} : Quat{x / l, y / l, z / l, w / l};
    }
    [[nodiscard]] Vec3 turn(const Vec3 &v) const {
        const Vec3 q{x, y, z}, t = q.cross(v) * 2;
        return v + t * w + q.cross(t);
    }
    [[nodiscard]] bool identity() const { return std::abs(x) < 1e-6 && std::abs(y) < 1e-6 && std::abs(z) < 1e-6; }
    static Quat slerp(const Quat &a, Quat b, double t);
};

struct Box {
    Vec3 lo, hi;
    [[nodiscard]] Vec3 center() const { return (lo + hi) * .5; }
    [[nodiscard]] Vec3 size() const { return hi - lo; }
    [[nodiscard]] Box move(const Vec3 &d) const { return {lo + d, hi + d}; }
    [[nodiscard]] Box grow(double k) const { return {lo - Vec3{k, k, k}, hi + Vec3{k, k, k}}; }
    [[nodiscard]] Box toward(const Vec3 &d) const {
        Box b = *this;
        (d.x < 0 ? b.lo.x : b.hi.x) += d.x;
        (d.y < 0 ? b.lo.y : b.hi.y) += d.y;
        (d.z < 0 ? b.lo.z : b.hi.z) += d.z;
        return b;
    }
    [[nodiscard]] bool hits(const Box &o) const {
        return lo.x < o.hi.x && hi.x > o.lo.x && lo.y < o.hi.y && hi.y > o.lo.y && lo.z < o.hi.z && hi.z > o.lo.z;
    }
    [[nodiscard]] bool contains(const Vec3 &p) const {
        return p.x >= lo.x && p.x < hi.x && p.y >= lo.y && p.y < hi.y && p.z >= lo.z && p.z < hi.z;
    }
};
inline double &at(Vec3 &v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; }
inline double at(const Vec3 &v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; }

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
inline double lerp(double t, double a, double b) { return a + (b - a) * t; }
inline double wrapDeg(double d) { d = std::fmod(d + 180, 360); return (d < 0 ? d + 360 : d) - 180; }
inline constexpr double kRad = 3.14159265358979323846 / 180;

/// Input (x = left, z = forward) for a yaw in degrees, as a vector of the player's own frame.
inline Vec3 localInput(double x, double z, double yaw) {
    const double s = std::sin(yaw * kRad), c = std::cos(yaw * kRad);
    return {x * c - z * s, 0, z * c + x * s};
}
inline Vec3 lookVector(double pitch, double yaw) {
    const double p = pitch * kRad, y = -yaw * kRad;
    return {std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)};
}
/// Player box standing at `feet`, reaching `h` along `axis`.
Box orientedBox(const Vec3 &feet, Dir axis, double w, double h);

} // namespace gravityapi
