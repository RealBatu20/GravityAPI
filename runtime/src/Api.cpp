// SPDX-License-Identifier: MIT
// What connected mods can do. Everything here runs under the runtime's lock except the listeners.
#include "Runtime.h"
#include <cmath>

namespace gravityapi::runtime {
namespace {
constexpr size_t kMost = 4096;
bool fine(double v) { return std::isfinite(v) && std::abs(v) < 6e7; }
bool fine(const GravityVec3 &v) { return fine(v.x) && fine(v.y) && fine(v.z); }
bool isDir(int d) { return d >= 0 && d < 6; }
Vec3 in(const GravityVec3 &v) { return {v.x, v.y, v.z}; }
GravityVec3 out(const Vec3 &v) { return {v.x, v.y, v.z}; }
bool word(const char *s, size_t most, bool path) {
    if (!s || !*s || std::strlen(s) > most) return false;
    for (; *s; s++) if (!std::isalnum((unsigned char)*s) && *s != '_' && *s != '-' && *s != '.' && !(path && (*s == ' ' || *s == '/'))) return false;
    return true;
}
/// Structs may grow: read what the caller has, write what he has room for.
template <class T> bool take(T &to, const T *from) {
    if (!from || from->struct_size < sizeof(T)) return false;
    to = *from;
    return true;
}
template <class T> bool give(T *to, T &from) {
    if (!to || to->struct_size < sizeof(std::uint32_t) || to->struct_size > 4096) return false;
    const std::uint32_t size = to->struct_size;
    std::memcpy(static_cast<void *>(to), &from, std::min<size_t>(size, sizeof(T)));
    to->struct_size = size;
    return true;
}
template <size_t N> void copy(char (&to)[N], const std::string &s) { std::snprintf(to, N, "%s", s.c_str()); }
struct Inside { const GravityClient *client; Inside *outer; };
thread_local Inside *tInside{}; // whose callbacks run on this thread
bool inside(const GravityClient *c) { for (const Inside *i = tInside; i; i = i->outer) if (i->client == c) return true; return false; }
const char *const kStates[] = {"Waiting for the game.", "Not supported.", "Another gravity mod is active.", "Switched off.", "No world of this phone is open.", "Ready."};
} // namespace

// ------------------------------------------------------------------ state

int Runtime::state() {
    std::lock_guard g(lock);
    if (mFixedState != GRAVITY_STATE_READY) return mFixedState;
    return !settings.enabled ? GRAVITY_STATE_DISABLED : ready() ? GRAVITY_STATE_READY : GRAVITY_STATE_NO_WORLD;
}
void Runtime::setState(int s, const std::string &text) {
    std::lock_guard g(lock);
    mFixedState = s;
    mFixedText = text;
}
std::string Runtime::stateText() {
    std::lock_guard g(lock);
    const int s = state();
    return s == mFixedState && !mFixedText.empty() && s != GRAVITY_STATE_READY ? mFixedText : kStates[s];
}
void Runtime::watch() {
    std::lock_guard g(lock);
    if (mOpen && !ready()) dropWorld();
    if (const int s = state(); s != mToldState) { mToldState = s; emit(GRAVITY_EVENT_STATE, 0, stateText(), s); }
}
void Runtime::dropWorld() {
    if (mOpen) emit(GRAVITY_EVENT_WORLD_CLOSED, mLocalId);
    mOpen = false;
    std::erase_if(mZones.all, [](const Zone &z) { return z.owner != 0; });
    std::erase_if(mFields.plates, [](const Plate &p) { return p.owner != 0; });
    std::erase_if(mFields.generators, [](const Generator &p) { return p.owner != 0; });
    mFields.rebuild();
    mOverrides.clear();
    mPushes.clear();
    mTold.clear();
    mSeen.clear();
}

// ------------------------------------------------------------------ connections

std::shared_ptr<GravityClient> Runtime::client(GravityClient *c) {
    const auto i = mClients.find(c);
    return i == mClients.end() ? nullptr : i->second;
}
int Runtime::connect(const char *id, const char *version, GravityClient **result) {
    if (!result) return GRAVITY_BAD_ARGUMENT;
    *result = nullptr;
    if (!word(id, 48, false) || (version && std::strlen(version) > 48)) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (mClients.size() >= 64) return GRAVITY_TOO_MANY;
    auto c = std::make_shared<GravityClient>();
    c->number = mNextClient++;
    c->id = id;
    c->version = version ? version : "";
    *result = c.get();
    mClients[c.get()] = c;
    return GRAVITY_OK;
}
int Runtime::disconnect(GravityClient *p) {
    std::shared_ptr<GravityClient> c;
    {
        std::lock_guard g(lock);
        c = client(p);
        if (!c) return GRAVITY_NOT_FOUND;
        c->gone = true;
        const int n = c->number;
        std::erase_if(mZones.all, [&](const Zone &z) { return z.owner == n; });
        if (std::erase_if(mFields.plates, [&](const Plate &q) { return q.owner == n; })) mFields.rebuild();
        std::erase_if(mFields.generators, [&](const Generator &q) { return q.owner == n; });
        std::erase_if(mOverrides, [&](const Override &o) { return o.owner == n; });
        std::erase_if(mModifiers, [&](const Modifier &m) { return m.owner == n; });
        std::erase_if(mListeners, [&](const Listener &l) { return l.owner == c; });
        mClients.erase(p);
    }
    if (!inside(p)) while (c->busy.load() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return GRAVITY_OK;
}
std::vector<std::string> Runtime::mods() {
    std::lock_guard g(lock);
    std::vector<std::pair<int, std::string>> all;
    for (const auto &[p, c] : mClients) all.emplace_back(c->number, c->id + (c->version.empty() ? "" : " " + c->version));
    std::sort(all.begin(), all.end());
    std::vector<std::string> names;
    for (auto &[n, s] : all) names.push_back(std::move(s));
    return names;
}

// ------------------------------------------------------------------ reading

long long Runtime::localPlayer() { return state() == GRAVITY_STATE_READY ? mLocalId.load() : 0; }

int Runtime::gravityOf(long long id, GravityInfo *to) {
    if (!to) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!ready()) return GRAVITY_NOT_READY;
    GravityInfo i{};
    if (id == mLocalId) {
        i.direction = (int)me.gravity;
        i.strength = me.strength;
        i.own_direction = (int)me.ownGravity;
        i.own_strength = me.ownStrength;
        copy(i.source, mSource);
    } else {
        i.strength = i.own_strength = 1;
        const auto b = mBeings.find(id);
        const auto t = mTold.find(id);
        if (b == mBeings.end() && t == mTold.end() && std::none_of(mSeen.begin(), mSeen.end(), [&](const Seen &s) { return s.id == id; })) return GRAVITY_NOT_FOUND;
        if (b != mBeings.end() && b->second.own) { i.own_direction = (int)b->second.own->first; i.own_strength = b->second.own->second; }
        i.direction = i.own_direction;
        i.strength = i.own_strength;
        if (t != mTold.end()) { i.direction = (int)t->second.first; i.strength = t->second.second; }
        copy(i.source, i.direction == i.own_direction && i.strength == i.own_strength ? "own" : "field");
    }
    return give(to, i) ? GRAVITY_OK : GRAVITY_BAD_ARGUMENT;
}

int Runtime::pose(GravityPose *to) {
    if (!to) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!ready() || !mLocal) return GRAVITY_NOT_READY;
    GravityPose p{};
    p.turned = mMoving;
    p.frame = {me.frame.x, me.frame.y, me.frame.z, me.frame.w};
    p.up = out(me.up());
    p.feet = out(me.feet);
    p.eye = out(me.eyeAt(1));
    if (const Turn *t = turn(mLocal)) p.look = out(me.view(t->pitch, t->yaw));
    p.velocity = out(me.vel);
    p.direction = (int)opposite(me.axis);
    p.dimension = mDimension;
    p.grounded = mMoving ? me.attached || me.onGround : me.onGround;
    p.width = me.w;
    p.height = me.h;
    p.fall_distance = me.fallDistance;
    return give(to, p) ? GRAVITY_OK : GRAVITY_BAD_ARGUMENT;
}

