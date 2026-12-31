// SPDX-License-Identifier: MIT
#include "gravityapi/core/Commands.h"
#include "check.h"
#include "gravityapi/core/Fields.h"
#include <cstring>
using namespace gravityapi;

struct Fake : CommandHost {
    Settings s;
    Zones z;
    std::map<long long, Pull> pulls;
    bool show{}, isOp = true;
    Target self() override { return {1, true, true, "Me"}; }
    bool op() override { return isOp; }
    std::vector<Target> select(const std::string &w, std::string &e) override {
        if (w == "@s") return {self()};
        if (w == "@e") return {self(), {2, false, false, "Cow"}, {3, false, false, "Bat"}};
        e = "nobody";
        return {};
    }
    const Settings &settings() override { return s; }
    int dimension() override { return 0; }
    Vec3 position() override { return {10.5, 64, -3.5}; }
    Zones &zones() override { return z; }
    void zonesChanged() override {}
    bool showZones(bool) override { return show = !show; }
    std::vector<std::string> mods() override { return {"some.mod 1.0"}; }
    Pull gravity(const Target &t) override { return pulls[t.id]; }
    bool setGravity(const Target &t, Dir d, double k) override { if (t.name == "Bat") return false; pulls[t.id] = {d, k, "", d, k}; return true; }
    std::optional<Dir> relative(const Target &t, const std::string &w) override { return w == "flip" ? std::optional(opposite(pulls[t.id].own)) : Dir::East; }
    double random() override { return .5; }
    Fields f;
    std::optional<Aim> look;
    std::map<long long, Effects> fx;
    std::string named;
    Fields &fields() override { return f; }
    void fieldsChanged() override { f.rebuild(); }
    std::optional<Aim> aim() override { return look; }
    bool ownEffects(const Target &t) override { return t.name != "Bat"; }
    Effects &effects(const Target &t) override { return fx[t.id]; }
    std::string nameHeld(const GravityItem &i) override { named = i.name(); return ""; }
};

