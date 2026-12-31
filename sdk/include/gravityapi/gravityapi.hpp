// SPDX-License-Identifier: MIT
// GravityAPI 1.0 for C++20 mods. Copyright (c) 2026 TheRealBatu. Only headers: nothing has to be linked.
//
//   gravity::Connection gravityApi;                       // a member of your mod
//   if (!gravityApi.open("yourname.yourmod", "1.0.0"))    // in enable()
//       log(gravityApi.problem());
//   gravityApi.setGravity(gravityApi.player(), gravity::Direction::Up);
//   gravityApi.close();                                   // in disable()
#pragma once
#include "gravityapi.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <dlfcn.h>
#include <functional>
#include <link.h>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gravity {
enum class Direction : std::int32_t { Down, Up, North, South, West, East };
enum class Effect : std::int32_t { Down, Up, North, South, West, East, Decrease, Increase, Reverse, Invert };
enum class State : std::int32_t { Waiting, Unsupported, Conflict, Disabled, NoWorld, Ready };
enum class Result : std::int32_t { Ok, BadArgument, NotReady, NotFound, NotPossible, TooMany, NoApi = 100 };
using Entity = GravityEntity;
using Event = GravityEvent;
using ModifierContext = GravityModifierContext;

[[nodiscard]] constexpr const char *nameOf(Direction d) { constexpr const char *n[] = {"down", "up", "north", "south", "west", "east"}; return n[(int)d]; }
[[nodiscard]] constexpr const char *textOf(Result r) {
    constexpr const char *n[] = {"ok", "bad argument", "no world of this phone is open", "not found", "this one cannot be turned", "too many"};
    return r == Result::NoApi ? "GravityAPI is not installed" : n[(int)r];
}
[[nodiscard]] constexpr Direction opposite(Direction d) { return static_cast<Direction>((int)d ^ 1); }

