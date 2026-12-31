// SPDX-License-Identifier: MIT
// Client thread: movement and camera of the player of this phone, and how everybody is drawn.
#include "Runtime.h"
#include <chrono>

namespace gravityapi::runtime {
namespace {
constexpr std::uint32_t kMoveInput = 0x018b1887, kRuntimeId = 0xfc0dbbb5, kFall = 0xce6b34f6, kWalkAnimation = 0xda4b8efd, kWalkDistance = 0xcf59bfcf,
                        kBob = 0x21ab4526, kSwimAmount = 0xcf19787c, kBodyYaw = 0xd7f64bba;
constexpr int kSneaking = 1, kSprinting = 3, kGliding = 32, kSwimming = 57, kSleeping = 76, kCrawling = 114;
struct NowBefore { float now, before; };
Vec3f f(const Vec3 &v) { return {(float)v.x, (float)v.y, (float)v.z}; }
Vec3 d(const Vec3f &v) { return {v.x, v.y, v.z}; }
Vec3 feetOf(const BoxF &b) { return {(b.lo.x + b.hi.x) * .5, b.lo.y, (b.lo.z + b.hi.z) * .5}; }
bool has(Actor *a, int flag) { return call<bool>(StatusFlag, a, flag); }
template <class T> T *comp(Actor *a, std::uint32_t number) { return static_cast<T *>(component(a, number, sizeof(T))); }
struct WalkAnimation { float unused, before, now, position, unused2; };
static_assert(sizeof(WalkAnimation) == 0x14);
double angleAt(float before, float after, double t) { return before + wrapDeg(after - before) * t; }
} // namespace

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
Runtime &runtime() { static auto *r = new Runtime; return *r; } // never destroyed: hooks may still run at exit

// ------------------------------------------------------------------ input and movement

void Runtime::inputRead() {
    std::lock_guard g(lock);
    if (!mLocal || !onClient()) return;
    char *in = static_cast<char *>(component(mLocal, kMoveInput, 0x64));
    if (!in) return;
    const std::uint32_t bits = field<std::uint32_t>(in, 0);
    mSneak = bits & 1;
    mJump = bits >> 7 & 1;
    mRise = bits & (1u << 7 | 1u << 3 | 1u << 17);  // the buttons for flying and swimming
    mSink = bits & (1u << 0 | 1u << 2 | 1u << 18);
    float &left = field<float>(in, 0x24), &forward = field<float>(in, 0x28);
    mLeft = clampd(left, -1, 1);
    mForward = clampd(forward, -1, 1);
    if (mMoving) left = forward = 0; // the simulation walks for him
}

void Runtime::moved() {
    std::lock_guard g(lock);
    if (!mMoving || !mLocal || !onClient() || mTeleported) return;
    const Vec3f at = place(mLocal)->pos;
    if ((d(at) - d(mWritten)).len2() > .25) { mTeleported = true; return; } // the server or a command moved him
    if (at.x != mWritten.x || at.y != mWritten.y || at.z != mWritten.z) call<void>(SetPlace, mLocal, (const Vec3f *)&mWritten);
}

Body Runtime::body(Actor *p) {
    Body b;
    b.flying = call<bool>(IsFlying, p);
    b.w = .6;
    // The game tests its own upright box and lets him crawl beside a wall or under a ceiling where he can stand.
    mCrawl = has(p, kCrawling) && !mBlocks.free(orientedBox(me.feet, me.axis, b.w, 1.5).grow(-1e-3));
    // Swimming without water is a leftover of the upright box, too. Lying would put his eyes at the ceiling.
    const auto wet = [&] { for (const Vec3 &at : {me.feet, me.box().center(), me.feet + vec(me.axis) * (b.w * .5)}) if (mBlocks.block(BlockPos::of(at)).water) return true; return false; };
    const bool swimming = has(p, kSwimming) && (!mMoving || wet());
    mDrySwim = has(p, kSwimming) && !swimming;
    const bool lying = swimming || has(p, kGliding) || mCrawl;
    b.sneak = (mSneak || has(p, kSneaking)) && !b.flying;
    b.h = lying ? .6 : b.sneak ? 1.5 : 1.8;
    b.eye = lying ? .4 : b.sneak ? 1.27 : 1.62;
    const Turn &t = *turn(p);
    b.yaw = t.yaw;
    b.pitch = t.pitch;
    const double slow = b.sneak && !lying ? .3 : 1;
    b.left = mLeft * slow;
    b.forward = mForward * slow;
    b.sprint = has(p, kSprinting);
    b.gliding = has(p, kGliding);
    b.swimming = swimming;
    b.sleeping = has(p, kSleeping);
    b.jump = mJump || ((b.flying || b.swimming) && mRise);
    if (b.flying) b.sneak = mSink; // down
    b.passenger = call<void *>(Vehicle, p) != nullptr;
    b.spectator = call<bool>(IsSpectator, p);
    double speed = .1, jump = .42;
    struct List { char *begin, *end; };
    if (const auto *e = call<const List *>(EffectList, p); e && e->end >= e->begin && e->end - e->begin < 0xa0 * 256) {
        for (char *i = e->begin; i + 0xa0 <= e->end; i += 0xa0) {
            const int id = field<int>(i, 0), level = field<int>(i, 0x20);
            if (id == 0 || field<int>(i, 4) == 0) continue;
            if (id == 1) speed *= 1 + .2 * (level + 1);
            else if (id == 2) speed *= std::max(0., 1 - .15 * (level + 1));
            else if (id == 8) { b.jumpBoost = level + 1; jump += .1 * (level + 1); }
            else if (id == 24) b.levitation = level;
            else if (id == 27) b.slowFalling = true;
        }
    }
    b.speed = speed * (b.sprint ? 1.3 : 1);
    b.jumpPower = jump;
    return b;
}

/// Where the game's upright box goes while he stands on a wall: around his middle, moved out of blocks. A box that
/// touches a block makes the game crawl, sneak and push.
Vec3 Runtime::uprightPlace(double wide, double tall) {
    if (!mCrawl) tall = std::max(tall, 1.8); // room to stand, or the game never lets him up again
    const Vec3 c = me.box().center() - Vec3{0, tall * .5, 0};
    const Vec3 ways[] = {vec(me.axis), {0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    for (double air : {.004, -.01}) { // a ceiling he touches exactly counts as a hit after rounding: keep a hair of air
        const auto free = [&](const Vec3 &at) { return mBlocks.free(orientedBox(at, Dir::Up, wide, tall).grow(air)); };
        if (free(c)) return c;
        for (double k = .02; k <= std::max(tall, .6) + .05; k += k < .1 ? .04 : .1) for (const Vec3 &w : ways) if (const Vec3 to = c + w * k; free(to)) return to;
    }
    return c;
}

/// What the game would know if it had walked him: legs, body, bobbing, no crawling. Written again before every picture,
/// because its own systems see him standing still.
void Runtime::dress(Actor *p) {
    if (!mMoving) return;
    if (auto *w = comp<WalkAnimation>(p, kWalkAnimation)) { w->before = (float)mGait.prevSpeed; w->now = (float)mGait.speed; w->position = (float)mGait.position; }
    if (auto *w = comp<NowBefore>(p, kWalkDistance)) *w = {(float)mGait.walked, (float)mGait.prevWalked};
    const float k = settings.viewBobbing ? 1 : 0;
    if (auto *w = comp<NowBefore>(p, kBob)) *w = {(float)mGait.bob * k, (float)mGait.prevBob * k};
    if (auto *w = comp<NowBefore>(p, kBodyYaw)) *w = {(float)mGait.body, (float)mGait.prevBody};
    if (mCrawl) return;
    if (has(p, kCrawling) && onClient()) { mCrawls++; call<void>(StatusSet, p + 8, kCrawling, false); }
    if (mDrySwim && onClient()) { mCrawls++; call<void>(StatusSet, p + 8, kSwimming, false); }
    if (!has(p, kSwimming)) if (auto *w = comp<NowBefore>(p, kSwimAmount)) *w = {}; // how far he lies down
}

/// Hands place and speed to the game. While the simulation moves him, the game sees an upright box around his middle.
void Runtime::write(Actor *p) {
    const BoxF b = *box(p);
    StateVector &s = *place(p);
    const double off = clampd(s.pos.y - b.lo.y, 0, 64);
    const Vec3 feet = me.axis == Dir::Up ? me.feet : uprightPlace(b.hi.x - b.lo.x, b.hi.y - b.lo.y);
    mWritten = f(feet + Vec3{0, off, 0});
    call<void>(SetPlace, p, (const Vec3f *)&mWritten);
    const Vec3f v = mMoving ? Vec3f{} : f(me.vel);
    s.delta = v;
    if (float *fall = static_cast<float *>(component(p, kFall, 4))) *fall = mMoving ? 0 : (float)me.fallDistance;
    if (!mMoving) mFallen = me.fallDistance; // the game goes on with the fall it did not see
}

void Runtime::clientTick(Actor *p) {
    std::lock_guard g(lock);
    if (!p || !place(p) || !box(p) || !turn(p)) return;
    mClientThread = std::this_thread::get_id();
    mTicks++;
    const Vec3 feet = feetOf(*box(p));
    const int dim = dimensionOf(p);
    if (p != mLocal || level(p) != mLevel || dim != mDimension) {
        mLocal = p;
        mLevel = level(p);
        mDimension = dim;
        mMoving = mTeleported = false;
        me.reset(feet);
        mGait = {};
        mTurned.clear();
        mPushes.clear();
    }
    mLocalId = uniqueId(p);
    if (const auto *r = static_cast<const std::uint64_t *>(component(p, kRuntimeId, 8))) mLocalRuntime = *r;
    mBlocks.use(call<void *>(SourceOf, p));
    mBlocks.forget();

    if (!own() || !mLoaded) { // somebody else's world, or switched off
        if (mMoving) { mMoving = false; if (settings.enabled) me.reset(feet); else { me.vel = {}; write(p); } }
        me.reset(feet);
        mZone.clear();
        return;
    }
    Being &h = being(mLocalId);
    me.keepTwist = true;
    me.forced = me.visual(); // still turned: walk him on, whatever ended
    const Body b = body(p);
    if (!alive(p) || b.passenger || b.sleeping || b.spectator) { // the game moves him
        mMoving = mTeleported = false;
        me.reset(feet);
        mPushes.erase(mLocalId);
        return;
    }
    const Vec3f v = place(p)->delta;
    if (!mMoving) {
        me.adopt(feet, d(v), v.y <= 0 && std::abs(mBlocks.collide({0, -.03, 0}, orientedBox(feet, Dir::Up, b.w, b.h)).y) < .0299);
    } else if (mTeleported || (d(place(p)->pos) - d(mWritten)).len2() > .25) {
        me.reset(feet);
    } else if (!(mJump && v.y > .2) && (std::abs(v.x) > .02 || std::abs(v.z) > .02 || v.y > .02)) {
        me.vel += {v.x, std::max(v.y, 0.f), v.z}; // hit, pushed or blown away
    }
    mTeleported = false;
    if (const auto push = mPushes.find(mLocalId); push != mPushes.end()) {
        me.vel += push->second;
        if (!mMoving) { const Vec3f to = f(me.vel); call<void>(SetSpeed, p, (const Vec3f *)&to); }
        mPushes.erase(push);
    }

    if (mLeftZoneTicks > 0 && --mLeftZoneTicks == 0) mLeftZone.clear();
    const std::string was = mZone;
    const Zone *zone = mZones.pick(dim, me.box().center(), mZone, mLeftZone, .3);
    mZone = zone ? zone->name : "";
    if (mZone != was && !was.empty()) { mLeftZone = was; mLeftZoneTicks = 5; }
    {
        Situation s;
        s.dimension = dim;
        s.feet = me.feet;
        s.head = me.feet + vec(me.axis) * (me.h * .9);
        s.walk = me.frame.turn(localInput(b.left, b.forward, b.yaw)).unit();
        s.w = me.w;
        s.grounded = me.attached || me.onGround;
        s.now = me.gravity;
        s.base = me.ownGravity;
        s.strength = me.ownStrength;
        s.zone = zone;
        s.anchor = mAnchor;
        s.effects = &h.effects;
        mFields.multiplier = settings.gravityMultiplier;
        Force f = mFields.resolve(s);
        const auto words = [&](const std::string &by) { return by == "zone" ? "zone \"" + mZone + "\"" : by == "plating" ? "gravity plating" : by == "generator" ? "a gravity generator" : by == "anchor" ? "the anchor in your hand" : by == "effect" ? "a gravity effect" : by; };
        f.by = words(f.by);
        if (f.field) { mHold = f; mHoldTicks = settings.effectLinger; }
        else if (mHoldTicks > 0 && f.by.empty()) { mHoldTicks--; f = mHold; } // no flicker at the border of a field
        else mHoldTicks = 0;
        adjust(f, mLocalId, p, true, dim, me.feet, me.box().center());
        const std::string by = f.by == "own" ? "" : f.by;
        if (!by.empty()) me.applyZone(by, f.direction, f.strength);
        else if (f.direction != me.ownGravity || std::abs(f.strength - me.ownStrength) > 1e-9) me.applyZone("the strength of this dimension or an effect", f.direction, f.strength);
        else me.leaveZone();
        if (const std::string source = me.zone.empty() ? "own" : me.zone; me.gravity != mToldDir || std::abs(me.strength - mToldStrength) > 1e-9 || source != mSource) {
            emit(GRAVITY_EVENT_CHANGED, mLocalId, source, 0, mToldDir, me.gravity, mToldStrength, me.strength, me.feet);
            mSource = source;
            mToldDir = me.gravity;
            mToldStrength = me.strength;
        }
    }

    if (!mMoving) { // go on from the game's own steps
        if (const auto *w = comp<WalkAnimation>(p, kWalkAnimation)) { mGait.prevSpeed = w->before; mGait.speed = w->now; mGait.position = w->position; }
        if (const auto *w = comp<NowBefore>(p, kWalkDistance)) { mGait.walked = w->now; mGait.prevWalked = w->before; }
        if (const auto *w = comp<NowBefore>(p, kBob)) { mGait.bob = w->now; mGait.prevBob = w->before; }
        if (const auto *w = comp<NowBefore>(p, kBodyYaw)) { mGait.body = w->now; mGait.prevBody = w->before; }
    }
    const bool moves = me.needed();
    const double fell = me.fallDistance;
    me.tick(mBlocks, settings, b, moves);
    me.yawShift = 0;
    if (me.hurt > 0) mHurt = std::max(mHurt, me.hurt);
    me.hurt = 0;
    mMoving = me.needed();
    if (moves) mGait.tick(me.frame.conj().turn(me.feet - me.prevFeet), b.yaw, 1, me.attached || me.onGround, b.flying);
    if (moves || mMoving) write(p);
    dress(p);
    const bool grounded = !mMoving || me.attached || me.onGround;
    if (grounded != mGrounded) emit(grounded ? GRAVITY_EVENT_LANDED : GRAVITY_EVENT_LEFT_GROUND, mLocalId, mSource, grounded ? fell : 0, me.gravity, me.gravity, me.strength, me.strength, me.feet);
    mGrounded = grounded;
    const double n = now();
    emit(GRAVITY_EVENT_TICK, mLocalId, mSource, mTickedAt > 0 ? clampd(n - mTickedAt, 0, 1) : .05, me.gravity, me.gravity, me.strength, me.strength, me.feet);
    mTickedAt = n;
}

// ------------------------------------------------------------------ view

void Runtime::frame(void *screen) {
    const double a = frameAlpha(screen);
    std::lock_guard g(lock);
    mAlpha = std::isfinite(a) ? clampd(a, 0, 1) : 1;
    (onClient() ? mFramesHere : mFramesElsewhere)++;
    if (mMoving && mLocal && onClient() && own()) dress(mLocal);
}

std::optional<Vec3> Runtime::viewOf(Actor *a, double alpha) {
    std::lock_guard g(lock);
    if (!mMoving || !me.visual() || !own()) return std::nullopt;
    const bool client = a == mLocal && onClient();
    if (!client && (place(a) != mServerState || std::this_thread::get_id() != mServerThread)) return std::nullopt;
    const Turn &t = *turn(client ? a : mLocal);
    const double k = client ? clampd(alpha, 0, 1) : 1;
    return me.view(angleAt(t.prevPitch, t.pitch, k), angleAt(t.prevYaw, t.yaw, k), k);
}

std::optional<Vec3> Runtime::eyeOf(Actor *a, double alpha) {
    std::lock_guard g(lock);
    if (!mMoving || !own()) return std::nullopt;
    const bool client = a == mLocal && onClient();
    if (!client && (place(a) != mServerState || std::this_thread::get_id() != mServerThread)) return std::nullopt;
    return me.eyeAt(client ? clampd(alpha, 0, 1) : 1);
}

/// The nearest free distance behind the eye: from the middle and from the corners of the picture's front.
double Runtime::roomBehind(const Vec3 &eye, const Quat &view, double far) {
    double best = far;
    const double r = .1;
    for (int i = -1; i < 4; i++) {
        const Vec3 from = i < 0 ? eye : eye + view.turn({i & 1 ? r : -r, i & 2 ? r : -r, 0});
        if (i >= 0 && mBlocks.ray(eye, (from - eye).unit(), (from - eye).len()) < (from - eye).len() - 1e-6) continue; // this corner is inside a block
        best = std::min(best, mBlocks.ray(from, view.turn({0, 0, 1}), far + .2) - (i < 0 ? .2 : .1));
    }
    return std::max(.05, best);
}

Runtime::CameraEdit Runtime::cameraBefore(char *renderer) {
    std::lock_guard g(lock);
    CameraEdit e;
    const bool lines = wantsOutlines();
    if (!lines && mDrawn) { mDrawn = false; if (onLines) onLines({}); }
    if (!renderer || !mLocal || !own()) { mShown = {}; return e; }
    const double t = mAlpha, n = now();
    const Quat frame = mMoving ? me.frameAt(t) : Quat{};
    const Vec3 eye = me.eyeAt(t);
    // When the simulation takes over or lets go, the picture runs on from where it was.
    Shown &s = mShown;
    const double since = n - s.at;
    if (since < .25 && since >= 0 && (eye - s.eye).len2() < 2.25) {
        const double k = std::exp(-since * 14);
        s.offEye = s.offEye * k;
        s.offFrame = Quat::slerp({}, s.offFrame, k);
        if (mMoving != s.moving) {
            s.offEye = s.eye - eye;
            s.offFrame = (s.frame * frame.conj()).unit();
        }
        if (s.offEye.len2() < 1e-8) s.offEye = {};
        if (std::abs(s.offFrame.w) > .9999999) s.offFrame = {};
    } else s.offEye = {}, s.offFrame = {};
    const Quat shownFrame = (s.offFrame * frame).unit();
    const Vec3 shownEye = eye + s.offEye;
    s.eye = shownEye;
    s.frame = shownFrame;
    s.at = n;
    s.moving = mMoving;
    const bool rest = s.offEye.len2() > 0 || !s.offFrame.identity();
    if (!mMoving && !lines && !rest) return e;

    void *client = field<void *>(renderer, 0x1100);
    char *cam = camera(client);
    if (!cam) return e;
    if (!mMoving && !rest) { outlines(cam); return e; }
    auto *q = &field<float>(cam, 0x30), *at = &field<float>(cam, 0x40), *shake = &field<float>(cam, 0x5c + 48);
    std::memcpy(e.quat, q, sizeof e.quat);
    std::memcpy(e.place, at, sizeof e.place);
    std::memcpy(e.shake, shake, sizeof e.shake);
    e.camera = cam;
    const Quat turned = (shownFrame * Quat{q[0], q[1], q[2], q[3]}).unit();
    const bool third = slot<bool>(client, 0x5c0);
    Vec3 where = shownEye;
    if (!mMoving) where = Vec3{at[0], at[1], at[2]} + s.offEye; // the game's own camera, still on its way
    else if (third) {
        const double far = 4;
        if (onClient()) { // closer at once, away again gently
            const double room = roomBehind(shownEye, turned, far), dt = clampd(since, 0, .1);
            mThirdDistance = room < mThirdDistance ? room : mThirdDistance + (room - mThirdDistance) * (1 - std::exp(-dt * 9));
        }
        where += turned.turn({0, 0, 1}) * std::min(mThirdDistance, far);
    } else {
        // Between eye and picture only the bobbing may move something. More comes from the game's idea of his pose.
        const double size = std::sqrt(shake[0] * shake[0] + shake[1] * shake[1] + shake[2] * shake[2]), most = .25;
        mShakeSeen = std::max(mShakeSeen, size);
        if (!(size <= most)) for (int i = 0; i < 3; i++) shake[i] = size > 0 && std::isfinite(size) ? (float)(shake[i] * most / size) : 0;
    }
    q[0] = (float)turned.x; q[1] = (float)turned.y; q[2] = (float)turned.z; q[3] = (float)turned.w;
    at[0] = (float)where.x; at[1] = (float)where.y; at[2] = (float)where.z;
    if (mMoving) {
        e.renderer = renderer;
        e.eye = where;
    }
    if (lines) outlines(cam);
    return e;
}
void Runtime::cameraAfter(const CameraEdit &e) {
    if (!e.camera) return;
    if (e.renderer) {
        // The game lifts the place it draws from by what it worked out for water at its own camera. That is not ours.
        std::lock_guard g(lock);
        const Vec3f &at = field<Vec3f>(e.renderer, 0x628);
        mLiquidSeen = std::max(mLiquidSeen, std::abs((double)at.y - e.eye.y));
        field<Vec3f>(e.renderer, 0x628) = f(e.eye);
        field<Vec3f>(e.renderer, 0xfc4) = f(-e.eye);
    }
    std::memcpy(&field<float>(e.camera, 0x30), e.quat, sizeof e.quat);
    std::memcpy(&field<float>(e.camera, 0x40), e.place, sizeof e.place);
    std::memcpy(&field<float>(e.camera, 0x5c + 48), e.shake, sizeof e.shake);
}

bool Runtime::wantsOutlines() const {
    if (!mLocal || !own()) return false;
    if (mShowZones) return !mZones.all.empty() || !mFields.plates.empty() || !mFields.generators.empty();
    if (!settings.showPlates) return false;
    const auto near = [&](const BlockPos &p) { return (Vec3{p.x + .5, p.y + .5, p.z + .5} - me.feet).len2() < 32 * 32; };
    for (const auto &p : mFields.plates) if (!p.block && p.dimension == mDimension && near(p.cell)) return true;
    return false;
}

void Runtime::outlines(const char *cam) {
    if (!onLines || !screenSize) return;
    const auto [sw, sh] = screenSize();
    if (sw <= 0 || sh <= 0) return;
    const auto *c = reinterpret_cast<const float *>(cam);
    const Quat back = Quat{c[12], c[13], c[14], c[15]}.conj();
    const Vec3 at{c[16], c[17], c[18]};
    const double tall = std::tan(clampd(c[20], .02, 3.1) * .5), wide = tall * (double)sw / sh;
    std::vector<Line> out;
    const auto line = [&](Vec3 a, Vec3 b, std::uint32_t color) {
        a = back.turn(a - at);
        b = back.turn(b - at);
        constexpr double n = -.05; // in front of the camera is -z
        if (a.z > n && b.z > n) return;
        if (a.z > n) a = b + (a - b) * ((n - b.z) / (a.z - b.z));
        if (b.z > n) b = a + (b - a) * ((n - a.z) / (b.z - a.z));
        const auto x = [&](const Vec3 &v) { return (float)clampd(sw * .5 * (1 + v.x / -v.z / wide), -8000, 5 * sw); };
        const auto y = [&](const Vec3 &v) { return (float)clampd(sh * .5 * (1 - v.y / -v.z / tall), -8000, 5 * sh); };
        out.push_back({x(a), y(a), x(b), y(b), color});
    };
    constexpr std::uint32_t colors[6] = {0xffd0d0d0, 0xffffe066, 0xff66a3ff, 0xffff9a57, 0xffb57bff, 0xff62e08a};
    if (mShowZones) for (const Zone &z : mZones.all) {
        if (z.dimension != mDimension || out.size() > 600) continue;
        const Vec3 &lo = z.box.lo, &hi = z.box.hi, mid = z.box.center();
        if ((Vec3{clampd(at.x, lo.x, hi.x), clampd(at.y, lo.y, hi.y), clampd(at.z, lo.z, hi.z)} - at).len2() > 128 * 128) continue;
        const std::uint32_t color = colors[(int)z.direction];
        const auto corner = [&](int i) { return Vec3{i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z}; };
        for (int i = 0; i < 8; i++) for (int b = 1; b < 8; b <<= 1) if (!(i & b)) line(corner(i), corner(i | b), color);
        const Vec3 dir = vec(z.direction), size = z.box.size();
        const double len = clampd(std::min({size.x, size.y, size.z}) * .4, .3, 3);
        const Vec3 tip = mid + dir * len, side = std::abs(dir.y) > .5 ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        line(mid - dir * len, tip, color);
        line(tip, tip - dir * (len * .4) + side * (len * .25), color);
        line(tip, tip - dir * (len * .4) - side * (len * .25), color);
    }
    // plates: a square on the wall and an arrow the way it pulls, where nothing is in front of them
    std::vector<std::pair<double, const Plate *>> plates;
    for (const Plate &p : mFields.plates) {
        if (p.dimension != mDimension || !(mShowZones || (settings.showPlates && !p.block))) continue;
        const Vec3 mid = Vec3{p.cell.x + .5, p.cell.y + .5, p.cell.z + .5} + vec(p.side) * .45;
        if (const double far = (mid - at).len2(); far < 32 * 32 && (at - mid).dot(vec(p.side)) < 0) plates.emplace_back(far, &p);
    }
    std::sort(plates.begin(), plates.end());
    if (plates.size() > 60) plates.resize(60);
    for (auto i = plates.rbegin(); i != plates.rend(); ++i) { // far ones first
        const Plate &p = *i->second;
        const Vec3 n = vec(p.side), mid = Vec3{p.cell.x + .5, p.cell.y + .5, p.cell.z + .5} + n * .48, way = mid - at;
        const double far = way.len();
        if (onClient() && far > .3 && mBlocks.ray(at, way.unit(), far) < far - .05) continue;
        const Vec3 u = std::abs(n.y) > .5 ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, v = n.cross(u);
        const std::uint32_t color = p.attract ? 0xffb57bff : 0xffff9a57;
        const Vec3 c[4] = {mid - u * .46 - v * .46, mid + u * .46 - v * .46, mid + u * .46 + v * .46, mid - u * .46 + v * .46};
        Vec3 q[4];
        bool whole = true;
        for (int k = 0; k < 4; k++) { q[k] = back.turn(c[k] - at); whole &= q[k].z < -.05; }
        if (whole) {
            const auto x = [&](const Vec3 &w) { return (float)clampd(sw * .5 * (1 + w.x / -w.z / wide), -8000, 5 * sw); };
            const auto y = [&](const Vec3 &w) { return (float)clampd(sh * .5 * (1 - w.y / -w.z / tall), -8000, 5 * sh); };
            const std::uint32_t pale = (color & 0xffffff) | 0x48000000;
            for (int k : {1, 2}) out.push_back({x(q[0]), y(q[0]), x(q[k]), y(q[k]), pale, x(q[k + 1]), y(q[k + 1]), true});
        }
        for (int k = 0; k < 4; k++) line(c[k], c[(k + 1) % 4], color);
        const Vec3 tip = mid - n * (p.attract ? .02 : .4), end = mid - n * (p.attract ? .4 : .02);
        line(end, tip, color);
        line(tip, tip + (end - tip) * .4 + u * .1, color);
        line(tip, tip + (end - tip) * .4 - u * .1, color);
    }
    if (mShowZones) for (const Generator &g : mFields.generators) {
        const Vec3 mid{g.at.x + .5, g.at.y + .5, g.at.z + .5};
        if (g.dimension != mDimension || (mid - at).len2() > 160 * 160 || out.size() > 3000) continue;
        const std::uint32_t color = g.on ? 0xff62e0d0 : 0xff808080;
        for (int ring = 0; ring < 3; ring++) for (int k = 0; k < 32; k++) {
            const auto point = [&](int i) { const double t = i * M_PI / 16, a = std::cos(t) * g.radius, b = std::sin(t) * g.radius; return mid + (ring == 0 ? Vec3{a, 0, b} : ring == 1 ? Vec3{a, b, 0} : Vec3{0, a, b}); };
            line(point(k), point(k + 1), color);
        }
    }
    if (out.empty() && !mDrawn) return; // leave the button's short message alone
    mDrawn = !out.empty();
    onLines(out);
}

// ------------------------------------------------------------------ how somebody is drawn

std::optional<Runtime::Look> Runtime::look(Actor *a, double t) {
    if (!a || !mLocal || level(a) != mLevel || !own()) return std::nullopt; // server objects are never drawn
    if (a == mLocal) {
        if (!mMoving) return std::nullopt;
        const Quat q = me.frameAt(t);
        return Look{me.anchorAt(t) - q.turn({0, 1, 0}) * (me.wAt(t) * .5), q, me.h};
    }
    // mobs and things that fall sideways or up
    const long long id = uniqueId(a);
    const double n = now();
    const auto p = mPulls.find(id);
    const bool pulled = p != mPulls.end() && n - p->second.at < .3;
    auto turning = mTurned.find(id);
    if (!pulled && turning == mTurned.end()) return std::nullopt;
    if (turning == mTurned.end()) turning = mTurned.emplace(id, Turned{{}, n}).first;
    Turned &q = turning->second;
    q.q = Quat::slerp(q.q, pulled ? Quat::between({0, 1, 0}, -vec(p->second.dir)) : Quat{}, 1 - std::exp((q.at - n) * 9));
    q.at = n;
    if (!pulled && std::abs(q.q.w) > .9999) { mTurned.erase(turning); return std::nullopt; }
    const BoxF &bx = *box(a);
    const double w = bx.hi.x - bx.lo.x, h = bx.hi.y - bx.lo.y;
    const Vec3 feet = d(call<Vec3f>(InterpPlace, a, (float)t)) - Vec3{0, place(a)->pos.y - bx.lo.y, 0}, u = q.q.turn({0, 1, 0});
    return Look{feet + Vec3{0, h * .5, 0} - u * (.5 * (std::abs(u.y) * h + (std::abs(u.x) + std::abs(u.z)) * w)), q.q, h};
}

bool Runtime::inView(Actor *a) {
    std::lock_guard g(lock);
    if (a != mLocal && mTurned.empty() && mPulls.empty()) return false;
    const bool yes = look(a, mAlpha).has_value();
    if (yes && a == mLocal) mForced++;
    return yes;
}

bool Runtime::drawnTurned(Actor *a) {
    std::lock_guard g(lock);
    if (a == mLocal && own()) dress(a); // the last moment before his model is posed
    return look(a, mAlpha).has_value();
}

std::optional<std::array<float, 16>> Runtime::drawMatrix(Actor *a, const Vec3f &cam, const Vec3f &at) {
    std::lock_guard g(lock);
    const auto k = look(a, mAlpha);
    if (!k) return std::nullopt;
    const Vec3 from{at.x, at.y - (place(a)->pos.y - box(a)->lo.y), at.z}; // where the game puts his feet, seen from the camera
    Vec3 to = k->feet - d(cam);
    if (at.y > 2048) to.y += 4096; // LiveMirror marks a player that only its mirrors show
    const Vec3 x = k->frame.turn({1, 0, 0}), y = k->frame.turn({0, 1, 0}), z = k->frame.turn({0, 0, 1}), t = to - x * from.x - y * from.y - z * from.z;
    return std::array<float, 16>{(float)x.x, (float)x.y, (float)x.z, 0, (float)y.x, (float)y.y, (float)y.z, 0, (float)z.x, (float)z.y, (float)z.z, 0, (float)t.x, (float)t.y, (float)t.z, 1};
}

Vec3 Runtime::nameShift(Actor *a, double t) {
    std::lock_guard g(lock);
    const auto k = look(a, t);
    if (!k) return {};
    const BoxF &b = *box(a);
    const double off = place(a)->pos.y - b.lo.y;
    const Vec3 before = d(call<Vec3f>(InterpPlace, a, (float)t)) + Vec3{0, b.hi.y - b.lo.y + .7 - off, 0};
    return k->feet + k->frame.turn({0, 1, 0}) * (k->h + .7) - before;
}
} // namespace gravityapi::runtime
