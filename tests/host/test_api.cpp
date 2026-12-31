// SPDX-License-Identifier: MIT
// The interface as another mod uses it: through gravityapi.hpp, from several threads, with nonsense, across worlds.
#include "fake_game.h"
#include <gravityapi/gravityapi.hpp>
extern "C" const GravityApi *GravityAPI_Get(std::uint32_t abi);
using gravity::Direction;
using gravity::Result;

int main() {
    Game g("gravityapi_api");
    Runtime &r = g.r;
    g.local->tn = {0, -90, 0, -90};
    const auto rest = [&] { g.ahead = 0; g.home(); g.tick(80); };

    printf("connecting\n");
    gravity::Connection c;
    CHECK(!c && c.setGravity(1, Direction::Up) == Result::NoApi && c.problem() == "not connected");
    CHECK(!c.open("no spaces allowed") && c.problem().find("bad argument") != std::string::npos);
    CHECK(c.open("test.one", "1.2") && c && c.state() == gravity::State::NoWorld);
    CHECK(GravityAPI_Get(99) == nullptr && std::string(c.raw()->version()) == GRAVITYAPI_VERSION && c.raw()->struct_size == sizeof(GravityApi));
    std::vector<int> seen;
    std::string opened;
    bool reads = false;
    auto life = c.onEvents(GRAVITY_MASK(GRAVITY_EVENT_WORLD_OPENED) | GRAVITY_MASK(GRAVITY_EVENT_WORLD_CLOSED) | GRAVITY_MASK(GRAVITY_EVENT_STATE), [&](const gravity::Event &e) {
        seen.push_back(e.type);
        if (e.type == GRAVITY_EVENT_WORLD_OPENED) { reads = c.ready() && c.player() == kHost; opened = std::to_string(e.entity); } // everything may be called here
    });
    CHECK(c.setGravity(kHost, Direction::Up) == Result::NotReady && c.player() == 0 && !c.pose());
    g.tick(3);
    CHECK(seen == std::vector<int>{GRAVITY_EVENT_WORLD_OPENED} && reads && opened == std::to_string(kHost));
    r.watch(); r.deliver();
    CHECK(seen.back() == GRAVITY_EVENT_STATE && c.ready());

    printf("own gravity, pose and events\n");
    std::vector<std::pair<int, int>> turns;
    double fell = 0;
    int ticks = 0, left = 0;
    auto all = c.onEvents(GRAVITY_ALL_EVENTS, [&](const gravity::Event &e) {
        if (e.type == GRAVITY_EVENT_CHANGED && e.entity == kHost) turns.emplace_back(e.old_direction, e.direction);
        if (e.type == GRAVITY_EVENT_LANDED) fell = e.value;
        ticks += e.type == GRAVITY_EVENT_TICK;
        left += e.type == GRAVITY_EVENT_LEFT_GROUND;
    });
    CHECK(c.setGravity(kHost, Direction::Up, .5) == Result::Ok);
    g.tick(100);
    CHECK(ticks == 100 && left == 1 && turns.size() == 1 && turns[0] == std::pair{0, 1});
    printf("  fell %.1f blocks up\n", fell);
    CHECK(fell > 7 && fell < 9);
    if (const auto p = c.pose()) {
        CHECK(p->turned && p->grounded && p->direction == GRAVITY_UP && p->up.y < -.99);
        CHECK(std::abs(p->feet.y - 74) < .01 && std::abs(p->eye.y - (74 - 1.62)) < .11 && p->height == 1.8);
        CHECK((p->toWorld({0, 1, 0}) - gravity::Vec3(p->up)).length() < 1e-6 && (p->toOwn(p->up) - gravity::Vec3(0, 1, 0)).length() < 1e-6);
        CHECK(std::abs(gravity::Vec3(p->look).length() - 1) < 1e-6);
    } else CHECK(false);
    CHECK(c.gravityOf(kHost)->acting() == Direction::Up && c.gravityOf(kHost)->strength == .5 && std::string(c.gravityOf(kHost)->source) == "own");
    CHECK(c.resetGravity(kHost) == Result::Ok);
    all.reset();
    rest();
    CHECK(ticks == 100); // no more calls
    CHECK(!c.pose()->turned);

    printf("overrides beat everything and end\n");
    {
        auto zone = c.addZone({"wall", 0, {-20, 60, -20}, {20, 80, 20}, Direction::East, 1, 0});
        CHECK(zone);
        g.tick(3);
        CHECK(std::string(c.gravityOf(kHost)->source) == "zone \"test.one:wall\"");
        auto first = c.overrideGravity(kHost, Direction::Up), second = c.overrideGravity(kHost, Direction::North, 2, 5);
        g.tick(1);
        CHECK(c.gravityOf(kHost)->acting() == Direction::North && c.gravityOf(kHost)->strength == 2);
        g.tick(8);
        CHECK(c.gravityOf(kHost)->acting() == Direction::Up && std::string(c.gravityOf(kHost)->source) == "override \"test.one\"");
        first.reset();
        g.tick(2);
        CHECK(c.gravityOf(kHost)->acting() == Direction::East);
        gravity::Zone to{"wall", 0, {-20, 60, -20}, {20, 80, 20}, Direction::Up, 3, 1};
        CHECK(c.updateZone(zone, to) == Result::Ok);
        g.tick(2);
        CHECK(c.gravityOf(kHost)->acting() == Direction::Up && c.gravityOf(kHost)->strength == 3);
        Result again{};
        CHECK(!c.addZone(to, &again) && again == Result::BadArgument); // the name is taken
    }
    g.tick(2);
    CHECK(std::string(c.gravityOf(kHost)->source) == "zone \"test.one:wall\""); // for a moment, so that borders do not flicker
    g.tick(8);
    CHECK(c.gravityOf(kHost)->acting() == Direction::Down); // handles are gone, so are their things
    rest();

    printf("entities\n");
    (void)c.entitiesNear({0, 64, 0}, 30);
    g.tick(6);
    const auto cows = c.entitiesNear({-3, 64, -3}, 5, "minecraft:cow");
    CHECK(cows.size() == 1 && cows[0].id == kCow && cows[0].movable && !cows[0].is_player && std::string(cows[0].type) == "minecraft:cow");
    CHECK(c.entitiesNear({0, 64, 0}, 30).size() == 3);
    CHECK(c.setGravity(kGuest, Direction::Up) == Result::NotPossible && c.setGravity(4711, Direction::Up) == Result::NotFound);
    int cowTurned = 0;
    auto cowEvents = c.on(GRAVITY_EVENT_CHANGED, [&](const gravity::Event &e) { cowTurned += e.entity == kCow; });
    c.overrideGravity(kCow, Direction::Up, 1, 60).release();
    g.tick(58);
    CHECK(feetOf(*g.cow).y > 71 && c.gravityOf(kCow)->acting() == Direction::Up && cowTurned == 1);
    g.tick(80);
    CHECK(feetOf(*g.cow).y < 65 && c.gravityOf(kCow)->acting() == Direction::Down && cowTurned == 2);
    CHECK(c.push(kCow, {0, .8, 0}) == Result::Ok);
    g.tick(3);
    CHECK(feetOf(*g.cow).y > 64.5);
    CHECK(c.giveEffect(kCow, gravity::Effect::Up, 40) == Result::Ok);
    g.tick(30);
    CHECK(feetOf(*g.cow).y > 66 && c.clearEffects(kCow) == Result::Ok);
    g.tick(60);
    CHECK(c.push(kHost, {0, .6, 0}) == Result::Ok);
    g.tick(2);
    CHECK(feetOf(*g.local).y > 64.3); // also when the game walks him
    rest();

    printf("plates and generators\n");
    {
        std::vector<gravity::Handle> plates;
        for (int y = 64; y < 68; y++) for (int z = 1; z < 5; z++) plates.push_back(c.addPlate({0, {4, y, z}, Direction::East, 3}));
        g.tick(40);
        CHECK(std::string(c.gravityOf(kHost)->source) == "gravity plating" && feetOf(*g.local).x > 4);
    }
    rest();
    {
        auto planet = c.addGenerator({0, {2, 74, 2}, 30, std::nullopt});
        g.tick(80);
        CHECK(feetOf(*g.local).y > 71 && c.enableGenerator(planet, false) == Result::Ok);
        g.tick(80);
        CHECK(feetOf(*g.local).y < 64.1);
    }
    CHECK(c.setDimensionStrength(0, .5) == Result::Ok && c.dimensionStrength(0) == .5);
    g.tick(2);
    CHECK(c.gravityOf(kHost)->strength == .5 && c.setDimensionStrength(0, 1) == Result::Ok);
    rest();

    printf("modifiers\n");
    {
        gravity::Connection other;
        CHECK(other.open("test.two"));
        int calls = 0, cowCalls = 0;
        bool clean = true;
        auto half = c.modify(gravity::Targets::LocalPlayer, [&](gravity::ModifierContext &x) { calls++; clean &= x.is_local_player && x.entity == kHost && std::string(x.type) == "minecraft:player"; x.strength *= .5; }, 1);
        auto turn = other.modify(gravity::Targets::All, [&](gravity::ModifierContext &x) { if (x.entity == kCow) { cowCalls++; clean &= std::string(x.type) == "minecraft:cow"; } else clean &= x.strength == .5 && std::string(x.source) == "modifier \"test.one\""; x.strength = -x.strength; }, 2);
        g.tick(60);
        CHECK(calls == 60 && cowCalls == 60 && clean);
        CHECK(c.gravityOf(kHost)->acting() == Direction::Up && c.gravityOf(kHost)->strength == .5 && std::string(c.gravityOf(kHost)->source) == "modifier \"test.two\"");
        CHECK(feetOf(*g.cow).y > 71);
        CHECK(r.mods() == (std::vector<std::string>{"test.one 1.2", "test.two"}));
        other.close(); // takes its modifier along; the handle knows
        g.tick(2);
        CHECK(c.gravityOf(kHost)->acting() == Direction::Down && c.gravityOf(kHost)->strength == .5);
        auto nonsense = c.modify(gravity::Targets::LocalPlayer, [&](gravity::ModifierContext &x) { x.direction = 77; x.strength = NAN; }, 9);
        g.tick(2);
        CHECK(c.gravityOf(kHost)->strength == .5);
    }
    rest();

    printf("a listener that ends itself, a connection that ends inside its own callback\n");
    {
        gravity::Handle once;
        int n = 0;
        once = c.on(GRAVITY_EVENT_TICK, [&](const gravity::Event &) { n++; once.reset(); });
        g.tick(5);
        CHECK(n == 1);
        auto dying = std::make_unique<gravity::Connection>();
        CHECK(dying->open("test.dying"));
        int m = 0;
        auto h = dying->on(GRAVITY_EVENT_TICK, [&](const gravity::Event &) { m++; dying->close(); });
        g.tick(5);
        CHECK(m == 1 && r.mods().size() == 1);
    }

    printf("closing waits for callbacks\n");
    {
        std::atomic<bool> in{}, out{};
        gravity::Connection slow;
        CHECK(slow.open("test.slow"));
        auto h = slow.on(GRAVITY_EVENT_TICK, [&](const gravity::Event &) { in = true; std::this_thread::sleep_for(std::chrono::milliseconds(120)); out = true; });
        std::thread closer([&] { while (!in) std::this_thread::yield(); slow.close(); CHECK(out); });
        g.tick(1);
        closer.join();
    }

    printf("wrong arguments\n");
    {
        const GravityApi *a = c.raw();
        GravityHandle h = 7;
        GravityZoneDesc z{sizeof z, 0, {0, 0, 0}, {1, 1, 1}, 1, 1, 0, nullptr};
        CHECK(a->add_zone(c.client(), nullptr, &h) == GRAVITY_BAD_ARGUMENT);
        for (auto change : std::initializer_list<void (*)(GravityZoneDesc &)>{[](auto &x) { x.struct_size = 4; }, [](auto &x) { x.max.x = -1; }, [](auto &x) { x.min.y = NAN; }, [](auto &x) { x.direction = 6; }, [](auto &x) { x.strength = -1; }, [](auto &x) { x.strength = INFINITY; }, [](auto &x) { x.name = "a\nb"; }, [](auto &x) { x.name = "a name that is much longer than 32 characters"; }}) {
            GravityZoneDesc bad = z;
            change(bad);
            CHECK(a->add_zone(c.client(), &bad, &h) == GRAVITY_BAD_ARGUMENT);
        }
        CHECK(a->add_zone(c.client(), &z, nullptr) == GRAVITY_OK); // no handle wanted
        CHECK(a->add_zone(nullptr, &z, &h) == GRAVITY_NOT_FOUND && a->remove(c.client(), 0) == GRAVITY_NOT_FOUND && a->remove(c.client(), 999999) == GRAVITY_NOT_FOUND);
        CHECK(a->set_gravity(c.client(), kHost, 6, 1) == GRAVITY_BAD_ARGUMENT && a->set_gravity(c.client(), kHost, 1, 21) == GRAVITY_BAD_ARGUMENT);
        CHECK(a->add_override(c.client(), kHost, 1, 1, 0, &h) == GRAVITY_BAD_ARGUMENT && a->give_effect(c.client(), kHost, 10, 5, 1) == GRAVITY_BAD_ARGUMENT);
        CHECK(a->add_velocity(c.client(), kHost, {NAN, 0, 0}) == GRAVITY_BAD_ARGUMENT && a->command(c.client(), "/time set day") == GRAVITY_BAD_ARGUMENT);
        CHECK(a->add_listener(c.client(), 0, nullptr, nullptr, &h) == GRAVITY_BAD_ARGUMENT && a->get_pose(nullptr) == GRAVITY_BAD_ARGUMENT);
        GravityPose old{}; // an older mod with a shorter struct: nothing behind it is touched
        old.struct_size = 16;
        old.dimension = 1234;
        CHECK(a->get_pose(&old) == GRAVITY_OK && old.dimension == 1234 && old.struct_size == 16);
        gravity::Connection stranger;
        CHECK(stranger.open("test.stranger"));
        auto mine = c.addZone({"mine", 0, {90, 0, 90}, {99, 9, 99}});
        CHECK(stranger.raw()->remove(stranger.client(), mine.id()) == GRAVITY_NOT_FOUND); // not his
        CHECK(c.command("/gravity set strength 0.8") == Result::Ok);
        g.tick(1);
        CHECK(c.gravityOf(kHost)->own_strength == .8 && c.resetGravity(kHost) == Result::Ok);
    }

    printf("worlds come and go\n");
    seen.clear();
    auto left2 = c.addZone({"left behind", 0, {0, 0, 0}, {200, 200, 200}, Direction::Up});
    CHECK(left2 && c.setGravity(kHost, Direction::Down, .9) == Result::Ok);
    g.tick(2);
    r.save(true);
    {
        std::ifstream in(g.dir / "worlds" / "world.json");
        const std::string file((std::istreambuf_iterator<char>(in)), {});
        CHECK(file.find("left behind") == std::string::npos && file.find("0.9") != std::string::npos); // things of mods are not saved, his own gravity is
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2200));
    r.watch(); r.deliver();
    CHECK(seen == (std::vector<int>{GRAVITY_EVENT_WORLD_CLOSED, GRAVITY_EVENT_STATE}) && c.state() == gravity::State::NoWorld);
    g.tick(2);
    CHECK(seen.back() == GRAVITY_EVENT_WORLD_OPENED && std::string(c.gravityOf(kHost)->source) == "own");
    CHECK(c.updateZone(left2, {"left behind", 0, {0, 0, 0}, {1, 1, 1}}) == Result::NotFound);
    r.settings.enabled = false;
    r.watch(); r.deliver();
    CHECK(c.state() == gravity::State::Disabled && c.setGravity(kHost, Direction::Up) == Result::NotReady);
    r.settings.enabled = true;
    g.tick(2);
    r.watch(); r.deliver();
    CHECK(c.ready() && std::count(seen.begin(), seen.end(), GRAVITY_EVENT_WORLD_OPENED) == 2); // also after a short pause

    printf("many threads\n");
    {
        std::atomic<bool> stop{};
        std::vector<std::thread> threads;
        for (int k = 0; k < 4; k++) threads.emplace_back([&, k] {
            for (int n = 0; !stop; n++) {
                gravity::Connection x;
                if (!x.open("thread." + std::to_string(k))) continue;
                auto a = x.addZone({"z", 0, {(double)k, 64, 0}, {k + 1., 70, 5}, static_cast<Direction>(n % 6)});
                auto b = x.on(GRAVITY_EVENT_TICK, [&x](const gravity::Event &) { (void)x.pose(); });
                auto d = x.modify(gravity::Targets::All, [](gravity::ModifierContext &m) { m.strength *= .99; });
                auto o = x.overrideGravity(kHost, static_cast<Direction>((n + k) % 6), 1, 2);
                (void)x.gravityOf(kHost);
                (void)x.entitiesNear({0, 64, 0}, 20);
                (void)r.status();
                if (n % 2) x.close();
            }
        });
        g.tick(300);
        stop = true;
        for (auto &t : threads) t.join();
    }
    g.tick(1);
    CHECK(std::string(c.gravityOf(kHost)->source).find("\"\"") == std::string::npos); // a field that lingers still has its name
    g.tick(8);
    CHECK(r.mods().size() == 1 && c.gravityOf(kHost)->acting() == Direction::Down);
    return report("api");
}
