// SPDX-License-Identifier: MIT
#pragma once
// A make-believe game: actors, registry, level and block source with the layout of 1.26.71.1, a client thread, a server
// thread and a plain vanilla walk. The runtime runs in it as it runs in the real one.
#include "registry.h"
#include "check.h"
#include "Runtime.h"
#include <condition_variable>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace gravityapi;
using namespace gravityapi::engine;
using namespace gravityapi::runtime;

namespace {
constexpr long long kHost = -4294967295ll, kGuest = 77, kCow = 1234;
struct Worker { // one thread that does what it is told
    std::mutex m; std::condition_variable c; std::function<void()> job; bool stop{};
    std::thread t{[this] { std::unique_lock l(m); for (;;) { c.wait(l, [&] { return job || stop; }); if (stop) return; job(); job = nullptr; c.notify_all(); } }};
    void run(std::function<void()> f) { std::unique_lock l(m); job = std::move(f); c.notify_all(); c.wait(l, [&] { return !job; }); }
    ~Worker() { { std::lock_guard l(m); stop = true; } c.notify_all(); t.join(); }
};
struct Being2 {
    alignas(16) char raw[0x800]{};
    StateVector sv{}; BoxF bx{}; Turn tn{};
    std::string name, kind;
    std::uint32_t type{}; float scale = 1, w = .6f, h = 1.8f, off = 0; bool alive = true; int hurt = 0; float damage = 0; std::set<int> flags;
};
std::map<const void *, Being2 *> gAll;
Being2 &of(const void *a) { return *gAll.at(a); }
void *gVt[0x800 / 8]{}, *gLevelVt[0xb00 / 8]{}, *gSourceVt[0x200 / 8]{}, *gDamageVt[32]{};
struct Obj { void **vt; bool client; int dim; };
Obj gServerLevel{gLevelVt, false, 0}, gClientLevel{gLevelVt, true, 0}, gServerSource{gSourceVt, false, 0}, gClientSource{gSourceVt, true, 0};
std::map<long long, Being2 *> gServerIds;
std::vector<std::string> gSaid;
bool gWall = true;
alignas(8) char gStone[0x100], gAir[0x100], gStoneType[0x200], gAirType[0x200], gVein[0x100], gVeinType[0x200], gLode[0x100], gLodeType[0x200];
std::map<std::tuple<int, int, int>, char *> gSet;
struct Stack { alignas(16) char raw[0xa0]{}; char type[0x200]{}; void *weak{type}; std::string kind, name; } gHand[2][2]; // [guest?][hand]
void give(Stack &s, const std::string &kind, const std::string &name) {
    s.kind = kind; s.name = name;
    field<const char *>(s.type, 0xf8) = s.kind.data(); field<size_t>(s.type, 0x100) = s.kind.size(); field<std::uint32_t>(s.type, 0x110) = 1;
    field<void *>(s.raw, 8) = kind.empty() ? nullptr : &s.weak; field<void *>(s.raw, 0x10) = &s; field<std::uint8_t>(s.raw, 0x22) = 1;
}
bool solid(const BlockPos &p) { if (const auto i = gSet.find({p.x, p.y, p.z}); i != gSet.end()) return i->second != gVein && i->second != gAir; return p.y < 64 || p.y >= 74 || (gWall && p.x >= 5); }

void place2(Being2 &b, const Vec3 &feet) {
    const float hw = b.w * b.scale / 2;
    b.sv.pos = {(float)feet.x, (float)feet.y + b.off, (float)feet.z};
    b.bx = {{(float)feet.x - hw, (float)feet.y, (float)feet.z - hw}, {(float)feet.x + hw, (float)feet.y + b.h * b.scale, (float)feet.z + hw}};
}
Vec3 feetOf(const Being2 &b) { return {(b.bx.lo.x + b.bx.hi.x) / 2., b.bx.lo.y, (b.bx.lo.z + b.bx.hi.z) / 2.}; }

Registry gClientReg, gServerReg, gCameraReg;
float gAlpha = 1;
bool gThird = false;
Being2 *make(Registry &r, std::uint32_t e, long long id, std::uint32_t type, const char *kind, const char *name, Obj &level, float off, float w, float h, const Vec3 &feet) {
    auto *b = new Being2;
    gAll[b->raw] = b;
    field<void *>(b->raw, 0) = gVt;
    field<void *>(b->raw, 0x10) = r.raw;
    field<std::uint32_t>(b->raw, 0x18) = e;
    field<void *>(b->raw, 0x1f0) = &level;
    field<void *>(b->raw, 0x230) = &b->sv;
    field<void *>(b->raw, 0x238) = &b->bx;
    field<void *>(b->raw, 0x240) = &b->tn;
    b->name = name; b->kind = kind; b->type = type; b->off = off; b->w = w; b->h = h;
    *(long long *)r.put(0x18f957af, 8, e, e) = id;
    *(std::uint64_t *)r.put(0xfc0dbbb5, 8, e, e) = (std::uint64_t)std::llabs(id);
    auto *d = (float *)r.put(0x5acd5a3e, 12, e, e); d[0] = 1; d[1] = w; d[2] = h;
    r.put(0xce6b34f6, 4, e, e); r.put(0xbabe7211, 8, e, e); r.put(0xd7f64bba, 8, e, e); r.put(0x018b1887, 0x64, e, e);
    r.put(0xda4b8efd, 0x14, e, e); r.put(0xcf59bfcf, 8, e, e); r.put(0x21ab4526, 8, e, e);
    place2(*b, feet);
    if (!level.client) gServerIds[id] = b;
    return b;
}
template <class F> void *ptr(F f) { return reinterpret_cast<void *>(f); }
void fakeGame() {
    gVt[0x178 / 8] = ptr(+[](void *a) { return of(a).alive; });
    gVt[0x728 / 8] = ptr(+[](void *, char *) {});
    gLevelVt[0x1f8 / 8] = ptr(+[](Obj *, long long id, bool) -> char * { const auto i = gServerIds.find(id); return i == gServerIds.end() ? nullptr : i->second->raw; });
    gLevelVt[0x9f0 / 8] = ptr(+[](Obj *l) { return l->client; });
    gSourceVt[0x10 / 8] = ptr(+[](Obj *, const BlockPos *p) -> char * { const auto i = gSet.find({p->x, p->y, p->z}); return i != gSet.end() ? i->second : solid(*p) ? gStone : gAir; });
    gSourceVt[0x28 / 8] = ptr(+[](Obj *, const BlockPos *) -> char * { return gAir; });
    gSourceVt[0x98 / 8] = ptr(+[](Obj *s) { return s->dim; });
    gSourceVt[0xf0 / 8] = ptr(+[](Obj *s, void *, const BoxF *b, bool, bool) {
        static thread_local std::vector<char *> out;
        out.clear();
        for (auto &[p, x] : gAll) if (field<Obj *>(x->raw, 0x1f0)->client == s->client && x->bx.lo.x <= b->hi.x && x->bx.hi.x >= b->lo.x && x->bx.lo.y <= b->hi.y && x->bx.hi.y >= b->lo.y && x->bx.lo.z <= b->hi.z && x->bx.hi.z >= b->lo.z) out.push_back(x->raw);
        return Pair{(std::uint64_t)out.data(), out.size()};
    });
    gDamageVt[0x68 / 8] = ptr(+[](char *s) { return field<long long>(s, 0x20); });
    field<void *>(gStone, 0x68) = gStoneType; field<void *>(gAir, 0x68) = gAirType;
    field<void *>(gVein, 0x68) = gVeinType; field<void *>(gLode, 0x68) = gLodeType;
    field<float>(gStone, 0xb0) = field<float>(gAir, 0xb0) = field<float>(gVein, 0xb0) = field<float>(gLode, 0xb0) = .6f;
    for (auto [t, n] : {std::pair{gStoneType, "minecraft:stone"}, {gAirType, "minecraft:air"}, {gVeinType, "minecraft:glow_lichen"}, {gLodeType, "minecraft:lodestone"}}) { field<const char *>(t, 0xd8) = n; field<size_t>(t, 0xe0) = strlen(n); field<std::uint32_t>(t, 0xf0) = 1; }
    static std::uint32_t ok = 1;
    gBase = (std::uintptr_t)&ok - 0x14416218;
    const auto set = [](Fn f, void *p) { gFn[f] = (std::uintptr_t)p; };
    set(SetPlace, ptr(+[](char *a, const Vec3f *p) { Being2 &b = of(a); place2(b, {p->x, p->y - b.off, p->z}); }));
    set(SetSpeed, ptr(+[](char *a, const Vec3f *p) { of(a).sv.delta = *p; }));
    set(GetScale, ptr(+[](char *a) { return of(a - 8).scale; }));
    set(SetScale, ptr(+[](char *a, float s) { of(a - 8).scale = s; for (auto &[p, x] : gAll) if (uniqueId(x->raw) == uniqueId(a - 8)) { const Vec3 f = feetOf(*x); x->scale = s; place2(*x, f); } }));
    set(SetSize, ptr(+[](char *a, float w, float h) { Being2 &b = of(a); const Vec3 f = feetOf(b); b.w = w; b.h = h; place2(b, f); }));
    set(StatusFlag, ptr(+[](char *a, int n) { return of(a).flags.count(n) > 0; }));
    set(StatusSet, ptr(+[](char *a, int n, bool on) { if (on) of(a - 8).flags.insert(n); else of(a - 8).flags.erase(n); }));
    set(CameraEntity, ptr(+[](void *) { Hidden64 h; h.v[1] = (std::uint64_t)gCameraReg.raw; h.v[2] = 5; h.v[3] = 1; return h; }));
    set(FrameAlpha, ptr(+[](void *) { return gAlpha; }));
    set(NameText, ptr(+[](char *a, int) -> const std::string * { return &of(a - 0x140).name; }));
    set(SourceOf, ptr(+[](char *a) -> void * { return field<Obj *>(a, 0x1f0)->client ? &gClientSource : &gServerSource; }));
    set(IsFlying, ptr(+[](char *) { return false; }));
    set(IsSpectator, ptr(+[](char *) { return false; }));
    set(EffectList, ptr(+[](char *) -> void * { static void *none[3]; return none; }));
    set(Vehicle, ptr(+[](char *) -> void * { return nullptr; }));
    set(ActorType, ptr(+[](char *a) { return of(a).type; }));
    set(ActorInfo, ptr(+[](char *a) -> char * { alignas(8) static thread_local char i[0x100]; field<const char *>(i, 0x68) = of(a).kind.data(); field<size_t>(i, 0x70) = of(a).kind.size(); field<std::uint32_t>(i, 0x80) = 1; return i; }));
    set(InterpPlace, ptr(+[](char *a, float) { return of(a).sv.pos; }));
    set(Collision, ptr(+[](char *b, void *, const BlockPos *p, const BoxF *, void *out, void *) {
        struct V { BoxF *b, *e, *c; } &v = *(V *)out;
        if (b != gStone && b != gLode) return false;
        if (v.e == v.c) { const size_t n = (size_t)(v.e - v.b); auto *x = (BoxF *)realloc(v.b, (n + 8) * sizeof(BoxF)); v = {x, x + n, x + n + 8}; }
        *v.e++ = {{(float)p->x, (float)p->y, (float)p->z}, {(float)p->x + 1, (float)p->y + 1, (float)p->z + 1}};
        return true;
    }));
    set(HeldItem, ptr(+[](char *a, int hand) -> void * { return gHand[of(a).name != "Batu"][hand].raw; }));
    set(TagFind, ptr(+[](char *tag, const char *, size_t) -> void * { return ((Stack *)tag)->name.empty() ? nullptr : tag; }));
    set(TagText, ptr(+[](char *tag, const char *, size_t) -> const std::string * { return &((Stack *)tag)->name; }));
    set(ItemCopy, ptr(+[](char *to, char *from) { memcpy(to, from, 0x40); }));
    set(ItemName, ptr(+[](char *s, const std::string *t) { field<std::string *>(s, 0x40) = new std::string(*t); }));
    set(ItemEnd, ptr(+[](char *s) { delete field<std::string *>(s, 0x40); }));
    gVt[0x278 / 8] = ptr(+[](char *a, char *s) { Stack &h = gHand[of(a).name != "Batu"][0]; give(h, h.kind, *field<std::string *>(s, 0x40)); });
    set(SystemText, ptr(+[](const std::string *s) { gSaid.push_back(*s); return TextPacket{}; }));
    set(TextEnd, ptr(+[](void *) {}));
    set(DamageMake, ptr(+[](char *b, int cause, const std::string *) { field<void *>(b, 0) = gDamageVt; field<int>(b, 8) = cause; field<long long>(b, 0x20) = -1; }));
    set(Hurt, ptr(+[](char *a, char *source, void *, void *, float n) { if (!gravityapi::runtime::runtime().hurts(a, source)) return Pair{}; of(a).hurt = field<int>(source, 8); of(a).damage += n; return Pair{1, 1}; }));
}

/// The room is 10 high: floor at 64, ceiling at 74, a wall at x = 5.
struct Game {
    Runtime &r = gravityapi::runtime::runtime();
    std::filesystem::path dir;
    Being2 *local, *cowSeen, *server, *guest, *cow;
    Worker thread;
    float ahead = 0, side = 0;
    bool jump = false;
    double deepest = 0;
    int crawled = 0, crawling = 0;
    char *eye{};
    char renderer[0x1200]{};
    void *client[2]{}, *vt[0x600 / 8]{};

