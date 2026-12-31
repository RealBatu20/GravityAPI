// SPDX-License-Identifier: MIT
#include "gravityapi/core/Motion.h"

namespace gravityapi {
namespace {
bool isFace(const Vec3 &n) { return std::max({std::abs(n.x), std::abs(n.y), std::abs(n.z)}) > .9999; }
Vec3 nearestAxis(const Vec3 &n) {
    const double x = std::abs(n.x), y = std::abs(n.y), z = std::abs(n.z);
    if (y >= x && y >= z) return {0, n.y < 0 ? -1. : 1., 0};
    if (x >= z) return {n.x < 0 ? -1. : 1., 0, 0};
    return {0, 0, n.z < 0 ? -1. : 1.};
}
Vec3 across(const Vec3 &v, const Vec3 &up) { return v - up * v.dot(up); }
double angle(const Vec3 &a, const Vec3 &b) { return std::acos(clampd(a.dot(b), -1, 1)); }
double heightAlong(const Box &o, const Box &b, const Vec3 &a) {
    const Dir d = nearestDir(a);
    const int i = axisOf(d);
    return positive(d) ? at(o.hi, i) - at(b.lo, i) : at(b.hi, i) - at(o.lo, i);
}
Vec3 within(const Vec3 &normal, const Vec3 &want, double maxDeg) {
    const double limit = maxDeg * kRad;
    if (angle(normal, want) <= limit) return want;
    const Vec3 side = across(want, normal);
    return side.len2() < 1e-8 ? normal : normal * std::cos(limit) + side.unit() * std::sin(limit);
}
constexpr double kFloor = .6;
constexpr int kTurnTicks = 24;
} // namespace

// ------------------------------------------------------------------ calm view

Vec3 CalmView::update(const Vec3 &normal, const Vec3 &pos) {
    const double moved = mAverage ? (pos - mLastPos).len() : 0;
    if (!mAverage || moved > 2) {
        reset();
        mAverage = normal;
        mLastFace = normal;
        mLastPos = pos;
        return normal;
    }
    mLastPos = pos;
    mSinceTurn += moved;
    mRest = moved < .001 ? mRest + 1 : 0;
    mAverage = *mAverage + (normal - *mAverage) * (1 - std::exp(-moved / 1.5));
    if (normal.dot(mLastFace) < .5) {
        mTurns = mSinceTurn <= .75 ? mTurns + 1 : 1;
        mSinceTurn = 0;
        mLastFace = normal;
        mCalm |= mTurns >= 2;
    }
    if (mSinceTurn > .75 || mRest >= 15) {
        mCalm = false;
        mTurns = std::min(mTurns, 1);
    }
    if (mCalm && mAverage->len2() >= .05) return within(normal, mAverage->unit(), 65);
    if (!mCalm) mAverage = *mAverage + (normal - *mAverage) * .1;
    return normal;
}

Vec3 CalmView::turn(const Settings &c, const Vec3 &from, const Vec3 &to) {
    const double a = angle(from, to);
    if (a < 1e-4) return to;
    const double deg = a / kRad, step = std::min(c.cameraTurnMax, std::max(deg * c.cameraTurnSpeed, c.cameraTurnMin));
    return within(to, from, std::max(0., deg - step));
}

// ------------------------------------------------------------------ mode

void Mover::setEnabled(bool on) {
    if (enabled == on) return;
    enabled = on;
    keepUp.reset();
    locked.reset();
    attached = false;
    lockTicks = jumpCooldown = 0;
}

void Mover::setGravity(Dir d, double k) {
    ownGravity = d;
    ownStrength = clampd(k, 0, 20);
    if (!zone.empty()) return;
    if (gravity != d) {
        gravity = d;
        keepUp.reset();
        locked.reset();
        attached = false;
        lockTicks = jumpCooldown = 0;
        fallDistance = 0;
    }
    strength = ownStrength;
}

void Mover::applyZone(const std::string &n, Dir d, double k) {
    if (n != zone) { leftZone = zone; leftZoneTicks = 5; }
    zone = n;
    strength = clampd(k, 0, 20);
    if (gravity == d) return;
    gravity = d;
    keepUp.reset();
    locked.reset();
    attached = false;
    lockTicks = jumpCooldown = 0;
    fallDistance = 0;
}

void Mover::leaveZone() {
    if (zone.empty()) return;
    leftZone = zone;
    leftZoneTicks = 5;
    zone.clear();
    setGravity(ownGravity, ownStrength);
}

std::optional<Dir> Mover::relative(const std::string &word, double yaw) const {
    if (word == "flip") return opposite(gravity);
    Vec3 v;
    if (word == "left") v = localInput(1, 0, yaw);
    else if (word == "right") v = localInput(-1, 0, yaw);
    else if (word == "forward") v = localInput(0, 1, yaw);
    else if (word == "back") v = localInput(0, -1, yaw);
    else return std::nullopt;
    return nearestDir(frame.turn(v));
}

bool Mover::needed() const {
    if (custom() || forced || std::abs(strength - 1) > 1e-6 || keepUp || turnTicks > 0 || visual()) return true;
    return enabled && attached && (surface.y <= .999 || locked);
}

void Mover::adopt(const Vec3 &place, const Vec3 &speed, bool ground) {
    const double fall = -(place - feet).dot(gravityUp());
    if (ground || fall < 0 || fall > 8) fallDistance = 0;
    else fallDistance += fall;
    prevFeet = feet;
    feet = place;
    vel = speed;
    onGround = ground;
}

void Mover::reset(const Vec3 &place) {
    feet = prevFeet = place;
    vel = {};
    axis = Dir::Up;
    frame = prevFrame = {};
    surface = {0, 1, 0};
    attached = false;
    locked.reset();
    keepUp.reset();
    peek.reset();
    ruleUp.reset();
    calm.reset();
    lockTicks = jumpCooldown = turnTicks = landTicks = noPushOff = 0;
    turnSpeed = 0;
    fallDistance = 0;
    prevW = w;
}

// ------------------------------------------------------------------ helpers

bool Mover::physics() const {
    return active() && !bd->flying && !bd->gliding && !bd->passenger && !bd->spectator && !bd->sleeping;
}
bool Mover::inFluid() const {
    const Box b = box().grow(-.001 * w);
    const BlockPos lo = BlockPos::of(b.lo), hi = BlockPos::of(b.hi);
    for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) {
        const auto t = wd->block({x, y, z});
        if ((t.water || t.lava) && b.lo.y < y + .89) return true;
    }
    return false;
}
bool Mover::inLava() const { return wd->block(BlockPos::of(anchor())).lava; }
bool Mover::eyeInFluid() const {
    const auto t = wd->block(BlockPos::of(anchor() + up() * eyeOffset));
    return t.water || t.lava;
}
bool Mover::climbable() const { return !bd->flying && wd->block(BlockPos::of(axis == Dir::Up ? feet : anchor())).climbable; }

