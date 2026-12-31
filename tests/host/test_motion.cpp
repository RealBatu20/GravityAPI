// SPDX-License-Identifier: MIT
#include "gravityapi/core/Motion.h"
#include "check.h"
#include <random>
#include <set>
#include <tuple>
using namespace gravityapi;

struct Blocks : World {
    std::set<std::tuple<int, int, int>> solid, slime, water;
    std::set<std::tuple<int, int, int>> slab;
    void fill(int x0, int y0, int z0, int x1, int y1, int z1) { for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) solid.insert({x, y, z}); }
    void boxes(const Box &a, const std::function<void(const Box &)> &out) override {
        const auto lo = BlockPos::of(a.lo), hi = BlockPos::of(a.hi);
        for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) {
            if (solid.count({x, y, z}) || slime.count({x, y, z})) out({{(double)x, (double)y, (double)z}, {x + 1., y + 1., z + 1.}});
            if (slab.count({x, y, z})) out({{(double)x, (double)y, (double)z}, {x + 1., y + .5, z + 1.}});
        }
    }
    BlockTraits block(const BlockPos &p) override {
        BlockTraits t;
        t.solid = solid.count({p.x, p.y, p.z});
        t.water = water.count({p.x, p.y, p.z});
        if (slime.count({p.x, p.y, p.z})) { t.bounce = 1; t.friction = .8; }
        return t;
    }
};

static void run(Mover &c, World &w, const Settings &s, Body &b, int n) {
    for (int i = 0; i < n; i++) { c.tick(w, s, b, true); b.yaw += c.yawShift; c.yawShift = 0; }
}

