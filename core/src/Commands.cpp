// SPDX-License-Identifier: MIT
#include "gravityapi/core/Commands.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace gravityapi {
namespace {
struct Fail { std::string text; };
std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return b; }

struct Args {
    std::vector<std::string> w;
    size_t i = 1;
    [[nodiscard]] bool more() const { return i < w.size(); }
    [[nodiscard]] std::string peek() const { return more() ? w[i] : ""; }
    std::string next(const char *what) {
        if (!more()) throw Fail{std::string("Missing: ") + what};
        return w[i++];
    }
    bool take(const char *word) { if (peek() != word || !more()) return false; i++; return true; }
    double number(const char *what, double lo = -1e30, double hi = 1e30) {
        const std::string s = next(what);
        char *end{};
        const double v = std::strtod(s.c_str(), &end);
        if (end == s.c_str() || *end || !std::isfinite(v)) throw Fail{"Not a number: " + s};
        if (v < lo || v > hi) throw Fail{std::string(what) + " has to be from " + num(lo) + " to " + num(hi)};
        return v;
    }
    void end() const { if (more()) throw Fail{"Unexpected: " + w[i]}; }
};
Dir direction(Args &a) {
    const std::string s = a.next("direction (down, up, north, south, west, east)");
    if (const auto d = parseDir(s)) return *d;
    throw Fail{"Unknown direction: " + s};
}
std::vector<Target> targets(Args &a, CommandHost &h, bool op = true) {
    if (!a.more()) return {h.self()};
    if (op && !h.op()) throw Fail{"Only operators can choose other targets."};
    std::string error, word = a.next("targets");
    auto t = h.select(word, error);
    if (t.empty()) throw Fail{error.empty() ? "No targets matched " + word : error};
    a.end();
    return t;
}
BlockPos blockPos(Args &a, CommandHost &h) {
    const Vec3 p = h.position();
    int out[3];
    for (int k = 0; k < 3; k++) {
        std::string s = a.next("block position (x y z)");
        double base = 0;
        if (s[0] == '~') { base = std::floor(at(p, k)); s.erase(0, 1); if (s.empty()) s = "0"; }
        char *end{};
        const double v = std::strtod(s.c_str(), &end);
        if (end == s.c_str() || *end || !std::isfinite(v) || std::abs(v) > 3e7) throw Fail{"Not a position: " + s};
        out[k] = (int)std::floor(base + v);
    }
    return {out[0], out[1], out[2]};
}
std::string describe(const Zone &z) {
    const auto p = [](double x, double y, double k) { return std::to_string((long)std::floor(x)) + ", " + std::to_string((long)std::floor(y)) + ", " + std::to_string((long)std::floor(k)); };
    return z.name + ": gravity " + name(z.direction) + ", strength " + num(z.strength) + ", priority " + std::to_string(z.priority) + ", from " +
           p(z.box.lo.x, z.box.lo.y, z.box.lo.z) + " to " + p(z.box.hi.x - 1, z.box.hi.y - 1, z.box.hi.z - 1);
}

void zone(Args &a, CommandHost &h, Reply &r) {
    const int dim = h.dimension();
    const std::string word = a.next("show, list, add, set or remove");
    if (word == "show") {
        const bool on = h.showZones(true);
        size_t n = 0;
        for (const auto &z : h.zones().all) n += z.dimension == dim;
        r.lines.push_back(on ? "Gravity zone outlines ON (zones here: " + std::to_string(n) + ")" : "Gravity zone outlines OFF");
        return;
    }
    if (word == "list") {
        std::vector<std::string> all;
        for (const auto &z : h.zones().all) if (z.dimension == dim) all.push_back(describe(z));
        r.lines.push_back("Gravity zones in this dimension: " + std::to_string(all.size()));
        r.lines.insert(r.lines.end(), all.begin(), all.end());
        return;
    }
    if (word != "add" && word != "set" && word != "remove") throw Fail{"Unknown: " + word};
    if (!h.op()) throw Fail{"Only operators can change zones."};
    const std::string n = a.next("name of the zone");
    if (word == "add") {
        const BlockPos from = blockPos(a, h), to = blockPos(a, h);
        const Dir d = direction(a);
        const double k = a.more() ? a.number("strength", 0, 10) : 1;
        const int p = a.more() ? (int)a.number("priority", -1e9, 1e9) : 0;
        a.end();
        const Zone z = Zone::ofBlocks(n, dim, from, to, d, k, p);
        h.zones().put(z);
        h.zonesChanged();
        r.lines.push_back("Zone added - " + describe(z));
        return;
    }
    Zone *z = h.zones().find(n, dim);
    if (!z) throw Fail{"No zone named \"" + n + "\""};
    if (word == "remove") {
        a.end();
        h.zones().remove(n, dim);
        h.zonesChanged();
        r.lines.push_back("Zone \"" + n + "\" removed");
        return;
    }
    const std::string what = a.next("direction, strength or priority");
    if (what == "direction") z->direction = direction(a);
    else if (what == "strength") z->strength = a.number("strength", 0, 10);
    else if (what == "priority") z->priority = (int)a.number("priority", -1e9, 1e9);
    else throw Fail{"Unknown: " + what};
    h.zonesChanged();
    r.lines.push_back("Zone changed - " + describe(*z));
}