std::optional<BlockPos> Mover::under(Dir a) const {
    const double r = w * .5 - .001 * w, depth = .05 * w / .6;
    const Vec3 u = vec(a), sole = anchor() - u * (w * .5), deep = sole - u * depth;
    Box b{{std::min(sole.x, deep.x), std::min(sole.y, deep.y), std::min(sole.z, deep.z)}, {std::max(sole.x, deep.x), std::max(sole.y, deep.y), std::max(sole.z, deep.z)}};
    for (int i = 0; i < 3; i++) if (i != axisOf(a)) { at(b.lo, i) -= r; at(b.hi, i) += r; }
    std::optional<BlockPos> best;
    double most = 1e30;
    wd->boxes(b, [&](const Box &o) {
        if (!o.hits(b)) return;
        const Vec3 c = o.center();
        const BlockPos p = BlockPos::of(c);
        const double d = (Vec3{p.x + .5, p.y + .5, p.z + .5} - anchor()).len2();
        if (d < most) { most = d; best = p; }
    });
    return best;
}
BlockPos Mover::supportPos(const Vec3 &n) const {
    if (isFace(n)) if (const auto p = under(nearestDir(n))) return *p;
    return BlockPos::of(anchor() - n * (w * .5 + .25));
}

Vec3 Mover::intent() const { return frame.turn(localInput(bd->left, bd->forward, bd->yaw)).unit(); }

Vec3 Mover::move(const Vec3 &v) {
    const Vec3 m = wd->collide(v, box());
    feet += m;
    const bool x = std::abs(m.x - v.x) > 1e-7, y = std::abs(m.y - v.y) > 1e-7, z = std::abs(m.z - v.z) > 1e-7;
    hitSide = x || z;
    hitEnd = y;
    vel = {x ? 0 : v.x, y ? 0 : v.y, z ? 0 : v.z};
    return m;
}

void Mover::shift(const Vec3 &to, Dir a) {
    prevFeet += to - feet;
    feet = to;
    axis = a;
}

double Mover::gravityValue(double along) const {
    const double g = bd->gravity * strength;
    return along <= 0 && bd->slowFalling ? std::min(g, .01) : g;
}

// ------------------------------------------------------------------ travelling

Vec3 Mover::inputVelocity(double speed, const Vec3 &u) const {
    const double l2 = bd->left * bd->left + bd->forward * bd->forward;
    if (l2 < 1e-7) return {};
    const double k = speed / (l2 > 1 ? std::sqrt(l2) : 1);
    return across(frame.turn(localInput(bd->left * k, bd->forward * k, bd->yaw)), u);
}

Vec3 Mover::airControl(double speed, const Vec3 &u) const {
    const double l2 = bd->left * bd->left + bd->forward * bd->forward;
    if (l2 < 1e-7) return {};
    const double k = speed / (l2 > 1 ? std::sqrt(l2) : 1);
    const auto unit = [](const Vec3 &v) { return v.len2() < .01 ? Vec3{} : v.unit(); };
    Vec3 fwd = across(frame.turn(localInput(0, 1, bd->yaw)), u);
    if (fwd.len2() < .25) fwd = across(view(bd->pitch, bd->yaw), u);
    const Vec3 side = across(frame.turn(localInput(1, 0, bd->yaw)), u);
    return unit(fwd) * (bd->forward * k) + unit(side) * (bd->left * k);
}

