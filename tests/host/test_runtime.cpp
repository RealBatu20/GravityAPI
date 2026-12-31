// SPDX-License-Identifier: MIT
// The runtime in the make-believe game: movement, camera, animations, fields, items, files.
#include "fake_game.h"

int main() {
    Game g("gravityapi_runtime");
    Runtime &r = g.r;
    Being2 *local = g.local, *cowSeen = g.cowSeen, *server = g.server, *guest = g.guest, *cow = g.cow;

    printf("normal gravity stays the game's own\n");
    local->tn = {0, -90, 0, -90}; // looks along +x, at the wall
    g.tick(3);
    CHECK(r.state() == GRAVITY_STATE_READY);
    g.ahead = 1;
    g.tick(5);
    CHECK(!r.eyeOf(local->raw, 1)); // nothing taken over
    CHECK(feetOf(*local).x > 2.6 && !r.inView(local->raw) && !r.drawnTurned(local->raw));
    CHECK(!g.type("/time set day") && !g.type("/climb") && !g.type("/scale set 2"));

    printf("up to the ceiling\n");
    g.ahead = 0;
    g.home();
    CHECK(g.type("/gravity set direction up"));
    CHECK(gSaid.empty()); // the chat stays clean
    CHECK(g.type("/gravity get"));
    g.tick(1);
    CHECK(gSaid.size() == 1 && gSaid[0].find("gravity up") != std::string::npos);
    g.tick(80);
    CHECK(g.mine().direction == GRAVITY_UP && r.eyeOf(local->raw, 1).has_value());
    CHECK((feetOf(*server) - feetOf(*local)).len() < 1e-3); // the server follows
    CHECK(server->hurt == 5); // the fall hurt
    printf("  damage %.1f\n", server->damage);
    server->hurt = 0;
    CHECK(g.deepest == 0);
    local->tn = {0, 90, 0, 90};
    g.ahead = 1;
    g.tick(60);
    printf("%s", r.status().c_str());

    printf("steps, body and pose\n");
    CHECK(g.crawling == 0);
    {
        r.frame(nullptr);
        const auto *w = (float *)component(local->raw, 0xda4b8efd, 0x14), *b = (float *)component(local->raw, 0xd7f64bba, 8), *o = (float *)component(local->raw, 0x21ab4526, 8);
        printf("  legs %.2f at %.1f, body %.1f for a look of %.1f, bob %.3f, the game wanted to crawl %d times\n", w[2], w[3], b[0], local->tn.yaw, o[0], g.crawled);
        CHECK(w[2] > .5 && w[1] > .5);
        CHECK(std::abs(wrapDeg(b[0] - local->tn.yaw)) < 12);
        CHECK(o[0] > .03 && g.crawled == 0);
        const float at = w[3];
        g.tick(5);
        CHECK(w[3] > at + 2);
    }

    printf("camera under the ceiling\n");
    {
        const double yaw = local->tn.yaw;
        const auto [q, eye] = g.picture(0, yaw);
        const Vec3 ahead3 = q.turn({0, 0, -1}), right = q.turn({1, 0, 0}), up = q.turn({0, 1, 0});
        CHECK(up.y < -.99);
        CHECK((ahead3 - *r.viewOf(local->raw, 1)).len() < .01);
        CHECK(g.picture(0, yaw + 10).first.turn({0, 0, -1}).dot(right) > .1); // swipe right: to the right of the picture
        CHECK(g.picture(-10, yaw).first.turn({0, 0, -1}).dot(up) > .1);       // swipe up: up in the picture
        const Vec3 from = feetOf(*local);
        g.tick(5);
        CHECK((feetOf(*local) - from).unit().dot(ahead3) > .98); // forward: into the picture
        g.ahead = 0; g.side = 1;
        g.tick(12);
        const Vec3 mid = feetOf(*local);
        g.tick(5);
        CHECK((feetOf(*local) - mid).unit().dot(right) < -.98); // left is left
        g.ahead = 1; g.side = 0;
        g.tick(12);
        gThird = true;
        const auto [q3, back] = g.picture(0, yaw);
        CHECK(std::abs((back - *r.eyeOf(local->raw, 1)).len() - 4) < .3 && (back - *r.eyeOf(local->raw, 1)).dot(ahead3) < 0);
        gThird = false;
        // whatever the game believes about its upright box: the first person camera stays at the head
        const auto below = [&] { return 74 - g.picture(0, yaw).second.y; };
        printf("  the camera is %.2f below the ceiling\n", below());
        CHECK(std::abs(below() - 1.62) < .11);
        local->flags.insert(57); // "swimming" without water
        local->flags.insert(114);
        g.tick(6);
        CHECK(std::abs(below() - 1.62) < .11 && !local->flags.count(57) && !local->flags.count(114));
        float *shake = &field<float>(g.eye, 0x5c + 48);
        shake[1] = 1.44f; // the picture pushed towards the ceiling
        const auto e = r.cameraBefore(g.renderer);
        CHECK(std::abs(shake[1]) < .26f);
        field<Vec3f>(g.renderer, 0x628) = {field<float>(g.eye, 0x40), field<float>(g.eye, 0x44) + 1.5f, field<float>(g.eye, 0x48)};
        r.cameraAfter(e);
        CHECK(shake[1] == 1.44f && std::abs(field<float>(g.renderer, 0x62c) - e.eye.y) < 1e-4 && std::abs(field<float>(g.renderer, 0xfc8) + e.eye.y) < 1e-4);
        shake[1] = 0;
        CHECK(r.inView(local->raw)); // his bones move although the game's box is somewhere else
    }

    printf("drawing\n");
    {
        const Vec3f cam{1, 66, 1}, at{local->sv.pos.x - cam.x, local->sv.pos.y - cam.y, local->sv.pos.z - cam.z};
        CHECK(r.drawnTurned(local->raw));
        const auto m = r.drawMatrix(local->raw, cam, at);
        CHECK(m.has_value());
        if (m) { // the sole of the model has to lie on a block, his head has to be in the open
            const auto turned = [&](const Vec3 &p) { const auto &a = *m; const Vec3 q{p.x - cam.x, p.y - cam.y, p.z - cam.z}; return Vec3{a[0] * q.x + a[4] * q.y + a[8] * q.z + a[12] + cam.x, a[1] * q.x + a[5] * q.y + a[9] * q.z + a[13] + cam.y, a[2] * q.x + a[6] * q.y + a[10] * q.z + a[14] + cam.z}; };
            const Vec3 f = feetOf(*local), sole = turned(f), head = turned(f + Vec3{0, 1.8, 0}), eye = *r.eyeOf(local->raw, 0), up = (head - sole).unit();
            CHECK(std::abs((head - sole).len() - 1.8) < 1e-3);
            CHECK(g.inBlocks(sole - up * .15) && !g.inBlocks(sole + up * .15) && !g.inBlocks(head));
            CHECK((sole + up * 1.62 - eye).len() < .5);
        }
    }

    printf("every direction and back, picture by picture\n");
    g.ahead = 0;
    CHECK(g.type("/gravity reset"));
    g.home();
    g.tick(80);
    CHECK(!r.eyeOf(local->raw, 1)); // normal again: the game walks him
    for (const char *d : {"east", "up", "down", "up", "east", "down"}) {
        CHECK(g.type(std::string("/gravity set direction ") + d));
        Vec3 was = r.eyeOf(local->raw, 1).value_or(Vec3{local->sv.pos.x, local->sv.pos.y, local->sv.pos.z});
        double most = 0;
        for (int i = 0; i < 60; i++) {
            g.tick(1);
            for (double k : {.34, .67, 1.}) {
                gAlpha = (float)k;
                r.frame(g.renderer);
                const Vec3 e = r.eyeOf(local->raw, k) ? g.picture(0, local->tn.yaw).second : Vec3{local->sv.pos.x, local->sv.pos.y, local->sv.pos.z};
                if (i > 0 || k < .9) most = std::max(most, (e - was).len());
                was = e;
            }
        }
        gAlpha = 1;
        const Vec3 f = feetOf(*local);
        printf("  %-5s at %.2f %.2f %.2f, the eye moves at most %.2f a picture\n", d, f.x, f.y, f.z, most);
        CHECK(most < .5);
        CHECK(std::string(d) == "up" ? f.y > 71 : std::string(d) == "down" ? f.y < 64.01 : f.x > 3.7);
    }
    CHECK(server->hurt == 0 || server->hurt == 5);

    printf("damage of the game goes through\n");
    server->damage = 0;
    g.thread.run([&] { alignas(16) char s[0x40]{}; const std::string none; call<void>(DamageMake, s, 2, &none); struct { char x[64]{}; } o; call<Pair>(Hurt, server->raw, s, &o, (void *)nullptr, 4.f); });
    CHECK(server->damage == 4);

    printf("gravity of a cow\n");
    r.settings.hideChat = false;
    for (int i = 1; i < 20; i++) r.queue("/gravity set strength " + std::to_string(i * .1)); // a slider in motion
    gSaid.clear();
    g.tick(1);
    CHECK(gSaid.size() == 1 && gSaid[0].find("1.90") != std::string::npos);
    r.queue("/gravity reset");
    g.tick(1);
    CHECK(g.type("/gravity set up 1 @e[type=cow]"));
    g.tick(100);
    CHECK(feetOf(*cow).y > 70);
    r.drawnTurned(cowSeen->raw);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    g.tick(1);
    r.drawnTurned(cowSeen->raw);
    CHECK(r.drawnTurned(cowSeen->raw) && r.inView(cowSeen->raw));
    if (const auto c = r.drawMatrix(cowSeen->raw, {0, 0, 0}, cowSeen->sv.pos)) CHECK((*c)[5] < -.9);
    else CHECK(false);
    CHECK(g.type("/gravity reset @e[type=cow]"));
    g.tick(80);
    CHECK(feetOf(*cow).y < 65);

    printf("a zone\n");
    CHECK(g.type("/gravity zone add lift 0 64 0 4 73 4 up"));
    place2(*cow, {2, 64, 2});
    place2(*local, {2.5, 64, 2.5});
    place2(*server, {2.5, 64, 2.5});
    g.tick(120);
    CHECK(feetOf(*cow).y > 70);
    CHECK(std::string(g.mine().source) == "zone \"lift\"" && feetOf(*local).y > 71);
    CHECK(g.type("/gravity zone remove lift"));
    g.tick(60);
    CHECK(std::string(g.mine().source) == "own");

    printf("plating, generators and items\n");
    void *mode[4]{nullptr, server->raw}, *guestMode[4]{nullptr, guest->raw};
    const auto tap = [&](void **m, Stack &s, const BlockPos &at, Dir face, char *placed) {
        g.thread.run([&] {
            const auto u = r.useBefore(m, s.raw, &at, (int)face);
            const Vec3 v = vec(face);
            if (placed) gSet[{at.x + (int)v.x, at.y + (int)v.y, at.z + (int)v.z}] = placed;
            if (u.player) r.useAfter(u);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(320));
    };
    g.home();
    g.tick(20);
    give(gHand[0][0], "minecraft:stick", "Up Gravity Anchor");
    g.tick(60);
    CHECK(feetOf(*local).y > 71 && std::string(g.mine().source).find("anchor") != std::string::npos);
    give(gHand[0][0], "", "");
    g.tick(60);
    CHECK(feetOf(*local).y < 64.1);
    give(gHand[0][0], "minecraft:stick", "");
    CHECK(g.type("/gravity item changer up"));
    g.tick(1);
    CHECK(gHand[0][0].name == "Up Gravity Changer");
    tap(mode, gHand[0][0], {2, 63, 2}, Dir::Up, nullptr);
    g.tick(60);
    CHECK(feetOf(*local).y > 71 && g.mine().own_direction == GRAVITY_UP);
    give(gHand[0][0], "minecraft:stick", "Down Gravity Changer");
    tap(mode, gHand[0][0], {2, 63, 2}, Dir::Up, nullptr);
    g.tick(60);
    CHECK(feetOf(*local).y < 64.1);
    give(gHand[1][0], "minecraft:glow_lichen", "Gravity Plating 3"); // a friend puts plating on the wall at x = 5
    for (int y = 64; y < 68; y++) for (int z = 1; z < 5; z++) { const BlockPos at{5, y, z}; g.thread.run([&] { const auto u = r.useBefore(guestMode, gHand[1][0].raw, &at, (int)Dir::West); gSet[{4, y, z}] = gVein; if (u.player) r.useAfter(u); }); }
    g.home();
    g.tick(30);
    CHECK(std::string(g.mine().source) == "gravity plating" && feetOf(*local).x > 4);
    for (auto &[at, b] : gSet) if (b == gVein) b = gAir; // somebody breaks it
    g.tick(320);
    CHECK(std::string(g.mine().source) == "own" && std::abs(feetOf(*local).y - 64) < .1);
    gSet.clear();
    give(gHand[0][0], "", "");
    CHECK(g.type("/gravity effect give up 5"));
    g.tick(80);
    CHECK(feetOf(*local).y > 71);
    g.tick(90);
    CHECK(feetOf(*local).y < 64.1);
    CHECK(g.type("/gravity dimension -1"));
    g.tick(100);
    CHECK(feetOf(*local).y > 71 && feetOf(*cow).y > 70);
    CHECK(g.type("/gravity dimension 1"));
    g.tick(100);
    CHECK(feetOf(*local).y < 64.1 && feetOf(*cow).y < 65);

    printf("a teleport\n");
    CHECK(g.type("/gravity set strength 0.5"));
    g.tick(5);
    place2(*local, {-10, 64, -10});
    place2(*server, {-10, 64, -10});
    g.tick(5);
    CHECK((feetOf(*local) - Vec3{-10, 64, -10}).len() < .2);
    CHECK(g.type("/gravity reset"));
    g.tick(5);

    printf("the world's file\n");
    CHECK(g.type("/gravity zone add keep 100 64 100 104 73 104 east 2 5"));
    CHECK(g.type("/gravity set strength 0.7"));
    CHECK(g.type("/gravity effect give decrease 600"));
    g.tick(3);
    r.save(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(2300)); // left the world
    CHECK(r.state() == GRAVITY_STATE_NO_WORLD);
    r.clientTick(local->raw);
    CHECK(!r.eyeOf(local->raw, 1) && !g.type("/gravity get"));
    g.tick(5); // back again
    CHECK(r.state() == GRAVITY_STATE_READY && std::abs(g.mine().own_strength - .7) < 1e-9);
    gSaid.clear();
    CHECK(g.type("/gravity effect get") && g.type("/gravity zone list"));
    g.tick(2);
    CHECK(gSaid.size() == 3 && gSaid[0].find("ecrease") != std::string::npos && gSaid[2].find("keep: gravity east, strength 2.00, priority 5, from 100, 64, 100 to 104, 73, 104") != std::string::npos);

    printf("switched off\n");
    r.settings.enabled = false;
    g.tick(3);
    CHECK(!r.eyeOf(local->raw, 1) && !g.type("/gravity") && r.state() == GRAVITY_STATE_DISABLED);
    return report("runtime");
}