std::string describe(const BlockPos &p) { return std::to_string(p.x) + ", " + std::to_string(p.y) + ", " + std::to_string(p.z); }
std::string describe(const Plate &p) {
    return "Gravity plating at " + describe(p.cell) + ", side: " + name(p.side) + ", range: " + std::to_string(p.level) + ", force: " + (p.attract ? "attract" : "repulse");
}
std::string describe(const Generator &g) {
    return "Gravity generator at " + describe(g.at) + ", radius " + num(g.radius) + ", gravity " + (g.direction ? name(*g.direction) : "to its centre") + (g.on ? "" : " (off)");
}

void plate(Args &a, CommandHost &h, Reply &r) {
    Fields &f = h.fields();
    const int dim = h.dimension();
    const std::string word = a.next("add, set, remove, list or clear");
    if (word == "list") {
        size_t n = 0;
        for (const auto &p : f.plates) if (p.dimension == dim && ++n <= 10) r.lines.push_back(describe(p));
        r.lines.insert(r.lines.begin(), "Gravity plating in this dimension: " + std::to_string(n));
        return;
    }
    if (word != "add" && word != "set" && word != "remove" && word != "clear") throw Fail{"Unknown: " + word};
    if (!h.op()) throw Fail{"Only operators can change plating by command."};
    if (word == "clear") {
        a.end();
        const auto n = std::erase_if(f.plates, [&](const Plate &p) { return p.dimension == dim; });
        h.fieldsChanged();
        r.lines.push_back("Removed plating: " + std::to_string(n));
        return;
    }
    const auto aim = h.aim();
    if (!aim) throw Fail{"Look at a block that is near enough."};
    Plate p;
    p.dimension = dim;
    p.side = opposite(aim->face);
    const Vec3 n = vec(aim->face);
    p.cell = {aim->wall.x + (int)n.x, aim->wall.y + (int)n.y, aim->wall.z + (int)n.z};
    Plate *old = f.plate(dim, p.cell, p.side);
    if (word == "remove") {
        a.end();
        if (!old) throw Fail{"There is no plating on this side."};
        f.plates.erase(f.plates.begin() + (old - f.plates.data()));
        h.fieldsChanged();
        r.lines.push_back("Plating removed");
        return;
    }
    if (a.more() && a.peek() != "attract" && a.peek() != "repulse") p.level = (int)a.number("range", 1, 64);
    if (a.take("repulse")) p.attract = false;
    else a.take("attract");
    a.end();
    if (old) { p.block = old->block; *old = p; }
    else if (f.plates.size() >= 4096) throw Fail{"There are too many plates in this world."};
    else f.plates.push_back(p);
    h.fieldsChanged();
    r.lines.push_back(describe(p));
}

