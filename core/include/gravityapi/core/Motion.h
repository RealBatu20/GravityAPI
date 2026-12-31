// SPDX-License-Identifier: MIT
// How a player walks, jumps and falls under gravity in any of six directions, and how his view turns with it.
// Movement rules after Gravity Climb API 0.10.0 (CatStope, MIT), rewritten in C++.
#pragma once
#include "gravityapi/core/Settings.h"
#include "gravityapi/core/World.h"
#include <optional>

namespace gravityapi {

/// What the player is and wants this tick.
struct Body {
    double w = .6, h = 1.8, eye = 1.62; // hitbox and eye height of the present pose
    double yaw{}, pitch{};
    double left{}, forward{};           // -1..1, already slowed for sneaking and item use
    bool jump{}, sneak{}, sprint{};
    bool flying{}, gliding{}, passenger{}, spectator{}, sleeping{}, swimming{};
    double speed = .1;                  // movement attribute with sprinting and effects
    double gravity = .08, jumpPower = .42, flySpeed = .05, step = .5625;
    double motion = 1, flight = 1;      // factors for bodies of another size
    int levitation = -1;                // amplifier, -1 = none
    bool slowFalling{};
    double fallingScale = 1;            // factor for the height of falls
    int jumpBoost{};
};

class CalmView {
public:
    void reset() { *this = {}; }
    Vec3 update(const Vec3 &normal, const Vec3 &pos);
    [[nodiscard]] bool calm() const { return mCalm; }
    static Vec3 turn(const Settings &c, const Vec3 &from, const Vec3 &to);

private:
    std::optional<Vec3> mAverage;
    Vec3 mLastFace, mLastPos;
    double mSinceTurn{};
    int mTurns{}, mRest{};
    bool mCalm{};
};

/// Pose of a climbing player as others need it to draw him.
struct Pose {
    Quat frame;
    Dir axis = Dir::Up;
    Vec3 feet;          // middle of the sole
    double eyeOffset{}; // from the anchor along the frame's up
};

class Mover {
public:
    // mode, saved with the world
    bool enabled{};            // walk on every surface without gravity being turned; the runtime leaves it off
    Dir gravity = Dir::Down;   // acting
    double strength = 1;       // acting
    Dir ownGravity = Dir::Down;
    double ownStrength = 1;
    std::string zone;

    bool keepTwist{};          // upright again, but turned about the vertical: keep it in the frame, do not ask for a new yaw
    bool forced{};             // scales need this simulation even without climbing
    // where he is
    Vec3 feet, prevFeet, vel;
    Dir axis = Dir::Up;
    Quat frame, prevFrame;
    double eyeOffset = 1.32, prevEyeOffset = 1.32;
    double w = .6, h = 1.8, prevW = .6;
    bool attached{}, onGround{}, hitSide{}, hitEnd{};
    double fallDistance{};
    double yawShift{};         // degrees the game has to add to the player's yaw; read and cleared by the caller
    double walked{};           // way on surfaces
    double fullEye = 1.32;     // eye above the anchor with nothing in the way
    double hurt{};             // fall damage of this tick; read and cleared by the caller
    std::string info;          // why the last probe chose what it chose

    void setEnabled(bool on);
    void setGravity(Dir d, double k);  // his own; a zone keeps the upper hand
    void applyZone(const std::string &name, Dir d, double k);
    void leaveZone();
    std::optional<Dir> relative(const std::string &word, double yaw) const;

    /// True when the game's own movement has to stand still for this player.
    [[nodiscard]] bool needed() const;
    [[nodiscard]] bool custom() const { return gravity != Dir::Down; }
    [[nodiscard]] bool active() const { return enabled || custom() || forced || std::abs(strength - 1) > 1e-6; }
    [[nodiscard]] bool visual() const { return !frame.identity() || !prevFrame.identity() || axis != Dir::Up; }
    [[nodiscard]] Vec3 gravityUp() const { return vec(opposite(gravity)); }
    [[nodiscard]] Vec3 up() const { return frame.turn({0, 1, 0}); }
    [[nodiscard]] Vec3 anchor() const { return feet + vec(axis) * (w * .5); }
    [[nodiscard]] Box box() const { return orientedBox(feet, axis, w, h); }

