// SPDX-License-Identifier: MIT
// Server thread of the own world: commands, fields, the pull on entities, damage; and the world's file.
#include "Runtime.h"
#include <cctype>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <random>
#include <unistd.h>

namespace gravityapi::runtime {
namespace {
constexpr std::uint32_t kFall = 0xce6b34f6, kRuntimeId = 0xfc0dbbb5, kHeadYaw = 0xbabe7211, kBodyYaw = 0xd7f64bba;
constexpr std::uintptr_t kCommandOk = 0x14416218;
constexpr int kFallCause = 5, kSuffocation = 4, kVoid = 12;
thread_local bool tOwnHurt = false;
Vec3 middle(Actor *a) { const BoxF &b = *box(a); return {(b.lo.x + b.hi.x) * .5, (b.lo.y + b.hi.y) * .5, (b.lo.z + b.hi.z) * .5}; }
struct CommandContext { std::string line; void *origin; };
#ifdef __ANDROID__
static_assert(offsetof(CommandContext, origin) == 0x18);
#endif

/// Acceleration by the game per tick, or 0 for what flies, swims, hangs or is a boss.
double weigh(std::uint32_t type, const std::string &k) {
    for (const char *w : {"bat", "ghast", "phantom", "bee", "parrot", "allay", "vex", "guardian", "shulker", "ender_dragon", "wither", "blaze", "squid", "cod", "salmon",
                          "pufferfish", "tropicalfish", "dolphin", "axolotl", "tadpole", "turtle", "breeze", "painting", "leash_knot", "lightning_bolt", "area_effect_cloud",
                          "ender_crystal", "fishing_hook", "nautilus", "wind_charge", "fireball", "eye_of_ender_signal"}) {
        const auto at = k.find(w);
        if (at == std::string::npos) continue;
        if (std::string(w) == "wither" && k == "minecraft:wither_skeleton") continue;
        if (std::string(w) == "bat" && k != "minecraft:bat") continue;
        if (std::string(w) == "bee" && k != "minecraft:bee") continue;
        if (std::string(w) == "cod" && k != "minecraft:cod") continue;
        return 0;
    }
    return type & 0x100 ? .08 : type & 0x400000 ? .05 : .04;
}
double weight(Actor *a) {
    static std::map<std::string, double> known; // server thread only
    const std::uint32_t type = call<std::uint32_t>(ActorType, a);
    if (type == 0x13f) return 0;
    const std::string k = kindOf(a);
    const auto [i, fresh] = known.try_emplace(k, 0);
    if (fresh) i->second = weigh(type, k);
    return i->second;
}
bool isVein(const std::string &kind) { return kind == "minecraft:glow_lichen" || kind == "minecraft:sculk_vein"; }
BlockPos beside(const BlockPos &p, Dir d) { const Vec3 v = vec(d); return {p.x + (int)v.x, p.y + (int)v.y, p.z + (int)v.z}; }
std::string worldFolder() {
    std::string found;
    if (DIR *dir = opendir("/proc/self/fd")) {
        while (const dirent *e = readdir(dir)) {
            char to[1024];
            const ssize_t n = readlink((std::string("/proc/self/fd/") + e->d_name).c_str(), to, sizeof to - 1);
            if (n <= 0) continue;
            const std::string path(to, (size_t)n);
            const auto w = path.find("/minecraftWorlds/"), db = path.find("/db/", w == std::string::npos ? 0 : w);
            if (w != std::string::npos && db != std::string::npos) { found = path.substr(w + 17, db - w - 17); break; }
        }
        closedir(dir);
    }
    for (char &c : found) if (!std::isalnum((unsigned char)c) && c != '-' && c != '_' && c != '=' && c != '+') c = '_';
    return found;
}
} // namespace

// ------------------------------------------------------------------ commands

struct Ruler final : CommandHost {
    Runtime &r;
    Actor *player, *host; // server side; who sent it, who owns the world
    void *lvl;
    Ruler(Runtime &rt, Actor *p, Actor *h) : r(rt), player(p), host(h), lvl(engine::level(h)) {}
    bool isHost(long long id) const { return id == r.mLocalId; }
    Target of(Actor *a) const { const long long id = uniqueId(a); return {id, isPlayer(a), isHost(id), nameOf(a)}; }
    Actor *body(const Target &t) const { return Runtime::find(lvl, t.id); }