void generator(Args &a, CommandHost &h, Reply &r) {
    Fields &f = h.fields();
    const int dim = h.dimension();
    const std::string word = a.next("add, on, off, remove or list");
    if (word == "list") {
        size_t n = 0;
        for (const auto &g : f.generators) if (g.dimension == dim && ++n <= 10) r.lines.push_back(describe(g));
        r.lines.insert(r.lines.begin(), "Gravity generators in this dimension: " + std::to_string(n));
        return;
    }
    if (word != "add" && word != "on" && word != "off" && word != "remove") throw Fail{"Unknown: " + word};
    if (!h.op()) throw Fail{"Only operators can change generators by command."};
    const auto aim = h.aim();
    if (word == "add") {
        if (!aim) throw Fail{"Look at the block that shall become the generator."};
        Generator g;
        g.dimension = dim;
        g.at = aim->wall;
        if (a.more() && a.peek() != "center" && !parseDir(a.peek())) g.radius = a.number("radius", 1, 128);
        if (a.take("center")) g.direction.reset();
        else if (a.more()) g.direction = direction(a);
        a.end();
        if (Generator *old = f.generator(dim, g.at)) { g.block = old->block; *old = g; }
        else if (f.generators.size() >= 256) throw Fail{"There are too many generators in this world."};
        else f.generators.push_back(g);
        h.fieldsChanged();
        r.lines.push_back(describe(g));
        return;
    }
    a.end();
    Generator *g = aim ? f.generator(dim, aim->wall) : nullptr;
    if (!g) { // the nearest one
        double best = 16 * 16;
        for (auto &o : f.generators) if (const double k = (Vec3{o.at.x + .5, o.at.y + .5, o.at.z + .5} - h.position()).len2(); o.dimension == dim && k < best) { best = k; g = &o; }
    }
    if (!g) throw Fail{"No generator here."};
    if (word == "remove") {
        r.lines.push_back("Generator removed");
        f.generators.erase(f.generators.begin() + (g - f.generators.data()));
    } else {
        g->on = word == "on";
        r.lines.push_back(describe(*g));
    }
    h.fieldsChanged();
}

void effect(Args &a, CommandHost &h, Reply &r) {
    const std::string word = a.next("give, clear or get");
    const auto info = [&](const Target &t) {
        std::string s;
        if (h.ownEffects(t)) for (const auto &[e, o] : h.effects(t).all) s += (s.empty() ? "" : ", ") + std::string(effectName(e)) + " " + std::to_string(o.level) + " (" + std::to_string((o.ticks + 19) / 20) + " s)";
        return t.name + ": " + (s.empty() ? "no gravity effects" : s);
    };
    if (word == "get") { for (const auto &t : targets(a, h)) r.lines.push_back(info(t)); return; }
    if (word != "give" && word != "clear") throw Fail{"Unknown: " + word};
    if (!h.settings().gravityForEveryone && !h.op()) throw Fail{"Only operators can do this: the settings of this world do not allow it to everyone."};
    std::optional<Effect> e;
    int seconds = 480, level = 1;
    if (word == "give") {
        const std::string n = a.next("effect");
        e = parseEffect(n);
        if (!e) throw Fail{"Unknown effect: " + n + " (down, up, north, south, west, east, decrease, increase, reverse, invert)"};
        const auto isNumber = [&] { return a.more() && std::isdigit((unsigned char)a.peek()[0]); };
        if (isNumber()) seconds = (int)a.number("seconds", 1, 1000000);
        if (isNumber()) level = (int)a.number("level", 1, 10);
    }
    int skipped = 0, n = 0;
    for (const auto &t : targets(a, h)) {
        if (!h.ownEffects(t)) { skipped++; continue; }
        if (e) h.effects(t).give(*e, seconds * 20, level);
        else h.effects(t).all.clear();
        if (++n <= 3) r.lines.push_back(info(t));
    }
    if (skipped) r.lines.push_back("Skipped targets: " + std::to_string(skipped) + " (guests, flying and water mobs, bosses and shulkers are not supported)");
    r.ok = n > 0;
}

