// SPDX-License-Identifier: MIT
#include "gravityapi/core/Fields.h"
#include <cctype>

namespace gravityapi {
namespace {
constexpr const char *kNames[kEffects] = {"down", "up", "north", "south", "west", "east", "decrease", "increase", "reverse", "invert"};
constexpr double kEdge = .001;
constexpr size_t kMost = 4096;
BlockPos step(const BlockPos &p, Dir d) {
    const Vec3 v = vec(d);
    return {p.x + (int)v.x, p.y + (int)v.y, p.z + (int)v.z};
}
bool same(const BlockPos &a, const BlockPos &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
double outside(double v, double r) { return std::max(std::abs(v) - r, 0.); }
/// Moves one face of the box: the one that looks along `d`.
void push(Box &b, Dir d, double by) {
    if (positive(d)) at(b.hi, axisOf(d)) += by;
    else at(b.lo, axisOf(d)) -= by;
}
std::string capital(std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; }
bool readPos(const nlohmann::json &o, BlockPos &p) {
    const auto v = o.value("at", std::vector<int>{});
    if (v.size() != 3) return false;
    p = {v[0], v[1], v[2]};
    return true;
}
} // namespace

const char *effectName(Effect e) { return kNames[static_cast<size_t>(e)]; }
std::optional<Effect> parseEffect(const std::string &s) {
    for (int i = 0; i < kEffects; i++) if (s == kNames[i]) return static_cast<Effect>(i);
    return std::nullopt;
}
double Effects::strength() const {
    double k = 1;
    for (const auto &[e, o] : all) {
        if (e == Effect::Increase) k *= std::pow(1.2, o.level);
        if (e == Effect::Decrease) k *= std::pow(.7, o.level);
        if (e == Effect::Reverse) k = -k;
    }
    return k;
}
nlohmann::json Effects::save() const {
    auto j = nlohmann::json::object();
    for (const auto &[e, o] : all) j[effectName(e)] = {{"ticks", o.ticks}, {"level", o.level}};
    return j;
}
void Effects::load(const nlohmann::json &j) {
    all.clear();
    if (!j.is_object()) return;
    for (const auto &[n, o] : j.items()) if (const auto e = parseEffect(n); e && o.is_object()) give(*e, std::clamp(o.value("ticks", 0), 1, 20 * 1000000), o.value("level", 1));
}

// ------------------------------------------------------------------ items

std::string GravityItem::name() const {
    const std::string d = capital(gravityapi::name(direction));
    switch (kind) {
    case Anchor: return d + " Gravity Anchor";
    case Changer: return d + " Gravity Changer";
    case ChangerAoe: return d + " Gravity Changer AOE";
    case Plating: return level == 1 && attract ? "Gravity Plating" : "Gravity Plating (Range: " + std::to_string(level) + ", Force: " + (attract ? "Attract" : "Repulse") + ")";
    case Generator: return "Gravity Generator";
    default: break;
    }
    const std::string more = level > 1 ? " " + std::to_string(level) : "";
    if (effect <= Effect::East) return "Potion of " + capital(effectName(effect)) + " Gravity" + more;
    return std::string("Potion of ") + (effect == Effect::Decrease ? "Gravity Decrease" : effect == Effect::Increase ? "Gravity Increase" : effect == Effect::Reverse ? "Gravity Strength Reverse" : "Invert Gravity") + more;
}

std::optional<GravityItem> parseItem(const std::string &raw) {
    std::string s; // small letters, no colour codes
    for (size_t i = 0; i < raw.size(); i++) {
        if ((unsigned char)raw[i] == 0xc2 && i + 1 < raw.size() && (unsigned char)raw[i + 1] == 0xa7) { i += 2; continue; }
        s += (char)std::tolower((unsigned char)raw[i]);
    }
    if (s.find("gravity") == std::string::npos) return std::nullopt;
    GravityItem o;
    int last = 0; // a number at the end is the level
    if (const auto cut = s.find_last_not_of("0123456789"); cut != std::string::npos && cut + 1 < s.size() && s[cut] == ' ') {
        last = std::atoi(s.substr(cut + 1, 3).c_str());
        s.erase(cut);
    }
    if (s.rfind("gravity plating", 0) == 0) {
        o.kind = GravityItem::Plating;
        o.level = std::max(last, 1);
        if (const auto r = s.find("range:"); r != std::string::npos) o.level = std::atoi(s.c_str() + r + 6);
        o.level = std::clamp(o.level, 1, 64);
        o.attract = s.find("repulse") == std::string::npos;
        return o;
    }
    if (s == "gravity generator") { o.kind = GravityItem::Generator; return o; }
    if (s.rfind("potion of ", 0) == 0) {
        s.erase(0, 10);
        o.kind = GravityItem::Potion;
        o.level = std::clamp(last, 1, 10);
        if (s == "gravity decrease") o.effect = Effect::Decrease;
        else if (s == "gravity increase") o.effect = Effect::Increase;
        else if (s == "gravity strength reverse") o.effect = Effect::Reverse;
        else if (s == "invert gravity") o.effect = Effect::Invert;
        else if (const auto e = parseEffect(s.substr(0, s.find(' '))); e && *e <= Effect::East && s.substr(s.find(' ')) == " gravity") o.effect = *e;
        else return std::nullopt;
        return o;
    }
    const auto space = s.find(' ');
    const auto d = parseDir(s.substr(0, space));
    if (!d || space == std::string::npos) return std::nullopt;
    const std::string rest = s.substr(space + 1);
    o.direction = *d;
    if (rest == "gravity anchor") o.kind = GravityItem::Anchor;
    else if (rest == "gravity changer") o.kind = GravityItem::Changer;
    else if (rest == "gravity changer aoe") o.kind = GravityItem::ChangerAoe;
    else return std::nullopt;
    return o;
}

// ------------------------------------------------------------------ fields

BlockPos Plate::wall() const { return step(cell, side); }
Plate *Fields::plate(int d, const BlockPos &cell, Dir side) {
    for (auto &p : plates) if (p.dimension == d && p.side == side && same(p.cell, cell)) return &p;
    return nullptr;
}
Generator *Fields::generator(int d, const BlockPos &at) {
    for (auto &g : generators) if (g.dimension == d && same(g.at, at)) return &g;
    return nullptr;
}

void Fields::rebuild() {
    for (auto &p : plates) {
        const double far = p.level - .1;
        p.reach = Box{{(double)p.cell.x, (double)p.cell.y, (double)p.cell.z}, {p.cell.x + 1., p.cell.y + 1., p.cell.z + 1.}}.grow(kEdge);
        push(p.reach, opposite(p.side), far - 1);
        for (Dir d : kDirs) { // round an outer edge to the plate on the next face of the same block
            if (axisOf(d) == axisOf(p.side)) continue;
            const Plate *o = plate(p.dimension, step(p.wall(), d), opposite(d));
            if (o && o->attract == p.attract) push(p.reach, d, far);
        }
    }
}

Force Fields::resolve(const Situation &s) const {
    Force f{s.base, s.strength, {}, false};
    double best = -1e30;
    const auto offer = [&](Dir d, double priority, const char *by, bool field) {
        if (priority <= best) return;
        best = priority;
        f.direction = d;
        f.by = by;
        f.field = field;
    };
    if (s.effects) {
        for (const auto &[e, o] : s.effects->all) if (e <= Effect::East) offer(static_cast<Dir>(e), o.level, "effect", false);
        if (s.effects->all.count(Effect::Invert)) offer(opposite(f.direction), 15, "effect", false);
    }
    if (s.zone) {
        offer(s.zone->direction, 40, "zone", true);
        f.strength = s.zone->strength;
    }
    for (const auto &g : generators) {
        if (!g.on || g.dimension != s.dimension) continue;
        const Vec3 to = Vec3{g.at.x + .5, g.at.y + .5, g.at.z + .5} - (s.feet + s.head) * .5;
        const double far = to.len();
        if (far > g.radius) continue;
        Dir d = g.direction.value_or(s.now);
        if (!g.direction) { // the face of the cube around the generator he is over; holds on a little past the diagonal
            const Dir n = nearestDir(to);
            if (to.dot(vec(n)) > to.dot(vec(s.now)) * 1.08 + .1 || to.dot(vec(s.now)) <= 0) d = n;
        }
        offer(d, 50 + (d == s.now ? .5 : 0) - far / 1000, "generator", true);
    }
    for (const auto &p : plates) {
        if (p.dimension != s.dimension) continue;
        const Dir d = p.attract ? p.side : opposite(p.side);
        const bool other = s.now == opposite(d);
        const Vec3 &at = other ? s.head : s.feet;
        if (!p.reach.contains(at)) continue;
        const Vec3 n = vec(p.side), centre = Vec3{p.cell.x + .5, p.cell.y + .5, p.cell.z + .5} + n * .5, to = at - centre;
        const double deep = -to.dot(n);
        if (deep < -.101) continue;
        double sum = deep * deep;
        for (int i = 0; i < 3; i++) if (i != axisOf(p.side)) { const double o = outside(gravityapi::at(to, i), .5); sum += o * o; }
        double priority = 1000 - std::sqrt(sum) - (other ? 10 : 0) + (d == s.now ? .05 : 0);
        // walking into the plate at an inner corner: the Java mod hops, here he steps onto it
        if (p.attract && s.grounded && axisOf(d) != axisOf(s.now) && s.walk.dot(n) > .5 && deep < s.w * .5 + .15) priority = 1001;
        offer(d, priority, "plating", true);
    }
    if (s.anchor) offer(*s.anchor, 1e6, "anchor", false);
    f.strength *= dimension(s.dimension) * multiplier * (s.effects ? s.effects->strength() : 1);
    if (f.strength < 0) { f.strength = -f.strength; f.direction = opposite(f.direction); }
    f.strength = std::min(f.strength, 20.);
    return f;
}

nlohmann::json Fields::save() const {
    auto a = nlohmann::json::array(), b = nlohmann::json::array(), c = nlohmann::json::object();
    for (const auto &p : plates) if (!p.owner) a.push_back({{"dimension", p.dimension}, {"at", {p.cell.x, p.cell.y, p.cell.z}}, {"side", gravityapi::name(p.side)}, {"level", p.level}, {"attract", p.attract}, {"block", p.block}});
    for (const auto &g : generators) if (!g.owner) b.push_back({{"dimension", g.dimension}, {"at", {g.at.x, g.at.y, g.at.z}}, {"radius", g.radius}, {"direction", g.direction ? gravityapi::name(*g.direction) : "center"}, {"on", g.on}, {"block", g.block}});
    for (const auto &[d, k] : dimensions) c[std::to_string(d)] = k;
    return {{"plates", a}, {"generators", b}, {"dimensions", c}};
}
void Fields::load(const nlohmann::json &j) {
    plates.clear();
    generators.clear();
    dimensions.clear();
    if (!j.is_object()) return;
    if (const auto i = j.find("plates"); i != j.end() && i->is_array()) for (const auto &o : *i) try {
        Plate p;
        const auto d = parseDir(o.value("side", ""));
        if (!d || !readPos(o, p.cell) || plates.size() >= kMost) continue;
        p.dimension = o.value("dimension", 0);
        p.side = *d;
        p.level = std::clamp(o.value("level", 1), 1, 64);
        p.attract = o.value("attract", true);
        p.block = o.value("block", false);
        plates.push_back(p);
    } catch (const nlohmann::json::exception &) {} // somebody edited the file: leave this one out
    if (const auto i = j.find("generators"); i != j.end() && i->is_array()) for (const auto &o : *i) try {
        Generator g;
        if (!readPos(o, g.at) || generators.size() >= 256) continue;
        g.dimension = o.value("dimension", 0);
        g.radius = clampd(o.value("radius", 20.), 1, 128);
        g.direction = parseDir(o.value("direction", "down"));
        g.on = o.value("on", true);
        g.block = o.value("block", "");
        generators.push_back(g);
    } catch (const nlohmann::json::exception &) {}
    if (const auto i = j.find("dimensions"); i != j.end() && i->is_object()) for (const auto &[d, k] : i->items()) if (k.is_number()) dimensions[std::atoi(d.c_str())] = clampd(k.get<double>(), -20, 20);
    rebuild();
}
} // namespace gravityapi
