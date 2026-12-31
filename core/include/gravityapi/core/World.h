// SPDX-License-Identifier: MIT
// What the simulation asks the game about blocks.
#pragma once
#include "gravityapi/core/Math.h"
#include <functional>
#include <vector>

namespace gravityapi {
struct BlockPos {
    int x{}, y{}, z{};
    static BlockPos of(const Vec3 &v) { return {(int)std::floor(v.x), (int)std::floor(v.y), (int)std::floor(v.z)}; }
    bool operator==(const BlockPos &) const = default;
};
struct BlockTraits {
    double friction = .6, speedFactor = 1, jumpFactor = 1;
    double bounce = 0;             // share of the fall speed given back (slime 1, bed .75)
    bool vine = false, climbable = false, scaffolding = false, water = false, lava = false, solid = false;
};
struct World {
    virtual ~World() = default;
    /// Calls back with every collision box that touches `area`.
    virtual void boxes(const Box &area, const std::function<void(const Box &)> &out) = 0;
    virtual BlockTraits block(const BlockPos &p) = 0;

    bool free(const Box &b) {
        bool hit = false;
        boxes(b, [&](const Box &o) { hit |= o.hits(b); });
        return !hit;
    }
    /// Entity.collideBoundingBox: how far `box` can move along `v`, y first, then the longer side.
    Vec3 collide(const Vec3 &v, const Box &box);
    /// Free distance from `from` along unit `dir`, at most `reach`.
    double ray(const Vec3 &from, const Vec3 &dir, double reach);
};
} // namespace gravityapi