void item(Args &a, CommandHost &h, Reply &r) {
    if (!h.op()) throw Fail{"Only operators can do this. An anvil does the same."};
    GravityItem o;
    const std::string word = a.next("anchor, changer, aoe, plating, generator or potion");
    if (word == "anchor" || word == "changer" || word == "aoe") {
        o.kind = word == "anchor" ? GravityItem::Anchor : word == "changer" ? GravityItem::Changer : GravityItem::ChangerAoe;
        o.direction = direction(a);
    } else if (word == "plating") {
        o.kind = GravityItem::Plating;
        if (a.more() && a.peek() != "attract" && a.peek() != "repulse") o.level = (int)a.number("range", 1, 64);
        if (a.take("repulse")) o.attract = false;
        else a.take("attract");
    } else if (word == "generator") o.kind = GravityItem::Generator;
    else if (word == "potion") {
        o.kind = GravityItem::Potion;
        const std::string n = a.next("effect");
        const auto e = parseEffect(n);
        if (!e) throw Fail{"Unknown effect: " + n};
        o.effect = *e;
        if (a.more()) o.level = (int)a.number("level", 1, 10);
    } else throw Fail{"Unknown: " + word};
    a.end();
    if (const std::string error = h.nameHeld(o); !error.empty()) throw Fail{error};
    r.lines.push_back("The thing in your hand is now: " + o.name());
}

void dimensionStrength(Args &a, CommandHost &h, Reply &r) {
    Fields &f = h.fields();
    const int d = h.dimension();
    if (a.more() && a.peek() != "get") {
        if (!h.op()) throw Fail{"Only operators can change the gravity of a dimension."};
        const double k = a.number("strength", -20, 20);
        a.end();
        if (k == 1) f.dimensions.erase(d);
        else f.dimensions[d] = k;
        h.fieldsChanged();
    }
    r.lines.push_back("Dimension gravity strength: " + num(f.dimension(d)));
}

void gravity(Args &a, CommandHost &h, Reply &r) {
    const auto info = [&](const Target &t) {
        const auto g = h.gravity(t);
        std::string s = t.name + ": gravity " + name(g.direction) + ", strength " + num(g.strength);
        if (!g.zone.empty()) s += " (now from " + g.zone + "; his own: " + name(g.own) + ", strength " + num(g.ownStrength) + ")";
        return s;
    };
    if (!a.more()) { r.lines.push_back(info(h.self())); return; }
    std::string word = a.next("get, set, rotate, reset, zone, plate, generator, effect, item, dimension or mods");
    // the words of Gravity Changer
    if (word == "view") word = "get";
    if (word == "set_dimension_gravity_strength" || word == "dimension") { if (word[0] == 's' && !a.more()) throw Fail{"Missing: strength"}; return dimensionStrength(a, h, r); }
    if (word == "view_dimension_info") { a.end(); return dimensionStrength(a, h, r); }
    if (word == "plate" || word == "plating") return plate(a, h, r);
    if (word == "generator") return generator(a, h, r);
    if (word == "effect") return effect(a, h, r);
    if (word == "item") return item(a, h, r);
    if (word == "zone") return zone(a, h, r);
    if (word == "mods") {
        a.end();
        const auto all = h.mods();
        r.lines.push_back("Mods using GravityAPI: " + std::to_string(all.size()));
        r.lines.insert(r.lines.end(), all.begin(), all.end());
        return;
    }
    if (word == "get") { for (const auto &t : targets(a, h)) r.lines.push_back(info(t)); return; }
    if (!h.settings().gravityForEveryone && !h.op()) throw Fail{"Only operators can do this: the settings of this world do not allow it to everyone."};
    std::function<std::optional<std::pair<Dir, double>>(const Target &, const CommandHost::Pull &)> change;
    std::string done;
    if (word == "set") {
        const std::string what = a.next("direction or strength");
        if (what == "direction") {
            const Dir d = direction(a);
            change = [d](const Target &, const auto &p) { return std::pair{d, p.ownStrength}; };
        } else if (what == "strength") {
            const double k = a.number("strength", 0, 20);
            change = [k](const Target &, const auto &p) { return std::pair{p.own, k}; };
        } else if (const auto d = parseDir(what)) {
            const double k = a.number("strength", 0, 20);
            change = [d, k](const Target &, const auto &) { return std::pair{*d, k}; };
        } else throw Fail{"Unknown: " + what};
    } else if (word == "set_base_direction") {
        const Dir d = direction(a);
        change = [d](const Target &, const auto &p) { return std::pair{d, p.ownStrength}; };
    } else if (word == "set_base_strength") {
        const double k = a.number("strength", -20, 20);
        change = [k](const Target &, const auto &p) { return std::pair{k < 0 ? opposite(p.own) : p.own, std::abs(k)}; };
    } else if (word == "randomize_base_direction") {
        change = [&h](const Target &, const auto &p) { return std::pair{kDirs[(size_t)std::min(h.random() * 6, 5.)], p.ownStrength}; };
    } else if (word == "set_relative_base_direction") {
        std::string way = a.next("down, up, forward, backward, left or right");
        if (way == "backward") way = "back";
        if (way == "up") way = "flip";
        if (way != "down" && way != "flip" && way != "forward" && way != "back" && way != "left" && way != "right") throw Fail{"Unknown: " + way};
        change = [&h, way](const Target &t, const auto &p) -> std::optional<std::pair<Dir, double>> {
            const auto d = way == "down" ? std::optional(p.direction) : h.relative(t, way);
            return d ? std::optional(std::pair{*d, p.ownStrength}) : std::nullopt;
        };
    } else if (word == "rotate") {
        const std::string way = a.next("left, right, forward, back or flip");
        if (way != "left" && way != "right" && way != "forward" && way != "back" && way != "flip") throw Fail{"Unknown: " + way};
        change = [&h, way](const Target &t, const auto &p) -> std::optional<std::pair<Dir, double>> {
            const auto d = h.relative(t, way);
            return d ? std::optional(std::pair{*d, p.ownStrength}) : std::nullopt;
        };
    } else if (word == "reset") {
        const bool d = a.take("direction"), k = !d && a.take("strength");
        change = [d, k](const Target &, const auto &p) { return std::pair{k ? p.own : Dir::Down, d ? p.ownStrength : 1.}; };
        if (!d && !k) done = ": gravity is normal again (down, strength 1)";
    } else throw Fail{"Unknown: " + word};
    int skipped = 0;
    std::vector<std::string> lines;
    for (const auto &t : targets(a, h)) {
        const auto to = change(t, h.gravity(t));
        if (!to || !h.setGravity(t, to->first, to->second)) { skipped++; continue; }
        lines.push_back(done.empty() ? info(t) : t.name + done);
    }
    if (skipped) r.lines.push_back("Skipped targets: " + std::to_string(skipped) + " (guests, flying and water mobs, bosses and shulkers are not supported)");
    if (lines.size() <= 3) r.lines.insert(r.lines.end(), lines.begin(), lines.end());
    else r.lines.push_back("Gravity changed for " + std::to_string(lines.size()) + " targets");
    r.ok = !lines.empty();
}

} // namespace

