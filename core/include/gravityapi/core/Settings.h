// SPDX-License-Identifier: MIT
// Settings of the gravity simulation, with the defaults of the Java mods, plus the switches of the runtime mod.
#pragma once
#include <string>

namespace gravityapi {
struct Settings {
    // view
    double peekAmount = .4;
    double cameraTurnSpeed = .35, cameraTurnMin = 4, cameraTurnMax = 30, cameraClearance = .25;
    bool viewBobbing = true;
    // rules
    bool gravityForEveryone = true;   // guests may use /gravity
    bool guestsAreOperators = false;  // ... and other targets, zones and fields too
    double voidHeight = 3200, voidFall = 3200;
    bool voidAbove = true, voidSideways = true; // damage far above the world, after falling sideways for long
    bool resetGravityOnRespawn = false;
    double gravityMultiplier = 1;     // for everything everywhere
    int effectLinger = 5;             // ticks a plate or generator holds on at its border
    bool showPlates = true;
    bool hideChat = true;             // commands work without a line in the chat; questions and errors still answer
    bool enabled = true;
    // used by Mover only when Mover::enabled (walking on every surface) is on, which the runtime never does
    bool keepPoseAfterJump = true;
    double wallGrabDamage = .5;
    int wallGraceTicks = 10;
    double vineSpeed = .8, stickForce = .1, attachGap = .06, detachGap = .35, climbPush = .35;
    int jumpCooldown = 8, liquidGrabGrace = 15;
};
} // namespace gravityapi
