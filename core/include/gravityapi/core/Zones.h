// SPDX-License-Identifier: MIT
// Gravity zones of Gravity Climb API 0.10.0.
#pragma once
#include "gravityapi/core/World.h"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace gravityapi {
struct Zone {
    std::string name;
    int dimension{};
    Box box;
    Dir direction = Dir::Down;
    double strength = 1;
    int priority{};
    std::uint64_t id{};      // for the API; 0 = made by a command
    int owner{};             // connected mod; its things are not saved with the world
    static Zone ofBlocks(std::string name, int dimension, const BlockPos &a, const BlockPos &b, Dir d, double k, int p);
    [[nodiscard]] bool beats(const Zone &o) const;
};
class Zones {
public:
    std::vector<Zone> all;
    Zone *find(const std::string &name, int dimension);
    void put(const Zone &z);
    bool remove(const std::string &name, int dimension);
    /// The zone at a point. `current` keeps equals from flickering; the zone just left has to be entered `depth` deep.
    [[nodiscard]] const Zone *pick(int dimension, const Vec3 &at, const std::string &current = {}, const std::string &left = {}, double depth = 0) const;
    [[nodiscard]] nlohmann::json save() const;
    void load(const nlohmann::json &j);
};
} // namespace gravityapi