void Mover::land(double distance) {
    if (distance <= 0) return;
    const Vec3 n = attached ? surface : gravityUp();
    const auto t = wd->block(supportPos(n));
    double many = 1;
    if (enabled && axis != opposite(gravity)) many = jumpGrace > 0 ? 0 : cf->wallGrabDamage;
    if (t.bounce > .9 && !bd->sneak) many = 0;
    else if (t.bounce > 0) many *= .5;
    const double d = distance * strength * bd->fallingScale;
    const double dmg = std::ceil((d - 3 - bd->jumpBoost) * many - 1e-6);
    if (dmg > 0 && !bd->slowFalling && bd->levitation < 0) hurt = std::max(hurt, dmg);
}

bool Mover::bounce(const Vec3 &fall) {
    const Vec3 u = gravityUp();
    const double into = fall.dot(u);
    if (into > -.2 || bd->sneak) return false;
    const auto p = under(opposite(gravity));
    if (!p) return false;
    const double k = wd->block(*p).bounce;
    if (k <= 0) return false;
    vel = across(vel, u) + u * (-into * k);
    jumpCooldown = std::max(jumpCooldown, 3);
    fallDistance = 0;
    return true;
}

void Mover::travel() {
    if (bd->spectator || bd->sleeping || bd->passenger) return;
    if (bd->flying) return flyTravel();
    if (bd->gliding) return glideTravel();
    const bool wet = inFluid();
    if (bd->jump && !wet && attached && jumpDelay == 0) tryJump();
    if (!bd->jump) jumpDelay = 0;
    if (attached) return surfaceTravel();
    if (wet) return fluidTravel();
    const double speed = (bd->sprint ? .026 : .02) * bd->motion;
    airTravel(keepUp ? airControl(speed, gravityUp()) : inputVelocity(speed, gravityUp()));
}

void Mover::tryJump() {
    const Vec3 n = surface;
    if (noPushOff > 0) return;
    const auto t = wd->block(supportPos(n));
    if (bd->jumpPower * t.jumpFactor <= 1e-5 || (t.jumpFactor < .6 && !(n.y > .999 && !custom()))) return;
    if (climbable() && n.y < .999) return;
    Vec3 v = across(vel, n) + n * (bd->jumpPower * t.jumpFactor);
    if (bd->sprint) v += frame.turn(localInput(0, 1, bd->yaw)) * (.2 * bd->motion);
    vel = v;
    // WallJump.start
    keepUp.reset();
    if (cf->keepPoseAfterJump && enabled && n.dot(gravityUp()) < kFloor) {
        keepUp = vec(axis);
        jumpedFrom = n;
        jumpGrace = cf->wallGraceTicks;
    }
    jumpCooldown = !custom() && n.y > .999 ? 2 : cf->jumpCooldown;
    jumpDelay = 10;
    attached = false;
    locked.reset();
}

bool Mover::localStep(const Vec3 &v, const Vec3 &n) {
    const Vec3 vt = across(v, n);
    if (vt.len2() < 1e-6 || bd->step <= 0) return false;
    const Box b = box();
    const Vec3 plain = wd->collide(vt, b);
    if ((plain - vt).len2() < 1e-7) return false;
    const Vec3 dir = vt.unit(), lift = wd->collide(n * bd->step, b);
    const Box lifted = b.move(lift);
    const Vec3 side = wd->collide(vt, lifted);
    const double drop = lift.len() + .02;
    const Vec3 down = wd->collide(n * -drop, lifted.move(side));
    const Vec3 total = lift + side + down;
    if (down.len() >= drop - 1e-4 || total.dot(dir) <= plain.dot(dir) + .001) return false;
    feet += total;
    return true;
}

Vec3 Mover::backOff(const Vec3 &v, const Vec3 &n) const {
    const double vn = v.dot(n);
    const Vec3 t = v - n * vn;
    if (t.len2() < 1e-10) return v;
    const Vec3 c = anchor();
    const Box cube{c - Vec3{1, 1, 1} * (w * .5), c + Vec3{1, 1, 1} * (w * .5)};
    const Vec3 down = n * (-.15 * (w / .6)), step = n * -bd->step;
    for (const Vec3 &o : {t, Vec3{0, t.y, t.z}, Vec3{t.x, 0, t.z}, Vec3{t.x, t.y, 0}, Vec3{t.x, 0, 0}, Vec3{0, t.y, 0}, Vec3{0, 0, t.z}}) {
        if (o.len2() < 1e-10) continue;
        if (!wd->free(cube.move(o).move(down)) || (isFace(n) && !wd->free(cube.move(o).grow(-1e-4).toward(step)))) return o + n * vn;
    }
    return n * vn;
}