    /// The game moved him: take over place and speed.
    void adopt(const Vec3 &place, const Vec3 &speed, bool ground);
    /// Put him upright somewhere else (teleport, death, another dimension).
    void reset(const Vec3 &place);
    /// One tick. `moves` = this simulation moves him (see needed()).
    void tick(World &world, const Settings &c, const Body &b, bool moves);

    [[nodiscard]] Vec3 anchorAt(double t) const;
    [[nodiscard]] double wAt(double t) const { return lerp(clampd(t, 0, 1), prevW, w); }
    [[nodiscard]] Quat frameAt(double t) const { return t >= 1 ? frame : Quat::slerp(prevFrame, frame, t); }
    [[nodiscard]] Vec3 eyeAt(double t) const;
    /// His head is where the hitbox has it: the view stands straight on the surface.
    [[nodiscard]] bool straight() const { return up().dot(vec(axis)) > .995; }
    [[nodiscard]] Vec3 view(double pitch, double yaw, double t = 1) const { return frameAt(t).turn(lookVector(pitch, yaw)); }

private:
    struct Candidate { double gap, dist; Vec3 n; Box box; Vec3 point; bool face; };
    World *wd{};
    const Settings *cf{};
    const Body *bd{};
    bool mMoves{};

    Vec3 surface{0, 1, 0};
    int jumpCooldown{}, jumpDelay{}, noPushOff{}, landTicks{}, jumpGrace{};
    std::optional<Vec3> locked, keepUp, peek, ruleUp;
    int lockTicks{};
    Vec3 jumpedFrom{0, 1, 0};
    bool steppingDown{};
    CalmView calm;
    // turning onto a wall after a jump
    Vec3 turnAxis, turnRest;
    double turnRadius{}, turnAngle{};
    int turnTicks{};
    double turnSpeed{};        // of the view, radians per tick: it starts softly
    std::string leftZone;
    int leftZoneTicks{};
    double upY() const { return up().y; }

    bool physics() const;
    bool inFluid() const;
    bool inLava() const;
    bool eyeInFluid() const;
    bool climbable() const;
    BlockPos supportPos(const Vec3 &n) const;
    std::optional<BlockPos> under(Dir a) const;
    Vec3 intent() const;
    bool hasInput() const { return bd->left * bd->left + bd->forward * bd->forward >= 1e-4; }
    std::optional<Vec3> probe();
    bool standsOn(const Box &cube, const Vec3 &face, double depth) const;
    bool onStairs(const Box &cube, const Vec3 &a, const Vec3 &n, double along, double down, double scale, bool moving, const Vec3 &want, bool was);
    std::optional<Vec3> peekOver(const Box &cube, const Candidate *rim, const Vec3 &face) const;
    bool canStepOver(const Vec3 &stand, double height, const Vec3 &want) const;
    Vec3 move(const Vec3 &v);
    void travel();
    void surfaceTravel();
    void airTravel(const Vec3 &input);
    void flyTravel();
    void glideTravel();
    void fluidTravel();
    void tryJump();
    bool localStep(const Vec3 &v, const Vec3 &n);
    Vec3 backOff(const Vec3 &v, const Vec3 &n) const;
    Vec3 inputVelocity(double speed, const Vec3 &up) const;
    Vec3 airControl(double speed, const Vec3 &up) const;
    double gravityValue(double along) const;
    bool bounce(const Vec3 &fall);
    void touch(const Vec3 &asked, const Vec3 &moved, bool bounced);
    void shiftSoftly(const Vec3 &to, Dir a);
    bool turnFeetTo(Dir a);
    void shift(const Vec3 &to, Dir a);
    bool boxFits(Dir a, bool grabbing) const;
    bool switchAroundCentre(Dir a);
    void settle();
    void rotateFrame(const Vec3 &target);
    void absorbTwist();
    void updateEye();
    Vec3 turnOffset(const Vec3 &up, double t) const;
    void land(double distance);
};
} // namespace gravityapi