size_t Runtime::entitiesNear(GravityVec3 at, double radius, const char *type, GravityEntityInfo *to, size_t capacity) {
    if (!fine(at) || !(radius >= 0)) return 0;
    std::lock_guard g(lock);
    if (!ready()) return 0;
    mSeenAsked = now();
    std::vector<std::pair<double, const Seen *>> hits;
    for (const Seen &s : mSeen) {
        const double far = (s.center - in(at)).len();
        if (far <= radius && s.dimension == mDimension && (!type || !*type || s.type == type)) hits.emplace_back(far, &s);
    }
    std::sort(hits.begin(), hits.end());
    for (size_t i = 0; to && i < hits.size() && i < capacity; i++) {
        const Seen &s = *hits[i].second;
        GravityEntityInfo e{};
        e.is_player = s.player;
        e.id = s.id;
        copy(e.type, s.type);
        e.center = out(s.center);
        e.dimension = s.dimension;
        e.movable = s.movable;
        if (!give(reinterpret_cast<GravityEntityInfo *>(reinterpret_cast<char *>(to) + i * to->struct_size), e)) return 0;
    }
    return hits.size();
}

// ------------------------------------------------------------------ one entity

int Runtime::setGravity(GravityClient *c, long long id, int d, double k) {
    if (!isDir(d) || !(k >= 0 && k <= 20)) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (const int r = movable(id)) return r;
    if (id == mLocalId) { me.setGravity(static_cast<Dir>(d), k); mHoldTicks = 0; }
    else if (d == 0 && k == 1) { if (const auto b = mBeings.find(id); b != mBeings.end()) b->second.own.reset(); }
    else being(id).own = std::pair{static_cast<Dir>(d), k};
    mDirty = true;
    return GRAVITY_OK;
}
int Runtime::addOverride(GravityClient *c, long long id, int d, double k, int ticks, GravityHandle *result) {
    if (!isDir(d) || !(k >= 0 && k <= 20) || ticks == 0) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (const int r = movable(id)) return r;
    if (mOverrides.size() >= kMost) return GRAVITY_TOO_MANY;
    mOverrides.push_back({mNextId++, o->number, id, static_cast<Dir>(d), k, ticks});
    if (result) *result = mOverrides.back().id;
    return GRAVITY_OK;
}
int Runtime::giveEffect(GravityClient *c, long long id, int effect, int ticks, int level) {
    if (effect < 0 || effect >= kEffects || ticks <= 0 || level < 1 || level > 10) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (const int r = movable(id)) return r;
    being(id).effects.give(static_cast<Effect>(effect), ticks, level);
    mDirty = true;
    return GRAVITY_OK;
}
int Runtime::clearEffect(GravityClient *c, long long id, int effect) {
    if (effect < -1 || effect >= kEffects) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    const auto b = mBeings.find(id);
    if (b == mBeings.end()) return id == mLocalId ? GRAVITY_OK : GRAVITY_NOT_FOUND;
    if (effect < 0) b->second.effects.all.clear();
    else b->second.effects.all.erase(static_cast<Effect>(effect));
    mDirty = true;
    return GRAVITY_OK;
}
int Runtime::addVelocity(GravityClient *c, long long id, GravityVec3 v) {
    if (!fine(v) || in(v).len() > 100) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (const int r = movable(id)) return r;
    mPushes[id] += in(v);
    return GRAVITY_OK;
}