void Mover::surfaceTravel() {
    const Vec3 n = surface;
    const auto t = wd->block(supportPos(n));
    double friction = isFace(n) ? t.friction : std::min(t.friction, .6);
    double speed = bd->speed * bd->motion * (.21600002 / (friction * friction * friction));
    const bool ladder = climbable() && !custom() && n.y > .999;
    if (wd->block(BlockPos::of(anchor())).vine && !ladder) speed *= cf->vineSpeed;
    Vec3 want;
    const double l2 = bd->left * bd->left + bd->forward * bd->forward;
    if (l2 >= 1e-7) {
        const double k = speed / (l2 > 1 ? std::sqrt(l2) : 1);
        want = frame.turn(localInput(bd->left * k, bd->forward * k, bd->yaw));
        const double len = want.len();
        const Vec3 flat = across(want, n);
        if (flat.len2() > 1e-10) want = flat.unit() * len;
    }
    double stick = cf->stickForce * (w / .6);
    if (!isFace(n) && want.len() > 1e-5) {
        // Around an edge only the part across it counts. The Java mod takes the whole step, and who walks almost
        // along a beam is then held on its edge for good, with a slanted view.
        Vec3 round = want;
        for (int i = 0; i < 3; i++) if (std::abs(at(n, i)) < 1e-4) at(round, i) = 0;
        stick = std::min(stick, round.len() * .6);
    }
    Vec3 carried = vel;
    if (const double away = carried.dot(n); away > 0) {
        const double was = carried.len();
        const Vec3 along = across(carried, n);
        carried = along.len2() > 1e-12 ? along.unit() * was : Vec3{};
    }
    Vec3 v = carried + want - n * stick;
    if (bd->sneak) v = backOff(v, n);
    vel = v;
    const Vec3 start = feet;
    if (isFace(n) && localStep(v, n)) {
        const Vec3 keep = across(v, n);
        move(n * std::min(v.dot(n), 0.));
        vel = keep + n * vel.dot(n);
    } else {
        move(v);
    }
    if (custom() && n.dot(gravityUp()) > .999 && bounce(v)) {
        attached = false;
        onGround = false;
        return;
    }
    if (ladder && hitSide && (bd->forward > 0 || bd->jump)) { // step onto a ladder from the floor
        vel.y = .2;
        jumpCooldown = 1;
        attached = false;
        return;
    }
    const Vec3 vt = across(vel, n);
    vel = vt * (friction * .91 * t.speedFactor) + n * clampd(vel.dot(n) * .98, -.6, 0);
    onGround = true;
    fallDistance = 0;
    walked += (feet - start).len() * .6;
}

void Mover::airTravel(const Vec3 &control) {
    const Vec3 u = gravityUp();
    const bool ladder = !custom() && climbable();
    Vec3 v = vel + control;
    if (ladder) {
        v.x = clampd(v.x, -.15, .15);
        v.z = clampd(v.z, -.15, .15);
        v.y = std::max(v.y, -.15);
        if (v.y < 0 && bd->sneak) v.y = 0;
        fallDistance = 0;
    }
    const Vec3 asked = v, moved = move(v);
    const bool landed = asked.dot(u) < -1e-5 && moved.dot(u) > asked.dot(u) + 1e-5;
    const bool bounced = landed && bounce(v);
    if (const double fall = -moved.dot(u); fall > 0 && !bounced && !ladder) fallDistance += fall;
    else if (fall < 0) fallDistance = 0;
    if (ladder && (hitSide || bd->jump)) vel.y = .2;
    double along = vel.dot(u);
    const Vec3 flat = vel - u * along;
    if (bd->levitation >= 0) along += (.05 * (bd->levitation + 1) - along) * .2;
    else along -= gravityValue(along);
    vel = flat * .91 + u * (along * .98);
    onGround = false;
    touch(asked, moved, bounced);
}

void Mover::flyTravel() {
    const Vec3 u = gravityUp();
    const double speed = bd->flySpeed * bd->flight * (bd->sprint ? 2 : 1);
    Vec3 v = vel;
    v += u * (((bd->jump ? 1 : 0) - (bd->sneak ? 1 : 0)) * bd->flySpeed * bd->flight * 3);
    const double before = v.dot(u);
    v += inputVelocity(speed, u);
    const Vec3 moved = move(v);
    vel = across(vel, u) * .91 + u * (before * .6);
    fallDistance = 0;
    onGround = v.dot(u) < -1e-5 && moved.dot(u) > v.dot(u) + 1e-5;
}

void Mover::glideTravel() {
    const Vec3 u = gravityUp(), look = view(bd->pitch, bd->yaw);
    Vec3 v = vel;
    if (v.dot(u) > -.5 && fallDistance > 1) fallDistance = 1;
    const double g = gravityValue(v.dot(u)), lookUp = look.dot(u);
    const Vec3 flat = across(look, u);
    const double pitch = std::asin(clampd(-lookUp, -1, 1)), d1 = flat.len(), d3 = across(v, u).len();
    const double d5 = std::cos(pitch) * std::cos(pitch) * std::min(1., look.len() / .4);
    v += u * (g * (-1 + d5 * .75));
    if (const double along = v.dot(u); along < 0 && d1 > 0) {
        const double d6 = along * -.1 * d5;
        v += flat * (d6 / d1) + u * d6;
    }
    if (pitch < 0 && d1 > 0) {
        const double d10 = d3 * -std::sin(pitch) * .04;
        v += flat * (-d10 / d1) + u * (d10 * 3.2);
    }
    if (d1 > 0) v += (flat * (d3 / d1) - across(v, u)) * .1;
    const double along = v.dot(u);
    v = across(v, u) * .99 + u * (along * .98);
    const Vec3 moved = move(v);
    if (const double fall = -moved.dot(u); fall > 0) fallDistance += fall;
    onGround = v.dot(u) < -1e-5 && moved.dot(u) > v.dot(u) + 1e-5;
}

