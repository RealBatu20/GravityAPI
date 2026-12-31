// SPDX-License-Identifier: MIT
// /gravity with the words of the Java mods.
#pragma once
#include "gravityapi/core/Settings.h"
#include "gravityapi/core/Fields.h"
#include "gravityapi/core/Zones.h"
#include <functional>

namespace gravityapi {
struct Target {
    long long id{};
    bool player{};
    bool host{}; // the player this game belongs to
    std::string name;
};
struct CommandHost {
    virtual ~CommandHost() = default;
    virtual Target self() = 0;
    virtual bool op() = 0; // may the sender use operator commands
    /// Entities for a selector or a player name; empty with `error` set when it makes no sense.
    virtual std::vector<Target> select(const std::string &word, std::string &error) = 0;
    virtual const Settings &settings() = 0;
    virtual int dimension() = 0;
    virtual Vec3 position() = 0;
    virtual Zones &zones() = 0;
    virtual void zonesChanged() = 0;
    virtual bool showZones(bool toggle) = 0; // answers the new state

    struct Pull { Dir direction = Dir::Down; double strength = 1; std::string zone; Dir own = Dir::Down; double ownStrength = 1; };
    virtual Pull gravity(const Target &t) = 0;
    virtual bool setGravity(const Target &t, Dir d, double k) = 0;
    virtual std::optional<Dir> relative(const Target &t, const std::string &word) = 0;

    virtual double random() = 0;
    virtual std::vector<std::string> mods() = 0;               // who is connected

    virtual Fields &fields() = 0;
    virtual void fieldsChanged() = 0;
    struct Aim { BlockPos wall; Dir face; };                  // block he looks at and its side towards him
    virtual std::optional<Aim> aim() = 0;
    virtual bool ownEffects(const Target &t) = 0;             // can effects do something to this one
    virtual Effects &effects(const Target &t) = 0;
    /// Names the thing in his hand; an error text when that does not work.
    virtual std::string nameHeld(const GravityItem &item) = 0;
};
struct Reply { bool handled{}; bool ok{true}; std::vector<std::string> lines; };
/// Runs `line` ("/gravity set up") when it is one of ours.
Reply runCommand(const std::string &line, CommandHost &host);
/// True for lines runCommand would handle.
bool isOurs(const std::string &line);
std::vector<std::string> split(const std::string &line);
} // namespace gravityapi