// ------------------------------------------------------------------ places

namespace {
int zoneOf(const GravityZoneDesc *from, Zone &z, const std::string &mod, std::uint64_t id) {
    GravityZoneDesc d;
    if (!take(d, from) || !fine(d.min) || !fine(d.max) || !isDir(d.direction) || !(d.strength >= 0 && d.strength <= 20)) return GRAVITY_BAD_ARGUMENT;
    if (!(d.min.x < d.max.x && d.min.y < d.max.y && d.min.z < d.max.z) || (d.name && !word(d.name, 32, true))) return GRAVITY_BAD_ARGUMENT;
    z.name = mod + ":" + (d.name ? d.name : std::to_string(id));
    z.dimension = d.dimension;
    z.box = {in(d.min), in(d.max)};
    z.direction = static_cast<Dir>(d.direction);
    z.strength = d.strength;
    z.priority = d.priority;
    return GRAVITY_OK;
}
} // namespace

int Runtime::addZone(GravityClient *c, const GravityZoneDesc *desc, GravityHandle *result) {
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    Zone z;
    if (const int r = zoneOf(desc, z, o->id, mNextId)) return r;
    if (!ready()) return GRAVITY_NOT_READY;
    if (mZones.all.size() >= kMost) return GRAVITY_TOO_MANY;
    if (mZones.find(z.name, z.dimension)) return GRAVITY_BAD_ARGUMENT; // names are unique
    z.id = mNextId++;
    z.owner = o->number;
    mZones.put(z);
    if (result) *result = z.id;
    return GRAVITY_OK;
}
int Runtime::updateZone(GravityClient *c, GravityHandle h, const GravityZoneDesc *desc) {
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o || !h) return GRAVITY_NOT_FOUND;
    for (Zone &z : mZones.all) {
        if (z.id != h || z.owner != o->number) continue;
        Zone to = z;
        const std::string was = z.name;
        if (const int r = zoneOf(desc, to, o->id, h)) return r;
        if (const Zone *other = mZones.find(to.name, to.dimension); other && other != &z) return GRAVITY_BAD_ARGUMENT;
        z = to;
        if (mZone == was) mZone = to.name;
        return GRAVITY_OK;
    }
    return GRAVITY_NOT_FOUND;
}
int Runtime::addPlate(GravityClient *c, const GravityPlateDesc *desc, GravityHandle *result) {
    GravityPlateDesc d;
    if (!take(d, desc) || !isDir(d.side) || d.range < 1 || d.range > 64) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (mFields.plates.size() >= kMost) return GRAVITY_TOO_MANY;
    Plate p;
    p.dimension = d.dimension;
    p.cell = {d.cell.x, d.cell.y, d.cell.z};
    p.side = static_cast<Dir>(d.side);
    p.level = d.range;
    p.attract = !d.repulse;
    p.block = !d.visible; // "somebody else draws it"
    p.id = mNextId++;
    p.owner = o->number;
    mFields.plates.push_back(p);
    mFields.rebuild();
    if (result) *result = p.id;
    return GRAVITY_OK;
}
int Runtime::addGenerator(GravityClient *c, const GravityGeneratorDesc *desc, GravityHandle *result) {
    GravityGeneratorDesc d;
    if (!take(d, desc) || !(isDir(d.direction) || d.direction == GRAVITY_CENTER) || !(d.radius >= 1 && d.radius <= 128)) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (mFields.generators.size() >= 256) return GRAVITY_TOO_MANY;
    Generator p;
    p.dimension = d.dimension;
    p.at = {d.block.x, d.block.y, d.block.z};
    p.radius = d.radius;
    if (d.direction == GRAVITY_CENTER) p.direction.reset();
    else p.direction = static_cast<Dir>(d.direction);
    p.id = mNextId++;
    p.owner = o->number;
    mFields.generators.push_back(p);
    if (result) *result = p.id;
    return GRAVITY_OK;
}
int Runtime::enableGenerator(GravityClient *c, GravityHandle h, bool on) {
    std::lock_guard g(lock);
    const auto o = client(c);
    if (o && h) for (Generator &p : mFields.generators) if (p.id == h && p.owner == o->number) { p.on = on; return GRAVITY_OK; }
    return GRAVITY_NOT_FOUND;
}
int Runtime::remove(GravityClient *c, GravityHandle h) {
    std::shared_ptr<GravityClient> o;
    bool listener = false;
    {
        std::lock_guard g(lock);
        o = client(c);
        if (!o || !h) return GRAVITY_NOT_FOUND;
        const int n = o->number;
        const auto mine = [&](const auto &x) { return x.id == h && x.owner == n; };
        if (std::erase_if(mZones.all, mine) || std::erase_if(mFields.generators, mine) || std::erase_if(mOverrides, mine) || std::erase_if(mModifiers, mine)) return GRAVITY_OK;
        if (std::erase_if(mFields.plates, mine)) { mFields.rebuild(); return GRAVITY_OK; }
        listener = std::erase_if(mListeners, [&](const Listener &l) { return l.id == h && l.owner == o; }) > 0;
    }
    if (!listener) return GRAVITY_NOT_FOUND;
    if (!inside(c)) while (o->busy.load() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1)); // its last call has ended
    return GRAVITY_OK;
}