// ---------------------------------------------------------------- a little geometry
struct Vec3 : GravityVec3 {
    constexpr Vec3(double x = 0, double y = 0, double z = 0) : GravityVec3{x, y, z} {}
    constexpr Vec3(const GravityVec3 &v) : GravityVec3(v) {}
    constexpr Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(double k) const { return {x * k, y * k, z * k}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    [[nodiscard]] constexpr double dot(const Vec3 &o) const { return x * o.x + y * o.y + z * o.z; }
    [[nodiscard]] constexpr Vec3 cross(const Vec3 &o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    [[nodiscard]] double length() const { return std::sqrt(dot(*this)); }
    [[nodiscard]] Vec3 unit() const { const double l = length(); return l > 1e-12 ? *this * (1 / l) : Vec3{}; }
};
/// Where things fall to.
[[nodiscard]] constexpr Vec3 vectorOf(Direction d) {
    switch (d) {
    case Direction::Down: return {0, -1, 0};
    case Direction::Up: return {0, 1, 0};
    case Direction::North: return {0, 0, -1};
    case Direction::South: return {0, 0, 1};
    case Direction::West: return {-1, 0, 0};
    default: return {1, 0, 0};
    }
}
/// The direction nearest to a vector.
[[nodiscard]] constexpr Direction directionOf(const Vec3 &v) {
    Direction best = Direction::Down;
    double most = -1e300;
    for (int i = 0; i < 6; i++) if (const double k = v.dot(vectorOf(static_cast<Direction>(i))); k > most) { most = k; best = static_cast<Direction>(i); }
    return best;
}
/// Turns v by a unit quaternion.
[[nodiscard]] constexpr Vec3 rotate(const GravityQuat &q, const Vec3 &v) {
    const Vec3 u{q.x, q.y, q.z}, t = u.cross(v) * 2;
    return v + t * q.w + u.cross(t);
}
[[nodiscard]] constexpr GravityQuat inverse(const GravityQuat &q) { return {-q.x, -q.y, -q.z, q.w}; }

// ---------------------------------------------------------------- the C structs, filled in with something useful
struct Info : GravityInfo {
    Info() : GravityInfo{} { struct_size = sizeof(GravityInfo); }
    [[nodiscard]] Direction acting() const { return static_cast<Direction>(direction); }
};
struct Pose : GravityPose {
    Pose() : GravityPose{} { struct_size = sizeof(GravityPose); }
    [[nodiscard]] Vec3 toWorld(const Vec3 &own) const { return rotate(frame, own); }             // y = his up
    [[nodiscard]] Vec3 toOwn(const Vec3 &world) const { return rotate(inverse(frame), world); }
};
struct EntityInfo : GravityEntityInfo { EntityInfo() : GravityEntityInfo{} { struct_size = sizeof(GravityEntityInfo); } };
struct Zone {
    std::string name;
    int dimension = 0;
    Vec3 min, max;
    Direction direction = Direction::Down;
    double strength = 1;
    int priority = 0;
    /// Whole blocks, both corners inside.
    static Zone ofBlocks(GravityBlockPos a, GravityBlockPos b, int dimension = 0) {
        Zone z;
        z.dimension = dimension;
        z.min = {(double)std::min(a.x, b.x), (double)std::min(a.y, b.y), (double)std::min(a.z, b.z)};
        z.max = {std::max(a.x, b.x) + 1., std::max(a.y, b.y) + 1., std::max(a.z, b.z) + 1.};
        return z;
    }
};
struct Plate { int dimension = 0; GravityBlockPos cell{}; Direction side = Direction::Down; int range = 1; bool repulse = false, visible = true; };
struct Generator { int dimension = 0; GravityBlockPos block{}; double radius = 20; std::optional<Direction> direction = Direction::Down; }; // nullopt = to its centre

enum class Targets : std::uint32_t { LocalPlayer = GRAVITY_MODIFY_LOCAL_PLAYER, Entities = GRAVITY_MODIFY_ENTITIES, All = 3 };

namespace detail {
struct Box { std::function<void(const Event &)> event; std::function<void(ModifierContext &)> modifier; };
inline int &depth() { thread_local int d = 0; return d; } // callbacks running on this thread
struct Deeper { Deeper() { depth()++; } ~Deeper() { depth()--; } };
struct Shared { // outlives the connection as long as a handle needs it
    const GravityApi *api{};
    GravityClient *client{};
    std::mutex lock;
    std::vector<std::unique_ptr<Box>> old; // callbacks that ended themselves
};
inline GravityApiGetFn find() {
    GravityApiGetFn get = reinterpret_cast<GravityApiGetFn>(dlsym(RTLD_DEFAULT, GRAVITYAPI_EXPORT));
    if (get) return get;
    dl_iterate_phdr([](dl_phdr_info *i, size_t, void *out) {
        if (!i->dlpi_name || !std::strstr(i->dlpi_name, "libGravityAPI")) return 0;
        void *lib = dlopen(i->dlpi_name, RTLD_NOW | RTLD_NOLOAD);
        if (!lib) return 0;
        void *f = dlsym(lib, GRAVITYAPI_EXPORT);
        dlclose(lib); // only the count: the launcher never unloads mods
        if (!f) return 0;
        *static_cast<void **>(out) = f;
        return 1;
    }, &get);
    return get;
}
} // namespace detail

/// Something you made: a zone, plate, generator, override, listener or modifier. It ends with this object.
class [[nodiscard]] Handle {
public:
    Handle() = default;
    Handle(Handle &&o) noexcept { *this = std::move(o); }
    Handle &operator=(Handle &&o) noexcept {
        if (this != &o) { reset(); mShared = std::move(o.mShared); mId = std::exchange(o.mId, 0); mBox = std::move(o.mBox); }
        return *this;
    }
    ~Handle() { reset(); }
    explicit operator bool() const { return mId != 0; }
    [[nodiscard]] GravityHandle id() const { return mId; }
    void reset() {
        if (mShared && mId && mShared->client) mShared->api->remove(mShared->client, mId);
        if (mBox && mShared && detail::depth() > 0) { std::lock_guard g(mShared->lock); mShared->old.push_back(std::move(mBox)); } // it may be running right now
        mBox.reset();
        mShared.reset();
        mId = 0;
    }
    /// Leaves it to the world or the connection to end it. Not for listeners and modifiers.
    void release() { if (!mBox) { mShared.reset(); mId = 0; } }

private:
    friend class Connection;
    std::shared_ptr<detail::Shared> mShared;
    GravityHandle mId{};
    std::unique_ptr<detail::Box> mBox;
};

class Connection {
public:
    Connection() = default;
    Connection(const Connection &) = delete;
    Connection &operator=(const Connection &) = delete;
    ~Connection() { close(); }

    /// id: "yourname.yourmod". All mods are loaded before the first one is enabled, so call this in enable().
    bool open(const std::string &id, const std::string &version = {}) {
        close();
        mProblem.clear();
        const auto get = detail::find();
        const GravityApi *api = get ? get(GRAVITYAPI_ABI) : nullptr;
        if (!get) mProblem = "GravityAPI is not installed. Import GravityAPI_" GRAVITYAPI_VERSION ".levipack in LeviLauncher.";
        else if (!api || api->struct_size < sizeof(GravityApi)) mProblem = "This GravityAPI is too old or too new for this mod.";
        if (!mProblem.empty()) return false;
        GravityClient *c{};
        if (const auto r = static_cast<Result>(api->connect(id.c_str(), version.c_str(), &c)); r != Result::Ok) { mProblem = std::string("GravityAPI refused the connection: ") + textOf(r); return false; }
        mShared = std::make_shared<detail::Shared>();
        mShared->api = api;
        mShared->client = c;
        return true;
    }
    /// Ends everything made through this connection. Afterwards no callback runs any more.
    void close() {
        if (!mShared) return;
        mShared->api->disconnect(std::exchange(mShared->client, nullptr));
        mShared.reset();
    }
    [[nodiscard]] bool connected() const { return mShared != nullptr; }
    explicit operator bool() const { return connected(); }
    /// Why open() failed, or what the runtime says about itself.
    [[nodiscard]] std::string problem() const {
        if (!mShared) return mProblem.empty() ? "not connected" : mProblem;
        char b[256];
        mShared->api->state_text(b, sizeof b);
        return b;
    }
    [[nodiscard]] const GravityApi *raw() const { return mShared ? mShared->api : nullptr; }
    [[nodiscard]] GravityClient *client() const { return mShared ? mShared->client : nullptr; }

    [[nodiscard]] State state() const { return mShared ? static_cast<State>(mShared->api->state()) : State::Waiting; }
    [[nodiscard]] bool ready() const { return state() == State::Ready; }

    // ---- reading
    [[nodiscard]] Entity player() const { return mShared ? mShared->api->local_player() : 0; }
    [[nodiscard]] std::optional<Info> gravityOf(Entity e) const {
        Info i;
        return mShared && mShared->api->get_gravity(e, &i) == GRAVITY_OK ? std::optional(i) : std::nullopt;
    }
    [[nodiscard]] std::optional<Pose> pose() const {
        Pose p;
        return mShared && mShared->api->get_pose(&p) == GRAVITY_OK ? std::optional(p) : std::nullopt;
    }
    [[nodiscard]] std::vector<EntityInfo> entitiesNear(const Vec3 &at, double radius, const std::string &type = {}) const {
        std::vector<EntityInfo> all;
        if (!mShared) return all;
        all.resize(256);
        const size_t n = mShared->api->get_entities(at, radius, type.empty() ? nullptr : type.c_str(), all.data(), all.size());
        all.resize(std::min(n, all.size()));
        return all;
    }

    // ---- one entity
    Result setGravity(Entity e, Direction d, double strength = 1) { return call([&](auto *a, auto *c) { return a->set_gravity(c, e, (int)d, strength); }); }
    Result resetGravity(Entity e) { return call([&](auto *a, auto *c) { return a->reset_gravity(c, e); }); }
    /// Beats every zone, plate and effect. ticks < 0: until the handle ends.
    Handle overrideGravity(Entity e, Direction d, double strength = 1, int ticks = -1, Result *result = nullptr) { return make(result, [&](auto *a, auto *c, auto *h) { return a->add_override(c, e, (int)d, strength, ticks, h); }); }
    Result giveEffect(Entity e, Effect f, int ticks, int level = 1) { return call([&](auto *a, auto *c) { return a->give_effect(c, e, (int)f, ticks, level); }); }
    Result clearEffects(Entity e) { return call([&](auto *a, auto *c) { return a->clear_effect(c, e, -1); }); }
    Result push(Entity e, const Vec3 &blocksPerTick) { return call([&](auto *a, auto *c) { return a->add_velocity(c, e, blocksPerTick); }); }

    // ---- places
    Handle addZone(const Zone &z, Result *result = nullptr) { const auto d = desc(z); return make(result, [&](auto *a, auto *c, auto *h) { return a->add_zone(c, &d, h); }); }
    Result updateZone(const Handle &h, const Zone &z) { const auto d = desc(z); return call([&](auto *a, auto *c) { return a->update_zone(c, h.id(), &d); }); }
    Handle addPlate(const Plate &p, Result *result = nullptr) {
        const GravityPlateDesc d{sizeof d, p.dimension, p.cell, (int)p.side, p.range, p.repulse, p.visible};
        return make(result, [&](auto *a, auto *c, auto *h) { return a->add_plate(c, &d, h); });
    }
    Handle addGenerator(const Generator &p, Result *result = nullptr) {
        const GravityGeneratorDesc d{sizeof d, p.dimension, p.block, p.radius, p.direction ? (int)*p.direction : (int)GRAVITY_CENTER};
        return make(result, [&](auto *a, auto *c, auto *h) { return a->add_generator(c, &d, h); });
    }
    Result enableGenerator(const Handle &h, bool on) { return call([&](auto *a, auto *c) { return a->enable_generator(c, h.id(), on); }); }
    [[nodiscard]] double dimensionStrength(int dimension) const { double k = 1; if (mShared) mShared->api->get_dimension_strength(dimension, &k); return k; }
    Result setDimensionStrength(int dimension, double k) { return call([&](auto *a, auto *c) { return a->set_dimension_strength(c, dimension, k); }); }
    Result command(const std::string &line) { return call([&](auto *a, auto *c) { return a->command(c, line.c_str()); }); }

    // ---- callbacks. Keep the handle: when it ends, so does the callback.
    Handle onEvents(std::uint32_t mask, std::function<void(const Event &)> fn, Result *result = nullptr) {
        auto box = std::make_unique<detail::Box>();
        box->event = std::move(fn);
        auto *user = box.get();
        Handle h = make(result, [&](auto *a, auto *c, auto *o) {
            return a->add_listener(c, mask, [](void *u, const GravityEvent *e) { const detail::Deeper d; static_cast<detail::Box *>(u)->event(*e); }, user, o);
        });
        h.mBox = std::move(box);
        return h;
    }
    Handle on(GravityEventType type, std::function<void(const Event &)> fn, Result *result = nullptr) { return onEvents(GRAVITY_MASK(type), std::move(fn), result); }
    /// Runs while GravityAPI is locked: be quick, and only read (gravityOf, pose) from it.
    Handle modify(Targets targets, std::function<void(ModifierContext &)> fn, int priority = 0, Result *result = nullptr) {
        auto box = std::make_unique<detail::Box>();
        box->modifier = std::move(fn);
        auto *user = box.get();
        Handle h = make(result, [&](auto *a, auto *c, auto *o) {
            return a->add_modifier(c, (std::uint32_t)targets, priority, [](void *u, GravityModifierContext *x) { const detail::Deeper d; static_cast<detail::Box *>(u)->modifier(*x); }, user, o);
        });
        h.mBox = std::move(box);
        return h;
    }

private:
    static GravityZoneDesc desc(const Zone &z) { return {sizeof(GravityZoneDesc), z.dimension, z.min, z.max, (int)z.direction, z.strength, z.priority, z.name.empty() ? nullptr : z.name.c_str()}; }
    template <class F> Result call(F f) { return mShared ? static_cast<Result>(f(mShared->api, mShared->client)) : Result::NoApi; }
    template <class F> Handle make(Result *result, F f) {
        Handle h;
        GravityHandle id{};
        const Result r = mShared ? static_cast<Result>(f(mShared->api, mShared->client, &id)) : Result::NoApi;
        if (result) *result = r;
        if (r == Result::Ok) { h.mShared = mShared; h.mId = id; }
        return h;
    }
    std::shared_ptr<detail::Shared> mShared;
    std::string mProblem;
};
} // namespace gravity