void Mover::fluidTravel() {
    const Vec3 u = gravityUp();
    Vec3 v = vel;
    const bool falling = v.dot(u) <= 0;
    const double g = gravityValue(v.dot(u));
    if (bd->jump) v += u * .04;
    if (bd->sneak) v += u * -.04;
    if (bd->swimming) {
        const double lookUp = view(bd->pitch, bd->yaw).dot(u), k = lookUp < -.2 ? .085 : .06;
        const auto head = wd->block(BlockPos::of(feet + u * .9));
        if (lookUp <= 0 || bd->jump || head.water || head.lava) v += u * ((lookUp - v.dot(u)) * k);
    }
    const auto sink = [&](double along) {
        if (g == 0 || bd->sprint) return along;
        return falling && std::abs(along - .005) >= .003 && std::abs(along - g / 16) < .003 ? -.003 : along - g / 16;
    };
    const bool lava = inLava();
    v += inputVelocity(.02 * bd->motion, u);
    const Vec3 moved = move(v);
    double along = vel.dot(u);
    Vec3 flat = vel - u * along;
    if (lava) {
        flat = flat * .5;
        along *= .5;
        if (g != 0) along -= g / 4;
    } else {
        flat = flat * (bd->sprint ? .9 : .8);
        along = sink(along * .8);
    }
    const Vec3 a = across(v, u), m = across(moved, u);
    if (a.len2() > 1e-8 && m.len2() < a.len2() * .98 - 1e-8 && wd->free(box().move(flat + u * (along + .6 - moved.dot(u))))) along = .3;
    vel = flat + u * along;
    fallDistance = 0;
    onGround = v.dot(u) < -1e-5 && moved.dot(u) > v.dot(u) + 1e-5;
}

// ------------------------------------------------------------------ wall jump

void Mover::touch(const Vec3 &asked, const Vec3 &moved, bool bounced) {
    if (!keepUp || !(hitSide || hitEnd)) return;
    const Dir floor = opposite(gravity);
    std::optional<Dir> hit;
    double most = .01;
    for (Dir d : kDirs) {
        const Vec3 n = vec(d);
        const double into = -asked.dot(n), lost = into + moved.dot(n);
        if (into <= 0 || lost <= .01 || (jumpCooldown > 0 && n.dot(jumpedFrom) > .9)) continue;
        if (d == floor) { hit = d; break; }
        if (lost > most) { most = lost; hit = d; }
    }
    if (!hit) return;
    const bool turned = turnFeetTo(*hit);
    if (!turned && *hit != floor) return;
    keepUp.reset();
    if (bounced) return;
    jumpCooldown = 0;
    landTicks = 20;
    if (*hit == floor) onGround = true;
}

/// Feet somewhere else at once, but body and eye are seen turning about the middle of the body from where they were.
void Mover::shiftSoftly(const Vec3 &to, Dir a) {
    const Vec3 u = up(), shown = anchor() + turnOffset(u, 1);
    shift(to, a);
    turnAxis = vec(a);
    turnAngle = angle(u, turnAxis);
    turnRadius = std::max(h - w, 0.) * .5;
    turnRest = shown - anchor() - (turnAxis - u) * turnRadius;
    turnTicks = kTurnTicks;
}

bool Mover::turnFeetTo(Dir a) {
    const Vec3 n = vec(a), from = anchor();
    const Box body = box();
    const int i = axisOf(a);
    const double sole = (positive(a) ? at(body.lo, i) : -at(body.hi, i));
    const double far = std::max(h - w, 0.);
    for (double part : {0., .5, 1.}) {
        const Vec3 c = from + vec(axis) * (far * part), to = c + n * (sole - c.dot(n));
        const Box foot = orientedBox(to, a, w, w).grow(-1e-4 * w).move(n * (-.05 * w));
        if (wd->free(foot) || !wd->free(orientedBox(to, a, w, h).grow(-1e-6))) continue;
        shiftSoftly(to, a);
        return true;
    }
    return false;
}

Vec3 Mover::turnOffset(const Vec3 &u, double t) const {
    if (turnTicks <= 0 || turnAngle < .01) return {};
    const double left = turnTicks - t + 1, fade = clampd((left - 1) / 5, 0, 1), rest = clampd(angle(u, turnAxis) / turnAngle, 0, 1);
    return ((turnAxis - u) * turnRadius + turnRest * rest) * fade;
}

// ------------------------------------------------------------------ looking for a surface

bool Mover::standsOn(const Box &cube, const Vec3 &face, double depth) const { return !wd->free(cube.grow(-1e-4).move(face * -depth)); }

bool Mover::onStairs(const Box &cube, const Vec3 &a, const Vec3 &n, double along, double down, double scale, bool moving, const Vec3 &want, bool was) {
    if (!standsOn(cube, a, .02 * scale)) {
        if (wd->free(cube.grow(-1e-4).toward(a * -(was ? down * 2 : down)))) return false;
        steppingDown = true;
        info = "stepping down";
        return true;
    }
    if (along <= .05) return false;
    const Vec3 below = cube.center() - a * (cube.size().x * .5 + .01), deep = below - a * down;
    const Box probeBox{{std::min(below.x, deep.x), std::min(below.y, deep.y), std::min(below.z, deep.z)}, {std::max(below.x, deep.x), std::max(below.y, deep.y), std::max(below.z, deep.z)}};
    if (!wd->free(probeBox.grow(.001))) { info = "stairs: next step below"; return true; }
    const Vec3 out = n - a * along;
    if (moving && out.len2() > 1e-6 && want.dot(out.unit()) < -.1) { info = "stairs: edge behind"; return true; }
    return false;
}