int Runtime::dimensionStrength(int d, double *to) {
    if (!to) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!ready()) return GRAVITY_NOT_READY;
    *to = mFields.dimension(d);
    return GRAVITY_OK;
}
int Runtime::setDimensionStrength(GravityClient *c, int d, double k) {
    if (!(k >= -20 && k <= 20)) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (k == 1) mFields.dimensions.erase(d);
    else mFields.dimensions[d] = k;
    mDirty = true;
    return GRAVITY_OK;
}

// ------------------------------------------------------------------ callbacks

int Runtime::addModifier(GravityClient *c, std::uint32_t targets, int priority, GravityModifierFn fn, void *user, GravityHandle *result) {
    if (!fn || !(targets & (GRAVITY_MODIFY_LOCAL_PLAYER | GRAVITY_MODIFY_ENTITIES))) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    if (mModifiers.size() >= 256) return GRAVITY_TOO_MANY;
    const Modifier m{mNextId++, o->number, targets, priority, fn, user};
    mModifiers.insert(std::upper_bound(mModifiers.begin(), mModifiers.end(), m, [](const Modifier &a, const Modifier &b) { return a.priority < b.priority; }), m);
    if (result) *result = m.id;
    return GRAVITY_OK;
}
int Runtime::addListener(GravityClient *c, std::uint32_t mask, GravityEventFn fn, void *user, GravityHandle *result) {
    if (!fn || !mask) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    const auto o = client(c);
    if (!o) return GRAVITY_NOT_FOUND;
    if (mListeners.size() >= 256) return GRAVITY_TOO_MANY;
    mListeners.push_back({mNextId++, o, mask, fn, user});
    if (result) *result = mListeners.back().id;
    return GRAVITY_OK;
}
int Runtime::commandOf(GravityClient *c, const char *line) {
    if (!line || std::strlen(line) > 512 || !isOurs(line)) return GRAVITY_BAD_ARGUMENT;
    std::lock_guard g(lock);
    if (!client(c)) return GRAVITY_NOT_FOUND;
    if (!ready()) return GRAVITY_NOT_READY;
    if (mQueue.size() >= 64) return GRAVITY_TOO_MANY;
    mQueue.emplace_back(line, true);
    return GRAVITY_OK;
}