    Target self() override { return of(player); }
    bool op() override { return player == host || r.settings.guestsAreOperators; }
    const Settings &settings() override { return r.settings; }
    int dimension() override { return dimensionOf(player); }
    Vec3 position() override { const BoxF &b = *box(player); return {(b.lo.x + b.hi.x) * .5, b.lo.y, (b.lo.z + b.hi.z) * .5}; }
    Zones &zones() override { return r.mZones; }
    void zonesChanged() override { r.mDirty = true; }
    bool showZones(bool toggle) override {
        if (toggle) r.mShowZones = !r.mShowZones;
        return r.mShowZones;
    }
    Fields &fields() override { return r.mFields; }
    void fieldsChanged() override { r.mFields.rebuild(); r.mDirty = true; }
    std::optional<Aim> aim() override { return r.aim(player); }
    bool ownEffects(const Target &t) override { if (t.host) return true; Actor *a = body(t); return a && weight(a) > 0; }
    Effects &effects(const Target &t) override { r.mDirty = true; return r.being(t.id).effects; }
    std::string nameHeld(const GravityItem &item) override {
        const Item i = held(player, 0);
        if (!i.stack) return "Hold something in your hand first.";
        if (item.kind == GravityItem::Plating && !isVein(i.kind)) return "Hold glow lichen or a sculk vein for plating.";
        return engine::nameHeld(player, item.name()) ? "" : "This thing cannot be named.";
    }
    double random() override { static std::mt19937_64 g{std::random_device{}()}; return std::uniform_real_distribution<double>()(g); }

    std::vector<std::string> mods() override { return r.mods(); }
    Pull gravity(const Target &t) override {
        if (t.host) return {r.me.gravity, r.me.strength, r.me.zone, r.me.ownGravity, r.me.ownStrength};
        Pull p;
        if (const auto it = r.mBeings.find(t.id); it != r.mBeings.end() && it->second.own) { p.direction = p.own = it->second.own->first; p.strength = p.ownStrength = it->second.own->second; }
        return p;
    }
    bool setGravity(const Target &t, Dir d, double k) override {
        if (t.host) { r.me.setGravity(d, k); r.mHoldTicks = 0; }
        else {
            Actor *a = body(t);
            if (!a || weight(a) == 0) return false;
            Being &b = r.being(t.id);
            if (d == Dir::Down && k == 1) b.own.reset();
            else b.own = std::pair{d, clampd(k, 0, 20)};
        }
        return r.mDirty = true;
    }
    std::optional<Dir> relative(const Target &t, const std::string &word) override {
        Actor *a = body(t);
        const double yaw = a && turn(a) ? turn(a)->yaw : 0;
        if (t.host) return r.me.relative(word, r.mLocal ? turn(r.mLocal)->yaw : yaw);
        Mover c;
        c.gravity = gravity(t).own;
        c.frame = Quat::between({0, 1, 0}, vec(opposite(c.gravity)));
        return c.relative(word, yaw);
    }