std::optional<Vec3> Mover::peekOver(const Box &cube, const Candidate *rim, const Vec3 &face) const {
    if (!rim) return std::nullopt;
    const double along = rim->n.dot(face);
    if (along < .5) return std::nullopt;
    const Vec3 out = rim->n - face * along;
    if (out.len2() < 1e-6) return std::nullopt;
    const double half = cube.size().x * .5;
    const Vec3 beyond = cube.center() + out.unit() * half - face * half, deep = beyond - face * (bd->step + .05 * half);
    const Box low{{std::min(beyond.x, deep.x), std::min(beyond.y, deep.y), std::min(beyond.z, deep.z)}, {std::max(beyond.x, deep.x), std::max(beyond.y, deep.y), std::max(beyond.z, deep.z)}};
    if (!wd->free(low.grow(.02 * half))) return std::nullopt;
    return (face + out * (cf->peekAmount / along)).unit();
}

bool Mover::canStepOver(const Vec3 &stand, double height, const Vec3 &want) const {
    if (height > bd->step + .001) return false;
    const double up = std::max(height, 0.) + .02;
    const Vec3 lift = wd->collide(stand * up, box());
    if (lift.len() < up - 1e-4) return false;
    const Vec3 fwd = across(want, stand);
    if (fwd.len2() < 1e-6) return false;
    const Vec3 m = fwd.unit() * .2;
    return (wd->collide(m, box().move(lift)) - m).len2() < 1e-6;
}

std::optional<Vec3> Mover::probe() {
    info.clear();
    peek.reset();
    if (jumpCooldown > 0 && !keepUp) { info = "jump cooldown"; return std::nullopt; }
    const Vec3 c = anchor();
    if (attached && bd->sneak && climbable() && surface.y < .999 && (surface.y >= -.5 ? wd->block(BlockPos::of(c)).scaffolding : true)) {
        jumpCooldown = 4;
        info = "sneak in vines: climbing down";
        return std::nullopt;
    }
    const double half = w * .5, scale = w / .6;
    const Box cube{c - Vec3{half, half, half}, c + Vec3{half, half, half}}, inside = cube.grow(-.001);
    const double allowed = attached ? std::max(cf->detachGap * scale, bd->step + .05 * scale) : cf->attachGap * scale;
    std::vector<Candidate> all;
    wd->boxes(cube.grow(allowed + .05 * scale), [&](const Box &o) {
        if (o.hits(inside)) return;
        const Vec3 q{clampd(c.x, o.lo.x, o.hi.x), clampd(c.y, o.lo.y, o.hi.y), clampd(c.z, o.lo.z, o.hi.z)}, d = c - q;
        const double dist = d.len();
        if (dist < 1e-7) return;
        const Vec3 n = d * (1 / dist);
        all.push_back({dist - half * (std::abs(n.x) + std::abs(n.y) + std::abs(n.z)), dist, n, o, q, isFace(n)});
    });
    if (keepUp) {
        std::erase_if(all, [&](const Candidate &k) {
            const double away = vel.dot(k.n);
            return !(jumpCooldown <= 0 ? away < .001 : k.n.dot(jumpedFrom) < .5 && away < -.02);
        });
        if (all.empty()) { info = "wall jump: keeping the pose"; return std::nullopt; }
    }
    const Vec3 floorUp = gravityUp();
    if (bd->levitation >= 0) {
        std::erase_if(all, [&](const Candidate &k) { return k.n.dot(floorUp) > -.7071; });
        if (attached && surface.dot(floorUp) > -.7071) {
            vel += surface * .08 + floorUp * .05;
            jumpCooldown = 3;
            info = "levitation: let go";
            return std::nullopt;
        }
    }
    if (!enabled) {
        const Candidate *rim = nullptr;
        std::optional<Candidate> kept;
        for (const auto &k : all) if (!k.face && k.n.dot(floorUp) > .5 && (!rim || k.dist < rim->dist)) rim = &k;
        if (rim) kept = *rim;
        std::erase_if(all, [&](const Candidate &k) { return !k.face || k.n.dot(floorUp) < .99; });
        if (all.empty() && !inFluid() && bd->levitation < 0 && vec(axis).dot(floorUp) > .999 && standsOn(cube, floorUp, attached ? .15 * scale : cf->attachGap * scale)) {
            locked.reset();
            lockTicks = 0;
            if (bd->sneak) peek = peekOver(cube, kept ? &*kept : nullptr, floorUp);
            info = "on the rim of the floor";
            return floorUp;
        }
    }
    if (all.empty()) { info = "no surface nearby"; return std::nullopt; }
    double minGap = 1e30, minDist = 1e30;
    for (const auto &k : all) { minGap = std::min(minGap, k.gap); minDist = std::min(minDist, k.dist); }
    if (minGap > allowed) { info = "too far"; return std::nullopt; }

    const Vec3 u = ruleUp ? *ruleUp : up();
    const Candidate *chosen = nullptr;
    double bestDot = -2;
    for (const auto &k : all) if (k.dist <= minDist + .002 * scale) if (const double d = k.n.dot(u); d > bestDot) { bestDot = d; chosen = &k; }
    Vec3 normal = chosen->n;
    info = "closest surface";
    if (bd->sneak && attached) {
        const Vec3 face = nearestAxis(surface);
        for (const auto &k : all) if (k.gap < cf->attachGap * scale * 2 && k.face && k.n.dot(face) > .999) { normal = face; info = "sneak: keep face"; break; }
        if (!chosen->face && standsOn(cube, face, .15 * scale)) {
            normal = face;
            info = "sneak: held at the edge";
            peek = peekOver(cube, chosen, face);
        }
    }
    const double level = std::max({std::abs(u.x), std::abs(u.y), std::abs(u.z)});
    const std::optional<Vec3> stand = level > .99 ? std::optional(nearestAxis(u)) : std::nullopt;
    const double along = stand ? normal.dot(*stand) : 0;
    if (!bd->sneak && stand && along > .05 && along < .99999 && !locked) {
        if (Vec3 out = normal - *stand * along; out.len2() > 1e-6) {
            out = out.unit();
            const Vec3 top = c + out * (half + .05) - *stand * (half + .01), bottom = top - *stand * (bd->step + .05);
            const Box below{{std::min(top.x, bottom.x), std::min(top.y, bottom.y), std::min(top.z, bottom.z)}, {std::max(top.x, bottom.x), std::max(top.y, bottom.y), std::max(top.z, bottom.z)}};
            if (!wd->free(below.grow(.05))) {
                lockTicks = 0;
                info = "low ledge: step down";
                return *stand;
            }
        }
    }
    const bool moving = hasInput();
    const Vec3 want = moving ? intent() : Vec3{};
    const bool was = steppingDown;
    steppingDown = false;
    if (attached && stand && !locked && !inFluid() && along > -.05 && along < .99999 && (along > .05 || !moving || -want.dot(normal) <= cf->climbPush) &&
        onStairs(cube, *stand, normal, along, bd->step + .05 * scale, scale, moving, want, was)) {
        peek.reset();
        return *stand;
    }
    if (moving) {
        std::optional<Vec3> wall;
        double best = cf->climbPush;
        for (const auto &k : all) {
            if (!k.face || k.gap >= cf->attachGap * scale || k.n.dot(u) >= .7) continue;
            const double push = -want.dot(k.n);
            if (push <= best) continue;
            if (stand && canStepOver(*stand, heightAlong(k.box, cube, *stand), want)) continue;
            best = push;
            wall = k.n;
        }
        if (wall) { locked = wall; lockTicks = 12; }
    }
    if (locked) {
        const bool there = std::any_of(all.begin(), all.end(), [&](const Candidate &k) { return k.gap < .1 * scale && k.face && k.n.dot(*locked) > .999; });
        if (there && lockTicks > 0 && up().dot(*locked) < .9986) {
            normal = *locked;
            info = "inner corner: climbing onto wall";
            lockTicks--;
        } else {
            locked.reset();
            lockTicks = 0;
        }
    }
    if (inFluid()) {
        const bool under = eyeInFluid();
        if (!attached) {
            if (under || !locked || std::abs(locked->y) > .5) { info = "in liquid: swim (push into a wall to grab it)"; return std::nullopt; }
            normal = *locked;
            noPushOff = cf->liquidGrabGrace;
        } else if (under || (normal.y > .99 && !locked)) {
            locked.reset();
            lockTicks = 0;
            info = "back in the liquid: let go";
            return std::nullopt;
        }
    }
    return normal;
}