int main() {
    { // commands
        Fake h;
        const auto run = [&](const char *l) { return runCommand(l, h); };
        CHECK(!run("/give @s apple").handled && !isOurs("/gravityy") && isOurs("  /gravity get") && !isOurs("/climb") && run("/gravity mods").lines.size() == 2);
        CHECK(run("/gravity set direction up").ok && h.pulls[1].own == Dir::Up);
        CHECK(run("/gravity set strength 0.165").ok && h.pulls[1].own == Dir::Up && h.pulls[1].ownStrength == .165);
        CHECK(run("/gravity set east 2").ok && h.pulls[1].own == Dir::East);
        CHECK(run("/gravity rotate flip").ok && h.pulls[1].own == Dir::West);
        CHECK(run("/gravity reset strength").ok && h.pulls[1].own == Dir::West && h.pulls[1].ownStrength == 1);
        CHECK(run("/gravity reset").ok && h.pulls[1].own == Dir::Down);
        CHECK(!run("/gravity set strength 21").ok && !run("/gravity set direction sideways").ok && !run("/gravity set strength nan").ok);
        const auto r = run("/gravity set direction up @e");
        CHECK(r.ok && r.lines.size() == 3 && h.pulls[2].own == Dir::Up); // Bat skipped
        CHECK(run("/gravity zone add \"my zone\" ~-2 ~ ~ 0 70 5 north 0.5 3").ok && h.z.all.size() == 1);
        NEAR(h.z.all[0].box.lo.x, 0, 0);
        NEAR(h.z.all[0].box.hi.x, 9, 0);
        CHECK(h.z.pick(0, {5, 65, 0}) && !h.z.pick(1, {5, 65, 0}) && !h.z.pick(0, {9.5, 65, 0}));
        CHECK(run("/gravity zone set \"my zone\" priority 9").ok && h.z.all[0].priority == 9);
        CHECK(run("/gravity zone list").lines.size() == 2);
        Zones again;
        again.load(nlohmann::json::parse(h.z.save().dump()));
        CHECK(again.save() == h.z.save());
        CHECK(run("/gravity zone remove \"my zone\"").ok && h.z.all.empty() && !run("/gravity zone remove x").ok);
        h.isOp = false;
        CHECK(!run("/gravity set direction up @e").ok && run("/gravity set direction up").ok);
        h.s.gravityForEveryone = false;
        CHECK(!run("/gravity set direction up").ok && run("/gravity").ok);
    }
    { // names of items: every one reads back as itself
        int n = 0;
        for (Dir d : kDirs) for (auto k : {GravityItem::Anchor, GravityItem::Changer, GravityItem::ChangerAoe}) {
            GravityItem i; i.kind = k; i.direction = d;
            const auto o = parseItem(i.name());
            CHECK(o && o->kind == k && o->direction == d); n++;
        }
        for (int e = 0; e < kEffects; e++) for (int level : {1, 3}) {
            GravityItem i; i.kind = GravityItem::Potion; i.effect = (Effect)e; i.level = level;
            const auto o = parseItem(i.name());
            CHECK(o && o->kind == GravityItem::Potion && o->effect == i.effect && o->level == level); n++;
        }
        for (int level : {1, 7, 64}) for (bool at : {true, false}) {
            GravityItem i; i.kind = GravityItem::Plating; i.level = level; i.attract = at;
            const auto o = parseItem(i.name());
            CHECK(o && o->kind == GravityItem::Plating && o->level == level && o->attract == at); n++;
        }
        CHECK(parseItem("Gravity Generator") && parseItem("Gravity Generator")->kind == GravityItem::Generator);
        for (const char *no : {"", "Diamond Sword", "Gravity", "Up", "Potion of", "Up Gravity", "Potion of Healing"}) if (parseItem(no)) { std::printf("  taken for an item: %s\n", no); CHECK(false); }
        CHECK(n == 44);
    }
    { // plating
        Fields f;
        Plate p; p.cell = {0, 64, 0}; p.side = Dir::East; p.level = 2;
        f.plates.push_back(p);
        f.rebuild();
        Situation s; s.feet = {.5, 64, .5}; s.head = {.5, 65.6, .5};
        Force r = f.resolve(s);
        CHECK(r.by == "plating" && r.direction == Dir::East && r.field);
        s.dimension = 1; CHECK(f.resolve(s).by.empty()); s.dimension = 0;
        s.feet.x = s.head.x = -3.5; CHECK(f.resolve(s).by.empty()); // out of reach
        s.feet.x = s.head.x = .5;
        f.plates[0].attract = false; f.rebuild();
        CHECK(f.resolve(s).direction == Dir::West);
        s.anchor = Dir::Up; CHECK(f.resolve(s).direction == Dir::Up && f.resolve(s).by == "anchor"); // an anchor counts most
        s.anchor.reset();
        // an inner corner: floor and wall; walking to the wall takes him there, walking away brings him back
        f.plates[0].attract = true; f.plates[0].level = 1;
        p.side = Dir::Down; p.level = 1; f.plates.push_back(p); f.rebuild();
        s.now = Dir::Down; s.grounded = true;
        CHECK(f.resolve(s).direction == Dir::Down);
        s.feet.x = s.head.x = .69; CHECK(f.resolve(s).direction == Dir::Down); s.walk = {1, 0, 0}; CHECK(f.resolve(s).direction == Dir::East);
        const auto j = nlohmann::json::parse(f.save().dump());
        Fields g; g.load(j);
        CHECK(g.save() == f.save() && g.plates.size() == 2 && g.resolve(s).direction == Dir::East);
        g.load(nlohmann::json::parse(R"({"plates":[1,{"side":99}],"generators":"x","dimensions":{"a":"b"}})")); // broken files do no harm
    }
    { // generators, dimensions, effects
        Fields f;
        Generator g; g.at = {0, 64, 0}; g.direction = Dir::Up; f.generators.push_back(g);
        Situation s; s.feet = {5.5, 70, .5}; s.head = {5.5, 71.6, .5};
        CHECK(f.resolve(s).direction == Dir::Up && f.resolve(s).by == "generator");
        f.generators[0].on = false; CHECK(f.resolve(s).by.empty());
        f.generators[0].on = true; f.generators[0].direction.reset(); // to the centre
        s.feet = {.5, 74, .5}; s.head = {.5, 75.6, .5}; CHECK(f.resolve(s).direction == Dir::Down);
        s.feet = {.5, 56, .5}; s.head = {.5, 54.4, .5}; CHECK(f.resolve(s).direction == Dir::Up);
        s.feet = {12.5, 64.5, .5}; s.head = {14.1, 64.5, .5}; CHECK(f.resolve(s).direction == Dir::West);
        s.feet = {40, 64, 0}; s.head = {40, 65.6, 0}; CHECK(f.resolve(s).by.empty());
        f.dimensions[0] = .5; f.multiplier = .5;
        NEAR(f.resolve(s).strength, .25, 1e-9);
        f.dimensions[0] = -1; f.multiplier = 1; // falls up
        CHECK(f.resolve(s).direction == Dir::Up && f.resolve(s).strength > 0);
        f.dimensions.clear();
        Effects e; s.effects = &e;
        e.give(Effect::West, 3, 1); CHECK(f.resolve(s).direction == Dir::West);
        e.give(Effect::Invert, 3, 1); CHECK(f.resolve(s).direction == Dir::East);
        e.tick(); e.tick(); CHECK(e.all.size() == 2);
        Effects back; back.load(nlohmann::json::parse(e.save().dump())); CHECK(back.save() == e.save() && back.all.size() == 2);
        e.tick(); CHECK(e.all.empty() && f.resolve(s).direction == Dir::Down);
        e.give(Effect::Increase, 9, 1); CHECK(f.resolve(s).strength > 1);
        e.all.clear(); e.give(Effect::Decrease, 9, 1); CHECK(f.resolve(s).strength < 1);
        e.all.clear(); e.give(Effect::Reverse, 9, 1); CHECK(f.resolve(s).direction == Dir::Up);
    }
    { // the new commands
        Fake h;
        const auto run = [&](const std::string &l) { const Reply r = runCommand(l, h); if (!r.ok) std::printf("  %s -> %s\n", l.c_str(), r.lines.empty() ? "" : r.lines[0].c_str()); return r.ok; };
        const auto fails = [&](const std::string &l) { return !runCommand(l, h).ok; };
        CHECK(fails("/gravity plate add 3")); // looks at nothing
        h.look = CommandHost::Aim{{3, 63, 3}, Dir::Up};
        CHECK(run("/gravity plate add 3 repulse") && h.f.plates.size() == 1 && h.f.plates[0].cell.y == 64 && h.f.plates[0].side == Dir::Down && !h.f.plates[0].attract && h.f.plates[0].level == 3);
        CHECK(run("/gravity plate set 5 attract") && h.f.plates.size() == 1 && h.f.plates[0].level == 5 && h.f.plates[0].attract);
        CHECK(run("/gravity plate list") && run("/gravity plate remove") && h.f.plates.empty() && run("/gravity plate clear"));
        CHECK(run("/gravity generator add 12 center") && h.f.generators.size() == 1 && !h.f.generators[0].direction && h.f.generators[0].radius == 12);
        CHECK(run("/gravity generator off") && !h.f.generators[0].on && run("/gravity generator on") && run("/gravity generator list") && run("/gravity generator remove") && h.f.generators.empty());
        CHECK(run("/gravity effect give up 30 2") && h.fx[1].all[Effect::Up].ticks == 600 && h.fx[1].all[Effect::Up].level == 2);
        CHECK(run("/gravity effect get") && run("/gravity effect clear") && h.fx[1].all.empty() && fails("/gravity effect give sideways"));
        CHECK(run("/gravity item anchor up") && h.named == "Up Gravity Anchor" && run("/gravity item plating 3 repulse") && parseItem(h.named)->level == 3);
        CHECK(run("/gravity item potion invert") && run("/gravity item aoe west") && run("/gravity item generator") && fails("/gravity item sword"));
        CHECK(run("/gravity dimension 0.5") && h.f.dimension(0) == .5 && run("/gravity dimension") && fails("/gravity dimension 21"));
        CHECK(run("/gravity set_dimension_gravity_strength 1") && run("/gravity view_dimension_info") && run("/gravity view"));
        CHECK(run("/gravity set_base_direction up") && h.pulls[1].own == Dir::Up && run("/gravity set_base_strength 2") && run("/gravity randomize_base_direction"));
        h.isOp = false;
        CHECK(fails("/gravity plate add") && fails("/gravity dimension 2"));
    }
    return report("core");
}