    explicit Game(const char *name) : dir(std::filesystem::temp_directory_path() / name) {
        setvbuf(stdout, nullptr, _IONBF, 0);
        fakeGame();
        std::filesystem::remove_all(dir);
        r.open(dir);
        r.setState(GRAVITY_STATE_READY, "");
        local = make(gClientReg, 1, kHost, 0x13f, "minecraft:player", "Batu", gClientLevel, 1.62f, .6f, 1.8f, {2.5, 64, 2.5});
        cowSeen = make(gClientReg, 2, kCow, 0x130b, "minecraft:cow", "", gClientLevel, 0, .9f, 1.3f, {-3, 64, -3});
        server = make(gServerReg, 1, kHost, 0x13f, "minecraft:player", "Batu", gServerLevel, 1.62f, .6f, 1.8f, {2.5, 64, 2.5});
        guest = make(gServerReg, 3, kGuest, 0x13f, "minecraft:player", "Friend", gServerLevel, 1.62f, .6f, 1.8f, {0, 64, 0});
        cow = make(gServerReg, 2, kCow, 0x130b, "minecraft:cow", "", gServerLevel, 0, .9f, 1.3f, {-3, 64, -3});
        vt[0x5c0 / 8] = ptr(+[](void *) { return gThird; });
        client[0] = vt;
        field<void *>(renderer, 0x1100) = client;
        eye = gCameraReg.put(0x4f6047c7, 0x120, 5, 5);
    }
    static bool inBlocks(const Vec3 &p) { return solid(BlockPos::of(p)); }
    void home() { place2(*local, {2.5, 64, 2.5}); place2(*server, {2.5, 64, 2.5}); place2(*cow, {-3, 64, -3}); local->sv.delta = {}; }
    bool type(const std::string &line) { struct { std::string s; void *origin; } c{line, nullptr}; return r.command(&c).has_value(); }
    GravityInfo mine() { GravityInfo i{}; i.struct_size = sizeof i; r.gravityOf(kHost, &i); return i; }
    /// The game's camera for a look, then what is drawn.
    std::pair<Quat, Vec3> picture(double pitch, double yaw) {
        const Quat q = Quat::axisAngle({0, 1, 0}, (180 - yaw) * kRad) * Quat::axisAngle({1, 0, 0}, -pitch * kRad);
        const float in[4] = {(float)q.x, (float)q.y, (float)q.z, (float)q.w};
        std::memcpy(eye + 0x30, in, 16);
        const auto e = r.cameraBefore(renderer);
        const Quat out{field<float>(eye, 0x30), field<float>(eye, 0x34), field<float>(eye, 0x38), field<float>(eye, 0x3c)};
        const Vec3 at{field<float>(eye, 0x40), field<float>(eye, 0x44), field<float>(eye, 0x48)};
        r.cameraAfter(e);
        CHECK(std::memcmp(eye + 0x30, in, 16) == 0);
        return {out, at};
    }
    void tick(int n) {
        while (n--) {
            auto *in = (char *)component(local->raw, 0x018b1887, 0x64);
            field<float>(in, 0x24) = side;
            field<float>(in, 0x28) = ahead;
            field<std::uint32_t>(in, 0) = jump ? 1u << 7 : 0;
            r.inputRead();
            // vanilla
            Vec3 v{local->sv.delta.x, local->sv.delta.y, local->sv.delta.z};
            v += localInput(field<float>(in, 0x24), field<float>(in, 0x28), local->tn.yaw) * .1;
            Vec3 f = feetOf(*local);
            for (int k : {1, 0, 2}) {
                Vec3 to = f;
                at(to, k) += at(v, k);
                bool hit = false;
                for (double dx : {-.3, .3}) for (double dy : {.001, .9, 1.79}) for (double dz : {-.3, .3}) hit |= inBlocks(to + Vec3{dx, dy, dz});
                if (hit) { if (k == 1 && v.y < 0) f.y = std::floor(f.y + 1e-3); at(v, k) = 0; } else f = to;
            }
            place2(*local, f);
            local->sv.delta = {(float)(v.x * .546), (float)((v.y - .08) * .98), (float)(v.z * .546)};
            r.moved();
            { // the game's own ideas about someone who does not walk: legs come to rest, and he crawls where its upright box does not fit
                auto *w = (float *)component(local->raw, 0xda4b8efd, 0x14);
                w[1] = w[2]; w[2] *= .6f; w[3] += w[2];
                const Box b{{local->bx.lo.x, local->bx.lo.y, local->bx.lo.z}, {local->bx.hi.x, local->bx.lo.y + 1.8, local->bx.hi.z}};
                bool tight = false;
                for (double x : {b.lo.x + .02, b.hi.x - .02}) for (double z : {b.lo.z + .02, b.hi.z - .02}) for (double y = b.lo.y + .02; y < b.hi.y; y += .25) tight |= inBlocks({x, y, z});
                if (tight) { local->flags.insert(114); crawled++; } else local->flags.erase(114);
            }
            r.clientTick(local->raw);
            r.deliver();
            crawling += r.eyeOf(local->raw, 1) && local->flags.count(114);
            deepest = std::max(deepest, inBlocks(r.eyeOf(local->raw, 1).value_or(Vec3{0, 70, 0})) ? 1. : 0.);
            thread.run([&] {
                // the server takes the place over, as after its movement check
                if (r.trusts(&server->sv) || (feetOf(*local) - feetOf(*server)).len() < 1) place2(*server, feetOf(*local));
                r.serverTick(guest->raw);
                r.serverTick(server->raw);
                r.deliver();
                for (Being2 *m : {cow}) { m->sv.delta.y = (m->sv.delta.y - .08f) * .98f; Vec3 c = feetOf(*m); const Vec3 to = c + Vec3{m->sv.delta.x, m->sv.delta.y, m->sv.delta.z}; if (!inBlocks(to) && !inBlocks(to + Vec3{0, m->h - .01, 0})) place2(*m, to); else m->sv.delta = {}; }
            });
            place2(*cowSeen, feetOf(*cow));
        }
    }
};
} // namespace