// ------------------------------------------------------------------ after moving

bool Mover::boxFits(Dir a, bool grabbing) const {
    (void)grabbing;
    return wd->free(orientedBox(anchor() - vec(a) * (w * .5), a, w, h).grow(-1e-7));
}

bool Mover::switchAroundCentre(Dir a) {
    const Vec3 to = box().center() - vec(a) * (h * .5);
    if (!wd->free(orientedBox(to, a, w, h).grow(-1e-7))) return false;
    shiftSoftly(to, a);
    return true;
}

void Mover::settle() {
    if (jumpCooldown > 0) jumpCooldown--;
    if (jumpDelay > 0) jumpDelay--;
    if (jumpGrace > 0) jumpGrace--;
    if (noPushOff > 0) noPushOff--;
    if (leftZoneTicks > 0) leftZoneTicks--;
    const bool phys = physics();
    const bool drifting = custom() && (bd->flying || bd->gliding) && !bd->passenger && !bd->spectator && !bd->sleeping;
    if (keepUp && (!phys || !enabled || inFluid() || climbable())) keepUp.reset();
    landTicks = keepUp ? 20 : std::max(landTicks - 1, 0);
    Vec3 target = keepUp ? *keepUp : (!phys && !drifting ? Vec3{0, 1, 0} : gravityUp());
    bool holds = false;
    if (phys) {
        if (const auto n = probe()) {
            holds = true;
            keepUp.reset();
            target = *n;
        }
    } else {
        locked.reset();
        lockTicks = 0;
    }
    Dir wanted = active() ? nearestDir(target) : Dir::Up;
    if (wanted != axis && holds && enabled && target.dot(vec(wanted)) - target.dot(vec(axis)) < .1) wanted = axis;
    if (wanted != axis) {
        if (boxFits(wanted, holds)) shift(anchor() - vec(wanted) * (w * .5), wanted);
        else if (landTicks > 0 && (holds || hitEnd) && turnFeetTo(wanted)) info += " | stood up beside the obstacle";
        else if (!holds && switchAroundCentre(wanted)) info += " | hitbox turned around its centre";
        else if (holds) {
            target = vec(axis);
            locked.reset();
            lockTicks = 0;
            info += " | no room to turn the hitbox";
        }
    }
    const bool was = attached;
    attached = holds;
    surface = target;
    if (holds && !was && (mMoves || target.y < .999)) land(fallDistance); // the game itself counts falls onto a floor
    if (mMoves && !holds && onGround && fallDistance > 0) land(fallDistance);
    if (holds || onGround) fallDistance = 0;
    Vec3 viewUp = target;
    if (holds && !peek) viewUp = calm.update(target, anchor());
    else calm.reset();
    ruleUp = calm.calm() ? std::optional(CalmView::turn(*cf, ruleUp ? *ruleUp : up(), target)) : std::nullopt;
    rotateFrame(holds && peek ? *peek : viewUp);
    if (!keepTwist) absorbTwist();
    updateEye();
}