void Runtime::adjust(Force &f, long long id, Actor *a, bool local, int dimension, const Vec3 &feet, const Vec3 &center) {
    const auto who = [&](int owner) { for (const auto &[p, c] : mClients) if (c->number == owner) return c->id; return std::string("?"); };
    for (auto o = mOverrides.rbegin(); o != mOverrides.rend(); ++o) if (o->entity == id) {
        f.direction = o->direction;
        f.strength = o->strength;
        f.by = "override \"" + who(o->owner) + "\"";
        break;
    }
    if (mModifiers.empty()) return;
    std::string type;
    for (const Modifier &m : std::vector<Modifier>(mModifiers)) { // one may remove itself
        if (!(m.targets & (local ? GRAVITY_MODIFY_LOCAL_PLAYER : GRAVITY_MODIFY_ENTITIES))) continue;
        if (type.empty()) type = local ? "minecraft:player" : kindOf(a);
        const std::string source = f.by.empty() ? "own" : f.by;
        GravityModifierContext c{};
        c.struct_size = sizeof c;
        c.is_local_player = local;
        c.entity = id;
        c.dimension = dimension;
        c.feet = out(feet);
        c.center = out(center);
        c.type = type.c_str();
        c.source = source.c_str();
        c.direction = (int)f.direction;
        c.strength = f.strength;
        m.fn(m.user, &c);
        if (!isDir(c.direction) || !std::isfinite(c.strength)) continue; // nonsense changes nothing
        Dir d = static_cast<Dir>(c.direction);
        if (c.strength < 0) { d = opposite(d); c.strength = -c.strength; }
        c.strength = std::min(c.strength, 20.);
        if (d == f.direction && c.strength == f.strength) continue;
        f.direction = d;
        f.strength = c.strength;
        f.by = "modifier \"" + who(m.owner) + "\"";
    }
}