    std::vector<Target> select(const std::string &word, std::string &error) override {
        std::vector<Actor *> players;
        for (const auto &[id, at] : r.mPlayers) if (Actor *a = Runtime::find(lvl, id)) players.push_back(a);
        if (word[0] != '@') {
            std::string want = word;
            for (char &c : want) c = (char)std::tolower((unsigned char)c);
            for (Actor *a : players) {
                std::string n = nameOf(a);
                for (char &c : n) c = (char)std::tolower((unsigned char)c);
                if (n == want) return {of(a)};
            }
            error = "No player named " + word;
            return {};
        }
        const char kind = word.size() > 1 ? word[1] : 0;
        if (!std::strchr("aeprs", kind) || !kind) { error = "Unknown selector: " + word; return {}; }
        std::string type, name;
        double far = 128, near = 0;
        int count = kind == 'p' || kind == 'r' ? 1 : 0;
        if (const auto open = word.find('['); open != std::string::npos) {
            const auto close = word.rfind(']');
            if (close == std::string::npos || close < open) { error = "Missing ] in " + word; return {}; }
            std::string part, all = word.substr(open + 1, close - open - 1) + ",";
            for (char c : all) {
                if (c != ',') { part += c; continue; }
                const auto eq = part.find('=');
                std::string key = part.substr(0, eq), value = eq == std::string::npos ? "" : part.substr(eq + 1);
                std::erase_if(key, [](unsigned char x) { return std::isspace(x); });
                std::erase(value, '"');
                part.clear();
                if (key.empty()) continue;
                if (key == "type") type = value;
                else if (key == "name") name = value;
                else if (key == "r") far = std::clamp(std::atof(value.c_str()), 0., 256.);
                else if (key == "rm") near = std::atof(value.c_str());
                else if (key == "c" || key == "limit") count = std::atoi(value.c_str());
                else { error = "Selectors know type, name, r, rm and c, not " + key; return {}; }
            }
        }
        if (kind == 's') return {of(player)};
        const Vec3 at = position();
        std::vector<Actor *> all = kind == 'e' ? entities(call<void *>(SourceOf, player), Box{at, at}.grow(far)) : players;
        std::vector<std::pair<double, Actor *>> hits;
        const bool no = !type.empty() && type[0] == '!';
        std::string want = no ? type.substr(1) : type;
        if (!want.empty() && want.find(':') == std::string::npos) want = "minecraft:" + want;
        for (Actor *a : all) {
            if (!a || !alive(a) || dimensionOf(a) != dimension()) continue;
            const double k = (middle(a) - at).len();
            if (k > far + 2 || k < near || (!want.empty() && (kindOf(a) == want) == no) || (!name.empty() && nameOf(a) != name)) continue;
            hits.emplace_back(kind == 'r' ? random() : k, a);
        }
        std::sort(hits.begin(), hits.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        if (count > 0 && hits.size() > (size_t)count) hits.resize((size_t)count);
        std::vector<Target> out;
        for (const auto &h : hits) out.push_back(of(h.second));
        return out;
    }
};

namespace {
/// Questions and refusals answer even when the chat is kept clean.
bool asks(const std::string &line) {
    const auto w = split(line);
    for (size_t i = 1; i < w.size() && i < 4; i++) if (w[i] == "get" || w[i] == "list" || w[i] == "compute" || w[i] == "help") return true;
    return w.size() == 1 || w[1] == "mods";
}
} // namespace

void Runtime::run(const std::string &line, Actor *player, bool quiet) {
    Actor *host = mServerHost;
    if (!host || !player) return;
    Ruler c(*this, player, host);
    const Reply reply = runCommand(line, c);
    if (reply.ok && (quiet || !asks(line)) && settings.hideChat) return;
    for (const auto &l : reply.lines) say(player, (reply.ok ? "" : "\xc2\xa7" "c") + l);
}

void Runtime::queue(const std::string &line, bool quiet) {
    std::lock_guard g(lock);
    if (quiet && !mQueue.empty() && mQueue.back().second && line.find_first_of("0123456789") != std::string::npos) { // a slider in motion: only its last value counts
        const auto &before = mQueue.back().first;
        const auto cut = line.rfind(' ');
        if (cut != std::string::npos && before.compare(0, cut + 1, line, 0, cut + 1) == 0 && before.find(' ', cut + 1) == std::string::npos) mQueue.pop_back();
    }
    if (mQueue.size() < 64) mQueue.emplace_back(line, quiet);
}

std::optional<std::uint32_t> Runtime::command(void *ctx) {
    std::lock_guard g(lock);
    const auto &[line, origin] = *static_cast<const CommandContext *>(ctx);
    if (!isOurs(line) || !settings.enabled) return std::nullopt;
    const std::uint32_t ok = *reinterpret_cast<const std::uint32_t *>(gBase + kCommandOk);
    if (onClient()) { // typed by the owner of this phone
        if (!own()) return std::nullopt;
        queue(line, false);
        return ok;
    }
    if (std::this_thread::get_id() != mServerThread || !own()) return std::nullopt;
    Actor *who = origin ? slot<Actor *>(origin, 0x38) : nullptr;
    if (who && isPlayer(who)) run(line, who);
    else if (mServerHost) { // command block or console: silent
        Ruler c(*this, mServerHost, mServerHost);
        runCommand(line, c);
    }
    return ok;
}

// ------------------------------------------------------------------ ticks

void Runtime::serverTick(Actor *p) {
    std::lock_guard g(lock);
    if (!p || mLocalId == 0) return;
    if (!settings.enabled) return;
    const long long id = uniqueId(p);
    const auto *run = static_cast<const std::uint64_t *>(component(p, kRuntimeId, 8));
    mPlayers[id] = now();
    if (id != mLocalId && !(run && *run == mLocalRuntime)) return;
    mServerThread = std::this_thread::get_id();
    if (now() - mServerSeen > 2 || level(p) != mServerLevel || !mLoaded || !mOpen) loadWorld();
    mServerLevel = level(p);
    mServerSeen = now();
    mServerHost = p;
    mServerState = place(p);
    mServerTicks++;
    mFields.multiplier = settings.gravityMultiplier;
    ownerTick(p);
    worldTick(p);
    snapshot(p);
}

void Runtime::ownerTick(Actor *p) {
    Being &h = being(mLocalId);
    h.player = true;
    std::vector<std::pair<std::string, bool>> todo;
    todo.swap(mQueue);
    for (const auto &[l, quiet] : todo) run(l, p, quiet);
    if (!alive(p)) { mHurt = 0; return; }
    mAnchor.reset();
    for (int hand : {1, 0}) if (const auto item = parseItem(held(p, hand).name); item && item->kind == GravityItem::Anchor) mAnchor = item->direction;
    float *fall = static_cast<float *>(component(p, kFall, 4));
    if (!mMoving && mFallen > 0 && fall) *fall = std::max(*fall, (float)mFallen);
    mFallen = 0;
    if (!mMoving && mHurt <= 0) return;
    if (fall && mMoving) *fall = 0;
    if (mMoving) place(p)->delta = {};
    if (mMoving && !mCrawl && call<bool>(StatusFlag, p, 114)) call<void>(StatusSet, p + 8, 114, false); // friends see him stand, too
    if (mMoving && mLocal && me.visual()) { // friends without the mod see him upright: let him look where he looks
        const Turn &t = *turn(mLocal);
        const Vec3 v = me.view(t.pitch, t.yaw);
        const float pitch = (float)(-std::asin(clampd(v.y, -1, 1)) / kRad), yaw = (float)(std::atan2(-v.x, v.z) / kRad);
        turn(p)->pitch = pitch;
        if (v.x * v.x + v.z * v.z > 1e-4) {
            turn(p)->yaw = yaw;
            if (auto *y = static_cast<float *>(component(p, kHeadYaw, 8))) *y = yaw;
        }
        if (const Vec3 to = me.frame.turn(lookVector(0, mGait.body)); to.x * to.x + to.z * to.z > .01)
            if (auto *y = static_cast<float *>(component(p, kBodyYaw, 8))) *y = (float)(std::atan2(-to.x, to.z) / kRad);
    }
    double dmg = std::exchange(mHurt, 0);
    int cause = kFallCause;
    if (me.gravity != Dir::Down && ((settings.voidAbove && me.feet.y > 320 + settings.voidHeight) || (settings.voidSideways && me.fallDistance > settings.voidFall))) { dmg = 4; cause = kVoid; }
    if (dmg > 0) {
        tOwnHurt = true;
        engine::hurt(p, cause, (float)dmg);
        tOwnHurt = false;
    }
}

void Runtime::pull(Actor *a, Dir dir, double strength) {
    if (dir == Dir::Down && std::abs(strength - 1) < 1e-6) return;
    const double g = weight(a);
    if (g == 0 || !alive(a)) return;
    const Vec3 v = (vec(dir) * strength + Vec3{0, 1, 0}) * g;
    Vec3f to = place(a)->delta;
    to = {to.x + (float)v.x, to.y + (float)v.y, to.z + (float)v.z};
    call<void>(SetSpeed, a, (const Vec3f *)&to);
    if (dir == Dir::Down) return;
    if (float *fall = static_cast<float *>(component(a, kFall, 4))) *fall = 0;
    mPulls[uniqueId(a)] = {dir, now()};
}

void Runtime::worldTick(Actor *host) {
    void *lvl = level(host);
    const double t = now();
    std::erase_if(mPlayers, [&](const auto &p) { return t - p.second > 5; });
    std::erase_if(mPulls, [&](const auto &p) { return t - p.second.at > 2; });
    std::map<long long, Actor *> pulled;
    for (auto it = mBeings.begin(); it != mBeings.end();) {
        auto &[id, b] = *it;
        Actor *a = find(lvl, id);
        if (!a) { ++it; continue; }
        if (!alive(a)) { b.dead = true; ++it; continue; }
        if (b.dead) {
            b.dead = false;
            b.effects.all.clear();
            if (settings.resetGravityOnRespawn && id == mLocalId) me.setGravity(Dir::Down, 1);
            mDirty = true;
        }
        if (!b.effects.all.empty()) { b.effects.tick(); mDirty = true; }
        if (!b.player && (b.own || !b.effects.all.empty())) pulled[id] = a;
        if (id != mLocalId && b.plain()) it = mBeings.erase(it);
        else ++it;
    }
    std::erase_if(mOverrides, [&](Override &o) { return o.ticks >= 0 && --o.ticks < 0; });
    for (const Override &o : mOverrides) if (o.entity != mLocalId) if (Actor *a = find(lvl, o.entity); a && alive(a)) pulled[o.entity] = a;
    for (auto it = mPushes.begin(); it != mPushes.end();) {
        if (it->first == mLocalId) { ++it; continue; } // his own tick does it
        if (Actor *a = find(lvl, it->first); a && alive(a)) {
            const Vec3f v = place(a)->delta, to{v.x + (float)it->second.x, v.y + (float)it->second.y, v.z + (float)it->second.z};
            call<void>(SetSpeed, a, (const Vec3f *)&to);
        }
        it = mPushes.erase(it);
    }
    const bool everybody = std::any_of(mModifiers.begin(), mModifiers.end(), [](const Modifier &m) { return m.targets & GRAVITY_MODIFY_ENTITIES; });
    for (const auto &[pid, at] : mPlayers) {
        Actor *p = find(lvl, pid);
        if (!p) continue;
        const int dim = dimensionOf(p);
        void *source = call<void *>(SourceOf, p);
        const Vec3 m = middle(p);
        const Box near{m - Vec3{96, 96, 96}, m + Vec3{96, 96, 96}};
        const auto look = [&](const Box &b) {
            if (!b.hits(near)) return;
            const Box area{{std::max(b.lo.x, near.lo.x), std::max(b.lo.y, near.lo.y), std::max(b.lo.z, near.lo.z)}, {std::min(b.hi.x, near.hi.x), std::min(b.hi.y, near.hi.y), std::min(b.hi.z, near.hi.z)}};
            for (Actor *a : entities(source, area)) if (a) if (const long long id = uniqueId(a)) pulled[id] = a;
        };
        for (const Zone &z : mZones.all) if (z.dimension == dim) look(z.box);
        for (const Generator &g : mFields.generators) if (g.dimension == dim && g.on) { const Vec3 c{g.at.x + .5, g.at.y + .5, g.at.z + .5}; look(Box{c, c}.grow(g.radius)); }
        // plates lie side by side: one search for all of them
        std::optional<Box> all;
        for (const Plate &q : mFields.plates) if (q.dimension == dim && q.reach.hits(near)) {
            if (!all) all = q.reach;
            all->lo = {std::min(all->lo.x, q.reach.lo.x), std::min(all->lo.y, q.reach.lo.y), std::min(all->lo.z, q.reach.lo.z)};
            all->hi = {std::max(all->hi.x, q.reach.hi.x), std::max(all->hi.y, q.reach.hi.y), std::max(all->hi.z, q.reach.hi.z)};
        }
        if (all) look(*all);
        if (everybody || std::abs(mFields.dimension(dim) * mFields.multiplier - 1) > 1e-6) look(Box{m, m}.grow(64));
        checkFields(p);
    }
    for (const auto &[id, a] : pulled) {
        if (isPlayer(a) || weight(a) == 0) continue;
        const BoxF &b = *box(a);
        const auto known = mBeings.find(id);
        const auto last = mPulls.find(id);
        Situation s;
        s.dimension = dimensionOf(a);
        s.now = last != mPulls.end() ? last->second.dir : Dir::Down;
        const Vec3 c = middle(a), up = vec(opposite(s.now));
        const double half = std::abs(up.y) * (b.hi.y - b.lo.y) * .5 + (std::abs(up.x) + std::abs(up.z)) * (b.hi.x - b.lo.x) * .5;
        s.feet = c - up * (half - .01);
        s.head = c + up * (half * .8);
        s.w = b.hi.x - b.lo.x;
        if (known != mBeings.end()) {
            if (known->second.own) { s.base = known->second.own->first; s.strength = known->second.own->second; }
            s.effects = &known->second.effects;
        }
        if (known == mBeings.end() || !known->second.own) s.zone = mZones.pick(s.dimension, c); // his own gravity counts more than a zone, as in Gravity Climb
        Force f = mFields.resolve(s);
        adjust(f, id, a, false, s.dimension, s.feet, c);
        auto &told = mTold.try_emplace(id, Dir::Down, 1.).first->second;
        if (told.first != f.direction) emit(GRAVITY_EVENT_CHANGED, id, f.by.empty() ? "own" : f.by, 0, told.first, f.direction, told.second, f.strength, c);
        told = {f.direction, f.strength};
        pull(a, f.direction, f.strength);
    }
    for (auto it = mTold.begin(); it != mTold.end();) { // nothing pulls them any more
        if (pulled.count(it->first)) { ++it; continue; }
        if (it->second.first != Dir::Down) emit(GRAVITY_EVENT_CHANGED, it->first, "own", 0, it->second.first, Dir::Down, it->second.second, 1);
        it = mTold.erase(it);
    }
}

int Runtime::movable(long long id) {
    if (id == mLocalId) return GRAVITY_OK;
    if (mPlayers.count(id)) return GRAVITY_NOT_POSSIBLE;
    if (std::this_thread::get_id() == mServerThread) { // only here the game may be asked
        Actor *a = find(mServerLevel, id);
        return !a || !alive(a) ? GRAVITY_NOT_FOUND : weight(a) > 0 ? GRAVITY_OK : GRAVITY_NOT_POSSIBLE;
    }
    for (const Seen &s : mSeen) if (s.id == id) return s.movable ? GRAVITY_OK : GRAVITY_NOT_POSSIBLE;
    return mBeings.count(id) || mTold.count(id) ? GRAVITY_OK : GRAVITY_NOT_FOUND;
}

/// What is around the player, for get_entities. Only while somebody asks for it.
void Runtime::snapshot(Actor *owner) {
    if (now() - mSeenAsked > 5) { mSeen.clear(); return; }
    if (mServerTicks % 5 != 0) return;
    mSeen.clear();
    const Vec3 m = middle(owner);
    for (Actor *a : entities(call<void *>(SourceOf, owner), Box{m, m}.grow(64))) {
        if (!a || !alive(a) || mSeen.size() >= 2000) continue;
        const long long id = uniqueId(a);
        const bool player = isPlayer(a);
        if (id) mSeen.push_back({id, player ? "minecraft:player" : kindOf(a), middle(a), dimensionOf(a), player, player ? id == mLocalId : weight(a) > 0});
    }
}

// ------------------------------------------------------------------ plating, generators and named things

/// Takes away plates and generators whose block is gone. Near a player only, and after five seconds of absence:
/// parts of the world that are still loading look empty.
void Runtime::checkFields(Actor *p) {
    if (mServerTicks % 20 != 0 || mServerTicks < 200) return;
    const Vec3 m = middle(p);
    const int dim = dimensionOf(p);
    Blocks blocks;
    blocks.use(call<void *>(SourceOf, p));
    const auto near = [&](int d, const BlockPos &b) { return d == dim && (Vec3{b.x + .5, b.y + .5, b.z + .5} - m).len2() < 24 * 24; };
    const auto gone = [&](auto &x, bool there) { x.missing = there ? 0 : x.missing + 1; return x.missing >= 5; };
    const auto a = std::erase_if(mFields.plates, [&](Plate &q) { return !q.owner && near(q.dimension, q.cell) && gone(q, q.block ? isVein(blocks.kind(q.cell)) : blocks.block(q.wall()).solid); });
    const auto b = std::erase_if(mFields.generators, [&](Generator &g) { return !g.owner && near(g.dimension, g.at) && gone(g, g.block.empty() ? blocks.block(g.at).solid : blocks.kind(g.at) == g.block); });
    if (a || b) { mFields.rebuild(); mDirty = true; }
}

void Runtime::tell(Actor *player, const std::string &text) {
    if (!settings.hideChat || player != mServerHost) say(player, text);
}

std::optional<CommandHost::Aim> Runtime::aim(Actor *p) {
    Vec3 eye{place(p)->pos.x, place(p)->pos.y, place(p)->pos.z}, look = lookVector(turn(p)->pitch, turn(p)->yaw);
    if (p == mServerHost && mLocal) {
        const Turn &t = *turn(mLocal);
        look = mMoving ? me.view(t.pitch, t.yaw) : lookVector(t.pitch, t.yaw);
        if (mMoving) eye = me.eyeAt(1);
    }
    Blocks blocks;
    blocks.use(call<void *>(SourceOf, p));
    const double reach = 8, far = blocks.ray(eye, look, reach);
    if (far >= reach - 1e-6) return std::nullopt;
    const Vec3 hit = eye + look * far, in = hit + look * 1e-3;
    CommandHost::Aim a{BlockPos::of(in), Dir::Up};
    double best = 1e30; // the side of the block he sees that is nearest to the hit
    for (Dir d : kDirs) {
        if (look.dot(vec(d)) >= -1e-6) continue;
        const int i = axisOf(d);
        const double side = (i == 0 ? a.wall.x : i == 1 ? a.wall.y : a.wall.z) + (positive(d) ? 1 : 0), k = std::abs(at(hit, i) - side);
        if (k < best) { best = k; a.face = d; }
    }
    return a;
}

Runtime::Use Runtime::useBefore(void *mode, void *stack, const BlockPos *at, int face) {
    std::lock_guard g(lock);
    Use u;
    if (!mode || !own() || !mLoaded || std::this_thread::get_id() != mServerThread) return u;
    Actor *p = field<Actor *>(mode, 8);
    if (!p || !isPlayer(p)) return u;
    const Item i = itemOf(stack);
    u.kind = i.kind;
    if (!i.name.empty()) u.item = parseItem(i.name);
    if (at && face >= 0 && face < 6) {
        u.onBlock = true;
        u.at = *at;
        u.face = static_cast<Dir>(face);
        Blocks blocks;
        blocks.use(call<void *>(SourceOf, p));
        // a vein that is already there gets another side
        u.cell = isVein(blocks.kind(u.at)) ? u.at : beside(u.at, u.face);
        if (u.item) u.before = blocks.kind(u.cell);
    }
    const bool tool = i.kind.empty() || i.kind == "minecraft:amethyst_shard";
    if (u.item || (u.onBlock && tool && !(mFields.plates.empty() && mFields.generators.empty()))) u.player = p;
    return u;
}

void Runtime::useAfter(const Use &u) {
    std::lock_guard g(lock);
    if (!own()) return;
    Actor *p = u.player;
    const long long id = uniqueId(p);
    const int dim = dimensionOf(p);
    const bool places = u.item && (u.item->kind == GravityItem::Plating || u.item->kind == GravityItem::Generator);
    if (!places) { // one tap can arrive twice, as a tap on the block and one in the air
        double &last = mTaps[id];
        if (now() - last < .3) return;
        last = now();
        if (mTaps.size() > 200) mTaps.clear();
    }
    Blocks blocks;
    blocks.use(call<void *>(SourceOf, p));
    if (!u.item) { // bare hand or amethyst on a plate or a generator
        Plate *q = mFields.plate(dim, u.cell, opposite(u.face));
        if (!q) q = mFields.plate(dim, u.at, opposite(u.face));
        if (q && q->owner) q = nullptr; // made by a mod: not for hands
        if (!q && isVein(blocks.kind(u.at))) for (auto &o : mFields.plates) if (!o.owner && o.dimension == dim && o.cell.x == u.at.x && o.cell.y == u.at.y && o.cell.z == u.at.z) { q = &o; break; }
        if (q) {
            if (!u.kind.empty()) q->level = std::min(q->level + 1, 64);
            else if (q->level > 1) q->level--;
            else q->attract = !q->attract;
            tell(p, std::string("Side: ") + name(q->side) + "  Range: " + std::to_string(q->level) + "  Force: " + (q->attract ? "Attract" : "Repulse"));
            mFields.rebuild();
            mDirty = true;
        } else if (Generator *o = mFields.generator(dim, u.at); o && !o->owner && u.kind.empty()) {
            o->on = !o->on;
            tell(p, o->on ? "Gravity generator on" : "Gravity generator off");
            mDirty = true;
        }
        return;
    }
    const GravityItem &item = *u.item;
    const char *guest = "This works for the player whose phone runs the world.";
    switch (item.kind) {
    case GravityItem::Anchor: return; // works by being held
    case GravityItem::Changer:
        if (id != mLocalId) return tell(p, guest);
        me.setGravity(item.direction, me.ownStrength);
        mHoldTicks = 0;
        mDirty = true;
        return tell(p, std::string("Gravity: ") + name(item.direction));
    case GravityItem::ChangerAoe: {
        const BoxF &b = *box(p);
        int n = 0;
        for (Actor *a : entities(call<void *>(SourceOf, p), Box{{b.lo.x, b.lo.y, b.lo.z}, {b.hi.x, b.hi.y, b.hi.z}}.grow(3))) {
            if (!a || isPlayer(a) || weight(a) == 0) continue;
            Being &o = being(uniqueId(a));
            const double k = o.own ? o.own->second : 1;
            if (item.direction == Dir::Down && k == 1) o.own.reset();
            else o.own = std::pair{item.direction, k};
            n++;
        }
        mDirty = true;
        return tell(p, std::string("Gravity ") + name(item.direction) + " for " + std::to_string(n) + " around you");
    }
    case GravityItem::Potion:
        if (id != mLocalId) return tell(p, guest);
        being(id).effects.give(item.effect, 9600, item.level);
        mDirty = true;
        return tell(p, item.name().substr(10) + " for 8 minutes");
    case GravityItem::Plating: {
        if (!u.onBlock || !isVein(blocks.kind(u.cell)) || mFields.plates.size() >= 4096) return;
        const Dir side = opposite(u.face);
        if (mFields.plate(dim, u.cell, side)) return;
        Plate q;
        q.dimension = dim;
        q.cell = u.cell;
        q.side = side;
        q.level = item.level;
        q.attract = item.attract;
        q.block = true;
        mFields.plates.push_back(q);
        mFields.rebuild();
        mDirty = true;
        return tell(p, "Gravity plating placed. Bare hand: less range or turn the force; amethyst shard: more range.");
    }
    case GravityItem::Generator: {
        if (!u.onBlock) return;
        const std::string kind = blocks.kind(u.cell);
        if (kind.empty() || kind == u.before || kind == "minecraft:air" || mFields.generator(dim, u.cell) || mFields.generators.size() >= 256) return;
        gravityapi::Generator o;
        o.dimension = dim;
        o.at = u.cell;
        o.block = kind;
        mFields.generators.push_back(o);
        mDirty = true;
        return tell(p, "Gravity generator placed: 20 blocks around it. Bare hand turns it off and on.");
    }
    }
}

bool Runtime::trusts(const void *state) {
    std::lock_guard g(lock);
    return mMoving && state && state == mServerState && own() && std::this_thread::get_id() == mServerThread;
}

bool Runtime::hurts(Actor *a, void *source) {
    std::lock_guard g(lock);
    if (!a || !source || !own() || std::this_thread::get_id() != mServerThread) return true;
    const int cause = field<int>(source, 8);
    return !(uniqueId(a) == mLocalId && mMoving && !tOwnHurt && (cause == kSuffocation || cause == kFallCause)); // the game's box is upright, his is not
}

// ------------------------------------------------------------------ the world's file

void Runtime::open(const std::filesystem::path &dataDir) {
    mDir = dataDir / "worlds";
    std::error_code e;
    std::filesystem::create_directories(mDir, e);
}
void Runtime::close() {
    save(true);
}

void Runtime::loadWorld() {
    if (mDirty) saveWorld();
    dropWorld();
    mWorld = worldFolder();
    if (mWorld.empty()) mWorld = "world";
    mBeings.clear();
    mPulls.clear();
    mPlayers.clear();
    mZones = {};
    mFields = {};
    mAnchor.reset();
    mZone.clear();
    mHoldTicks = 0;
    mServerTicks = 0;
    mQueue.clear();
    mHurt = 0;
    mServerSeen = now();
    const bool keep = me.keepTwist;
    const Vec3 at = me.feet;
    me = {};
    me.keepTwist = keep;
    me.reset(at);
    mMoving = false;
    mNote.clear();
    try {
        if (std::ifstream in(mDir / (mWorld + ".json")); in) {
            const auto j = nlohmann::json::parse(in);
            me.setGravity(parseDir(j.value("gravity", "down")).value_or(Dir::Down), j.value("strength", 1.));
            if (j.contains("zones")) mZones.load(j["zones"]);
            if (j.contains("fields")) mFields.load(j["fields"]);
            if (j.contains("entities")) for (const auto &[id, o] : j["entities"].items()) {
                Being &b = being(std::strtoll(id.c_str(), nullptr, 10));
                if (o.contains("effects")) b.effects.load(o["effects"]);
                b.player = o.value("player", false);
                if (o.contains("gravity")) b.own = std::pair{parseDir(o["gravity"].get<std::string>()).value_or(Dir::Down), clampd(o.value("strength", 1.), 0, 20)};
            }
        }
    } catch (const std::exception &e) { mNote = std::string("world file not readable: ") + e.what(); }
    mLoaded = true;
    mOpen = true;
    emit(GRAVITY_EVENT_WORLD_OPENED, mLocalId);
    mDirty = false;
    mSaved = now();
}

void Runtime::saveWorld() {
    if (!mLoaded || mDir.empty() || mWorld.empty()) return;
    nlohmann::json j{{"gravity", name(me.ownGravity)}, {"strength", me.ownStrength}, {"zones", mZones.save()}, {"fields", mFields.save()}}, all = nlohmann::json::object();
    for (const auto &[id, b] : mBeings) {
        if (b.plain()) continue;
        nlohmann::json o{{"player", b.player}};
        if (!b.effects.all.empty()) o["effects"] = b.effects.save();
        if (b.own) { o["gravity"] = name(b.own->first); o["strength"] = b.own->second; }
        all[std::to_string(id)] = std::move(o);
    }
    j["entities"] = std::move(all);
    const auto file = mDir / (mWorld + ".json"), part = mDir / (mWorld + ".part");
    std::error_code e;
    {
        std::ofstream out(part, std::ios::trunc);
        out << j.dump(1);
        if (!out.flush()) { mNote = "could not write the world file"; return; }
    }
    std::filesystem::rename(part, file, e);
    mDirty = false;
    mSaved = now();
}
void Runtime::save(bool force) {
    std::lock_guard g(lock);
    if (mDirty && (force || now() - mSaved > 5)) saveWorld();
}

std::string Runtime::status() {
    std::lock_guard g(lock);
    char b[1600];
    std::snprintf(b, sizeof b,
                  "own world: %s (%s)\nclient ticks: %ld\nmoved by the mod: %s, standing: %s, attached: %s, axis: %s\ngravity: %s x%.2f by %s\n"
                  "feet: %.3f %.3f %.3f\nspeed: %.4f %.4f %.4f\ninput: %.2f %.2f jump %d sneak %d\nlast probe: %s\nlegs: %.2f at %.1f, body %.0f, crawling: %s, poses put right: %ld, pictures on the game thread: %ld, elsewhere: %ld\n"
                  "eye: %.2f of %.2f above the anchor, view straight: %s, camera %.2f %.2f %.2f, shift by the game: %.2f, by water: %.2f, bones kept moving: %ld\n"
                  "zones: %zu, plates: %zu, generators: %zu, anchor: %s, this dimension: x%.2f\n"
                  "entities with own gravity: %zu, pulled now: %zu, players: %zu, overrides: %zu, modifiers: %zu, listeners: %zu\n",
                  own() ? "yes" : "no", mWorld.c_str(), mTicks, mMoving ? "yes" : "no", me.onGround ? "yes" : "no", me.attached ? "yes" : "no", name(me.axis), name(me.gravity), me.strength, mSource.c_str(),
                  me.feet.x, me.feet.y, me.feet.z, me.vel.x, me.vel.y, me.vel.z, mLeft, mForward, mJump, mSneak, me.info.substr(0, 200).c_str(), mGait.speed, mGait.position, mGait.body, mCrawl ? "yes" : "no", mCrawls,
                  mFramesHere, mFramesElsewhere, me.eyeOffset, me.fullEye, me.straight() ? "yes" : "no", mShown.eye.x, mShown.eye.y, mShown.eye.z, mShakeSeen, mLiquidSeen, mForced, mZones.all.size(), mFields.plates.size(),
                  mFields.generators.size(), mAnchor ? name(*mAnchor) : "none", mFields.dimension(mDimension), mBeings.size(), mPulls.size(), mPlayers.size(), mOverrides.size(), mModifiers.size(), mListeners.size());
    std::string s = "state: " + stateText() + "\n" + b;
    for (const auto &m : mods()) s += "mod: " + m + "\n";
    return s + (mNote.empty() ? "" : "note: " + mNote + "\n") + hooks;
}
} // namespace gravityapi::runtime