void Mover::rotateFrame(const Vec3 &target) {
    const Vec3 u = up(), t = target.unit();
    const double a = angle(u, t);
    if (a < 1e-4) { turnSpeed = 0; return; }
    // the Java mod starts at full speed; here a turn takes three ticks to get going, so the picture does not jerk
    const double full = std::min(cf->cameraTurnMax * kRad, std::max(a * cf->cameraTurnSpeed, cf->cameraTurnMin * kRad));
    turnSpeed = std::min(full, turnSpeed + std::max(full / 3, cf->cameraTurnMin * kRad));
    const double step = std::min(a, turnSpeed);
    Vec3 ax;
    if (a > 3.054326) {
        ax = across(frame.turn(localInput(0, 1, bd->yaw)), t);
        if (ax.len2() < 1e-8) ax = frame.turn({1, 0, 0});
    } else {
        ax = u.cross(t);
    }
    frame = (Quat::axisAngle(ax, step) * frame).unit();
}

void Mover::absorbTwist() {
    if (frame.identity() || upY() < .99999) return;
    const double psi = 2 * std::atan2(frame.y, frame.w), deg = wrapDeg(psi / kRad);
    if (std::abs(deg) > 1e-4) {
        yawShift -= deg;
        prevFrame = (prevFrame * Quat::axisAngle({0, 1, 0}, -psi)).unit();
    }
    frame = {};
    if (prevFrame.identity()) prevFrame = {};
}

void Mover::updateEye() {
    const double half = w * .5, full = std::max(-half + .01 * half, bd->eye - half);
    fullEye = full;
    double target = full;
    if (active()) {
        const Vec3 u = up(), c = anchor() + turnOffset(u, 1);
        const double room = cf->cameraClearance * std::min(1., w / .6), reach = full + room;
        if (full > 0) {
            const double free = wd->ray(c, u, reach);
            target = clampd(free - room, std::min(full, -w * .49), full);
            // Standing straight, the hitbox itself proves that the head has room. Never let a single ray put the eye at his feet.
            if (straight() && wd->free(box().grow(-1e-3))) target = std::max(target, full - .1 * std::min(1., w / .6));
        }
    }
    eyeOffset += (target - eyeOffset) * (target < eyeOffset ? .6 : .3);
}

Vec3 Mover::anchorAt(double t) const {
    const Vec3 u = frameAt(t).turn({0, 1, 0});
    return prevFeet + (feet - prevFeet) * t + vec(axis) * (wAt(t) * .5) + turnOffset(u, t);
}

Vec3 Mover::eyeAt(double t) const {
    const Vec3 u = frameAt(t).turn({0, 1, 0});
    const double drop = wAt(t) * .5 * (std::abs(u.x) + std::abs(u.y) + std::abs(u.z) - 1);
    return anchorAt(t) + u * (lerp(t, prevEyeOffset, eyeOffset) - drop);
}

void Mover::tick(World &world, const Settings &c, const Body &b, bool moves) {
    wd = &world;
    cf = &c;
    bd = &b;
    mMoves = moves;
    prevEyeOffset = eyeOffset;
    prevW = w;
    if (std::abs(b.w - w) > 1e-9 || std::abs(b.h - h) > 1e-9) { // grow away from the surface he stands on
        if (std::abs(b.w - w) > 1e-9) { // another size, not another pose: the eye goes along at once
            const double full = b.eye - b.w * .5;
            eyeOffset = fullEye > .01 ? eyeOffset * full / fullEye : full;
        }
        const double dw = (b.w - w) * .5;
        w = b.w;
        h = b.h;
        if (dw > 0 && moves && !wd->free(box().grow(-1e-6))) // push out of walls that are now too near
            for (Dir d : kDirs) if (const Vec3 to = feet + vec(d) * dw; axisOf(d) != axisOf(axis) && wd->free(orientedBox(to, axis, w, h).grow(-1e-6))) { feet = to; break; }
    }
    prevFrame = frame;
    if (turnTicks > 0) turnTicks--;
    const Vec3 start = feet;
    if (moves) {
        prevFeet = feet;
        travel();
    }
    settle();
    if (!feet.finite() || !vel.finite()) { feet = start.finite() ? start : Vec3{}; vel = {}; }
}
} // namespace gravityapi