void Runtime::emit(int type, long long entity, const std::string &source, double value, Dir was, Dir is, double k0, double k1, const Vec3 &at) {
    if (std::none_of(mListeners.begin(), mListeners.end(), [&](const Listener &l) { return l.mask & GRAVITY_MASK(type); })) return;
    if (mEvents.size() >= 4096) return;
    GravityEvent e{};
    e.struct_size = sizeof e;
    e.type = type;
    e.entity = entity;
    e.old_direction = (int)was;
    e.direction = (int)is;
    e.old_strength = k0;
    e.strength = k1;
    e.value = value;
    e.position = out(at);
    mEvents.push_back({e, source});
}

void Runtime::deliver() {
    std::vector<Event> events;
    {
        std::lock_guard g(lock);
        if (mEvents.empty()) return;
        events.swap(mEvents);
    }
    for (Event &v : events) {
        v.e.source = v.source.c_str();
        std::vector<Listener> to;
        {
            std::lock_guard g(lock);
            for (const Listener &l : mListeners) if (l.mask & GRAVITY_MASK(v.e.type)) { to.push_back(l); l.owner->busy++; }
        }
        for (const Listener &l : to) {
            bool there = false;
            if (!l.owner->gone) { // another listener may have taken it away meanwhile
                std::lock_guard g(lock);
                there = std::any_of(mListeners.begin(), mListeners.end(), [&](const Listener &x) { return x.id == l.id; });
            }
            if (there) {
                Inside here{l.owner.get(), tInside};
                tInside = &here;
                l.fn(l.user, &v.e);
                tInside = here.outer;
            }
            l.owner->busy--;
        }
    }
}

// ------------------------------------------------------------------ the table

