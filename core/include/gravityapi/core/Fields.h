// SPDX-License-Identifier: MIT
// Gravity plating, anchors, changers, effects, dimension strength (Gravity Changer: Gaider10, qouteall, CyborgCabbage)
// and gravity generators (VS Gravity: min01, MemezForBeanz). Rules after the Java mods, both MIT; rewritten.
#pragma once
#include "gravityapi/core/Zones.h"
#include <map>
#include <optional>

namespace gravityapi {
struct Plate {
    int dimension{};
    BlockPos cell;          // the air (or lichen) in front of the wall
    Dir side = Dir::Down;   // from the cell to the wall it lies on
    int level = 1;          // reach in blocks, 1..64
    bool attract = true;
    bool block{};           // a glow lichen or sculk vein that everybody sees
    Box reach;              // made by Fields::rebuild
    int missing{};          // checks in a row that did not find its block
    std::uint64_t id{};     // for the API; 0 = made by a player
    int owner{};            // connected mod; its things are not saved
    [[nodiscard]] BlockPos wall() const;
};
struct Generator {
    int dimension{};
    BlockPos at;
    double radius = 20;
    std::optional<Dir> direction = Dir::Down; // none = towards the generator, from every side
    bool on = true;
    std::string block;      // kind of block it is; empty = any
    int missing{};
    std::uint64_t id{};
    int owner{};
};

enum class Effect : int { Down, Up, North, South, West, East, Decrease, Increase, Reverse, Invert, Count };
inline constexpr int kEffects = static_cast<int>(Effect::Count);
const char *effectName(Effect e);
std::optional<Effect> parseEffect(const std::string &s);
struct Effects {
    struct One { int ticks{}, level = 1; };
    std::map<Effect, One> all;
    void give(Effect e, int ticks, int level) { all[e] = {ticks, std::clamp(level, 1, 10)}; }
    void tick() { std::erase_if(all, [](auto &e) { return --e.second.ticks <= 0; }); }
    [[nodiscard]] double strength() const; // factor, negative = turned round
    [[nodiscard]] nlohmann::json save() const;
    void load(const nlohmann::json &j);
};

/// Items are ordinary things with one of the Java names, given on an anvil or by /gravity item.
struct GravityItem {
    enum Kind { Anchor, Changer, ChangerAoe, Plating, Generator, Potion } kind{};
    Dir direction = Dir::Down;
    Effect effect{};
    int level = 1;
    bool attract = true;
    [[nodiscard]] std::string name() const;
};
std::optional<GravityItem> parseItem(const std::string &name);

struct Force { Dir direction = Dir::Down; double strength = 1; std::string by; bool field{}; };
struct Situation {
    int dimension{};
    Vec3 feet, head, walk;       // walk: where he pushes, unit length or 0
    double w = .6;
    bool grounded{};
    Dir now = Dir::Down;         // acting until now
    Dir base = Dir::Down;        // his own
    double strength = 1;
    const Zone *zone{};
    std::optional<Dir> anchor;
    const Effects *effects{};
};

class Fields {
public:
    std::vector<Plate> plates;
    std::vector<Generator> generators;
    std::map<int, double> dimensions; // strength, 1 when missing
    double multiplier = 1;

    Plate *plate(int dimension, const BlockPos &cell, Dir side);
    Generator *generator(int dimension, const BlockPos &at);
    void rebuild();              // after every change of the plates
    [[nodiscard]] double dimension(int d) const { const auto i = dimensions.find(d); return i == dimensions.end() ? 1 : i->second; }
    [[nodiscard]] Force resolve(const Situation &s) const;
    [[nodiscard]] nlohmann::json save() const;
    void load(const nlohmann::json &j);
};
} // namespace gravityapi