std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> out;
    std::string cur;
    bool quoted = false, any = false;
    int deep = 0;
    for (size_t k = 0; k < line.size(); k++) {
        const char c = line[k];
        if (c == '\\' && quoted && k + 1 < line.size()) { cur += line[++k]; continue; }
        if (c == '"' && deep == 0) { quoted = !quoted; any = true; continue; }
        if (!quoted && c == '[') deep++;
        if (!quoted && c == ']') deep--;
        if (!quoted && deep <= 0 && std::isspace((unsigned char)c)) {
            if (any || !cur.empty()) out.push_back(cur);
            cur.clear();
            any = false;
            continue;
        }
        cur += c;
    }
    if (any || !cur.empty()) out.push_back(cur);
    return out;
}

bool isOurs(const std::string &line) {
    size_t i = 0;
    while (i < line.size() && std::isspace((unsigned char)line[i])) i++;
    if (i < line.size() && line[i] == '/') i++;
    size_t e = i;
    while (e < line.size() && !std::isspace((unsigned char)line[e])) e++;
    const std::string w = line.substr(i, e - i);
    return w == "gravity";
}

Reply runCommand(const std::string &line, CommandHost &h) {
    Reply r;
    if (!isOurs(line)) return r;
    r.handled = true;
    Args a{split(line)};
    std::string &word = a.w[0];
    if (word[0] == '/') word.erase(0, 1);
    try {
        gravity(a, h, r);
    } catch (const Fail &f) {
        r.ok = false;
        r.lines = {f.text};
    }
    return r;
}
} // namespace gravityapi
