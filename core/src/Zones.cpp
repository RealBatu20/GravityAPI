// SPDX-License-Identifier: MIT
#include "gravityapi/core/Zones.h"

namespace gravityapi {
Zone Zone::ofBlocks(std::string name, int dimension, const BlockPos &a, const BlockPos &b, Dir d, double k, int p) {
    return {std::move(name), dimension,
            {{(double)std::min(a.x, b.x), (double)std::min(a.y, b.y), (double)std::min(a.z, b.z)}, {std::max(a.x, b.x) + 1., std::max(a.y, b.y) + 1., std::max(a.z, b.z) + 1.}},
            d, clampd(k, 0, 10), p};
}
bool Zone::beats(const Zone &o) const {
    const auto volume = [](const Box &b) { const Vec3 s = b.size(); return s.x * s.y * s.z; };
    return priority != o.priority ? priority > o.priority : volume(box) < volume(o.box) - 1e-6;
}
Zone *Zones::find(const std::string &name, int dimension) {
    for (auto &z : all) if (z.name == name && z.dimension == dimension) return &z;
    return nullptr;
}
void Zones::put(const Zone &z) {
    if (Zone *o = find(z.name, z.dimension)) *o = z;
    else all.push_back(z);
}
bool Zones::remove(const std::string &name, int dimension) {
    return std::erase_if(all, [&](const Zone &z) { return z.name == name && z.dimension == dimension; }) > 0;
}
const Zone *Zones::pick(int dimension, const Vec3 &p, const std::string &current, const std::string &left, double depth) const {
    const Zone *best = nullptr;
    for (const auto &z : all) {
        if (z.dimension != dimension) continue;
        const bool mine = !current.empty() && z.name == current;
        if (!z.box.grow(!left.empty() && z.name == left ? -depth : 0).contains(p)) continue;
        if (!best || z.beats(*best) || (mine && !best->beats(z))) best = &z;
    }
    return best;
}
nlohmann::json Zones::save() const {
    auto j = nlohmann::json::array();
    for (const auto &z : all) if (!z.owner)
        j.push_back({{"name", z.name}, {"dimension", z.dimension}, {"box", {z.box.lo.x, z.box.lo.y, z.box.lo.z, z.box.hi.x, z.box.hi.y, z.box.hi.z}},
                     {"direction", gravityapi::name(z.direction)}, {"strength", z.strength}, {"priority", z.priority}});
    return j;
}
void Zones::load(const nlohmann::json &j) {
    all.clear();
    if (!j.is_array()) return;
    for (const auto &o : j) {
        const auto d = parseDir(o.value("direction", ""));
        const auto b = o.value("box", std::vector<double>{});
        if (!d || b.size() != 6) continue;
        all.push_back({o.value("name", ""), o.value("dimension", 0), {{b[0], b[1], b[2]}, {b[3], b[4], b[5]}}, *d, clampd(o.value("strength", 1.), 0, 10), o.value("priority", 0)});
    }
}
} // namespace gravityapi