const GravityApi *table() {
    static const GravityApi api = [] {
        GravityApi t{};
        t.struct_size = sizeof t;
        t.abi = GRAVITYAPI_ABI;
        t.version = [] { return GRAVITYAPI_VERSION; };
        t.state = []() -> std::int32_t { return runtime().state(); };
        t.state_text = [](char *to, size_t capacity) {
            const std::string s = runtime().stateText();
            if (to && capacity) std::snprintf(to, capacity, "%s", s.c_str());
            return s.size() + 1;
        };
        t.connect = [](const char *id, const char *version, GravityClient **o) -> std::int32_t { return runtime().connect(id, version, o); };
        t.disconnect = [](GravityClient *c) -> std::int32_t { return runtime().disconnect(c); };
        t.local_player = []() -> GravityEntity { return runtime().localPlayer(); };
        t.get_gravity = [](GravityEntity e, GravityInfo *o) -> std::int32_t { return runtime().gravityOf(e, o); };
        t.get_pose = [](GravityPose *o) -> std::int32_t { return runtime().pose(o); };
        t.get_entities = [](GravityVec3 at, double r, const char *type, GravityEntityInfo *o, size_t n) { return runtime().entitiesNear(at, r, type, o, n); };
        t.set_gravity = [](GravityClient *c, GravityEntity e, std::int32_t d, double k) -> std::int32_t { return runtime().setGravity(c, e, d, k); };
        t.reset_gravity = [](GravityClient *c, GravityEntity e) -> std::int32_t { return runtime().setGravity(c, e, GRAVITY_DOWN, 1); };
        t.add_override = [](GravityClient *c, GravityEntity e, std::int32_t d, double k, std::int32_t n, GravityHandle *o) -> std::int32_t { return runtime().addOverride(c, e, d, k, n, o); };
        t.give_effect = [](GravityClient *c, GravityEntity e, std::int32_t f, std::int32_t n, std::int32_t l) -> std::int32_t { return runtime().giveEffect(c, e, f, n, l); };
        t.clear_effect = [](GravityClient *c, GravityEntity e, std::int32_t f) -> std::int32_t { return runtime().clearEffect(c, e, f); };
        t.add_velocity = [](GravityClient *c, GravityEntity e, GravityVec3 v) -> std::int32_t { return runtime().addVelocity(c, e, v); };
        t.add_zone = [](GravityClient *c, const GravityZoneDesc *z, GravityHandle *o) -> std::int32_t { return runtime().addZone(c, z, o); };
        t.update_zone = [](GravityClient *c, GravityHandle h, const GravityZoneDesc *z) -> std::int32_t { return runtime().updateZone(c, h, z); };
        t.add_plate = [](GravityClient *c, const GravityPlateDesc *p, GravityHandle *o) -> std::int32_t { return runtime().addPlate(c, p, o); };
        t.add_generator = [](GravityClient *c, const GravityGeneratorDesc *p, GravityHandle *o) -> std::int32_t { return runtime().addGenerator(c, p, o); };
        t.enable_generator = [](GravityClient *c, GravityHandle h, std::uint32_t on) -> std::int32_t { return runtime().enableGenerator(c, h, on != 0); };
        t.remove = [](GravityClient *c, GravityHandle h) -> std::int32_t { return runtime().remove(c, h); };
        t.get_dimension_strength = [](std::int32_t d, double *o) -> std::int32_t { return runtime().dimensionStrength(d, o); };
        t.set_dimension_strength = [](GravityClient *c, std::int32_t d, double k) -> std::int32_t { return runtime().setDimensionStrength(c, d, k); };
        t.add_modifier = [](GravityClient *c, std::uint32_t w, std::int32_t p, GravityModifierFn f, void *u, GravityHandle *o) -> std::int32_t { return runtime().addModifier(c, w, p, f, u, o); };
        t.add_listener = [](GravityClient *c, std::uint32_t m, GravityEventFn f, void *u, GravityHandle *o) -> std::int32_t { return runtime().addListener(c, m, f, u, o); };
        t.command = [](GravityClient *c, const char *l) -> std::int32_t { return runtime().commandOf(c, l); };
        return t;
    }();
    return &api;
}
} // namespace gravityapi::runtime

extern "C" __attribute__((visibility("default"))) const GravityApi *GravityAPI_Get(std::uint32_t abi) {
    return abi == GRAVITYAPI_ABI ? gravityapi::runtime::table() : nullptr;
}