int main() {
    const Settings s;
    for (int yaw = -88; yaw <= -4; yaw += 7) { // around a beam one block wide, at any slant: never held on an edge
        Blocks w;
        w.fill(0, 70, 0, 260, 70, 0);
        Mover c;
        c.keepTwist = true;
        c.setEnabled(true);
        c.reset({.5, 71, .5});
        Body b;
        b.yaw = yaw;
        b.forward = 1;
        int slanted = 0, longest = 0, off = 0;
        for (int i = 0; i < 600; i++) {
            run(c, w, s, b, 1);
            const Vec3 u = c.up();
            slanted = std::max(std::abs(u.y), std::abs(u.z)) < .985 ? slanted + 1 : 0;
            longest = std::max(longest, slanted);
            off += !c.attached;
        }
        CHECK(longest < 130 && (yaw < -80 || longest < 30));
        CHECK(off == 0);
    }
    { // room 12 x 12 x 12 with solid shell
        Blocks w;
        w.fill(-1, -1, -1, 12, 12, 12);
        for (int x = 0; x < 12; x++) for (int y = 0; y < 12; y++) for (int z = 0; z < 12; z++) w.solid.erase({x, y, z});
        Mover c;
        c.reset({6, 0, 6});
        c.setEnabled(true);
        Body b;
        run(c, w, s, b, 5);
        CHECK(c.attached);
        NEAR(c.feet.y, 0, 1e-6);
        b.forward = 1; // yaw 0 = +z, into the south wall
        int wall = 0, ceiling = 0, back = 0, floor = 0;
        for (int i = 0; i < 700; i++) {
            run(c, w, s, b, 1);
            CHECK(w.free(c.box().grow(-1e-4)));
            if (c.axis == Dir::North && !wall) wall = i;
            if (c.axis == Dir::Down && wall && !ceiling) ceiling = i;
            if (c.axis == Dir::South && ceiling && !back) back = i;
            if (c.axis == Dir::Up && back && !floor) floor = i;
        }
        CHECK(wall && ceiling && back && floor); // all the way round without letting go
        std::printf("round trip: wall %d ceiling %d wall %d floor %d\n", wall, ceiling, back, floor);
    }
    { // gravity up: falls to the ceiling and is hurt like after a fall of that height
        Blocks w;
        w.fill(-5, -1, -5, 5, -1, 5);
        w.fill(-5, 12, -5, 5, 12, 5);
        Mover c;
        c.reset({.5, 0, .5});
        c.setGravity(Dir::Up, 1);
        Body b;
        double hurt = 0;
        for (int i = 0; i < 80; i++) { run(c, w, s, b, 1); hurt += c.hurt; c.hurt = 0; }
        CHECK(c.attached && c.axis == Dir::Down);
        NEAR(c.feet.y, 12, 1e-3);
        NEAR(hurt, 8, 1.01); // about 10.2 blocks
        NEAR(c.up().y, -1, 1e-6);
        const Vec3 e = c.eyeAt(1);
        NEAR(e.y, 12 - 1.62, .01);
        // walking: forward on the ceiling is one block per 4.6 ticks as on a floor
        b.forward = 1;
        run(c, w, s, b, 15);
        const Vec3 from = c.feet;
        run(c, w, s, b, 5);
        NEAR((c.feet - from).len() / 5, .2158, .01); // 4.317 blocks per second
        c.setGravity(Dir::Down, 1);
        b.forward = 0;
        run(c, w, s, b, 60);
        NEAR(c.feet.y, 0, 1e-3);
        CHECK(!c.needed());
        CHECK(c.frame.identity());
    }
    { // gravity turns round: the eye swings about the body, it does not leap to the other end of the hitbox
        Blocks w;
        w.fill(-5, -1, -5, 5, -1, 5);
        w.fill(-5, 8, -5, 5, 8, 5);
        Mover c;
        c.keepTwist = true;
        c.reset({.5, 0, .5});
        Body b;
        run(c, w, s, b, 3);
        for (Dir d : {Dir::Up, Dir::Down}) {
            c.setGravity(d, 1);
            Vec3 last = c.eyeAt(1);
            double most = 0;
            for (int i = 0; i < 60; i++) {
                run(c, w, s, b, 1);
                for (double t : {1 / 3., 2 / 3., 1.}) { const Vec3 e = c.eyeAt(t); most = std::max(most, (e - last).len()); last = e; }
            }
            std::printf("gravity %s: the eye moves at most %.2f from picture to picture\n", name(d), most);
            CHECK(most < .32); // it was 1.2
            NEAR(std::abs(c.eyeAt(1).y - c.feet.y), 1.62, .02);
        }
    }
    { // plain jump height is 1.25 blocks; with strength 0.165 six times as high
        for (double k : {1., .165}) {
            Blocks w;
            w.fill(-5, -1, -5, 5, -1, 5);
            Mover c;
            c.reset({.5, 0, .5});
            c.forced = true;
            c.setGravity(Dir::Down, k);
            Body b;
            run(c, w, s, b, 5);
            b.jump = true;
            double top = 0;
            for (int i = 0; i < 60; i++) { run(c, w, s, b, 1); top = std::max(top, c.feet.y); b.jump = false; }
            if (k == 1) NEAR(top, 1.252, .01);
            else CHECK(top > 4.5 && top < 5.5);
        }
    }
    { // steps: a slab on the ceiling is walked over, a full block with /climb is climbed
        Blocks w;
        w.fill(-3, 5, -20, 3, 5, 20);
        for (int x = -3; x <= 3; x++) w.solid.insert({x, 4, 6});
        Mover c;
        c.reset({.5, 3, .5});
        c.setGravity(Dir::Up, 1);
        Body b;
        run(c, w, s, b, 40);
        b.forward = 1;
        run(c, w, s, b, 80);
        CHECK(c.feet.z < 6.01); // no /climb: the block stops him
        c.setEnabled(true);
        run(c, w, s, b, 80);
        CHECK(c.feet.z > 7);
    }
    { // wall jump keeps the pose, then lands on his feet
        Blocks w;
        w.fill(-6, -1, -6, 6, -1, 6);
        w.fill(-6, 0, 3, 6, 9, 3);
        Mover c;
        c.reset({.5, 0, .5});
        c.setEnabled(true);
        Body b;
        b.forward = 1;
        run(c, w, s, b, 45);
        CHECK(c.axis == Dir::North);
        b.forward = 0;
        run(c, w, s, b, 10);
        b.jump = true;
        run(c, w, s, b, 1);
        b.jump = false;
        CHECK(!c.attached);
        run(c, w, s, b, 80);
        CHECK(c.attached && c.axis == Dir::Up);
        NEAR(c.feet.y, 0, 1e-3);
    }
    { // slime on a ceiling throws back
        Blocks w;
        for (int x = -3; x <= 3; x++) for (int z = -3; z <= 3; z++) w.slime.insert({x, 8, z});
        Mover c;
        c.reset({.5, 0, .5});
        c.setGravity(Dir::Up, 1);
        Body b;
        double hurt = 0, low = 99;
        bool touched = false;
        for (int i = 0; i < 60; i++) { run(c, w, s, b, 1); hurt += c.hurt; c.hurt = 0; touched |= c.feet.y > 7.9; if (touched) low = std::min(low, c.feet.y); }
        CHECK(touched && low < 4 && hurt == 0);
    }
    { // small player in a one block tunnel on a wall
        Blocks w;
        w.fill(-3, -1, -3, 3, -1, 3);
        Mover c;
        c.reset({.5, 0, .5});
        c.forced = true;
        Body b;
        b.w = .06; b.h = .18; b.eye = .162; b.motion = .1; b.step = .056;
        b.forward = 1;
        run(c, w, s, b, 60);
        CHECK(c.attached);
        NEAR(c.eyeAt(1).y, .162, .002);
        CHECK(c.feet.z > 1 && c.feet.z < 2.2);
        b.w = 1.8; b.h = 5.4; b.eye = 4.86; b.motion = 3;
        b.forward = 0;
        run(c, w, s, b, 20);
        NEAR(c.feet.y, 0, .01);
    }
    { // anything goes: random worlds and input never put him into a block or to infinity
        std::mt19937 r(7);
        for (int k = 0; k < 60; k++) {
            Blocks w;
            w.fill(-9, -9, -9, 9, 9, 9);
            for (int x = -8; x <= 8; x++) for (int y = -8; y <= 8; y++) for (int z = -8; z <= 8; z++) if (r() % 100 > 12) w.solid.erase({x, y, z});
            for (int x = -2; x <= 2; x++) for (int y = -2; y <= 3; y++) for (int z = -2; z <= 2; z++) w.solid.erase({x, y, z});
            Mover c;
            c.reset({.5, 0, .5});
            Body b;
            int inside = 0;
            for (int i = 0; i < 1500; i++) {
                if (r() % 60 == 0) c.setEnabled(r() % 3);
                if (r() % 90 == 0) c.setGravity(kDirs[r() % 6], (r() % 20) / 10.);
                if (r() % 8 == 0) { b.forward = int(r() % 3) - 1; b.left = int(r() % 3) - 1; b.jump = r() % 3 == 0; b.sneak = r() % 5 == 0; b.sprint = r() % 2; b.yaw += int(r() % 90) - 45; }
                run(c, w, s, b, 1);
                CHECK(c.feet.finite());
                if (!w.free(c.box().grow(-1e-3))) inside++;
                NEAR(c.frame.dot(c.frame), 1, 1e-6);
                const Vec3 f = c.feet;
                CHECK(std::abs(f.x) < 9.5 && std::abs(f.y) < 9.5 && std::abs(f.z) < 9.5);
            }
            CHECK(inside == 0);
        }
    }
    return report("climb");
}
