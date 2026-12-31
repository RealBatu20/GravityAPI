// SPDX-License-Identifier: MIT
// Legs, body and view bobbing of a player whom the game itself does not see walking. Same rules as Java's
// LivingEntity (walk animation, body turn) and Player (bob), measured in his own turned frame.
#pragma once
#include "gravityapi/core/Math.h"

namespace gravityapi {
struct Gait {
    double prevSpeed{}, speed{}, position{}; // walk animation
    double prevWalked{}, walked{};           // for the view bobbing
    double prevBob{}, bob{};
    double prevBody{}, body{};               // body yaw in degrees

    /// `step`: way of this tick in the player's own frame (y is up for him). `size`: legs of this height take longer steps.
    void tick(const Vec3 &step, double yaw, double size, bool grounded, bool flying) {
        const double flat = std::sqrt(step.x * step.x + step.z * step.z), far = (flying ? step.len() : flat) / std::max(size, .05);
        prevSpeed = speed;
        speed += (std::min(far * 4, 1.) - speed) * .4;
        if (speed < 1e-4) speed = 0;
        position += speed;
        prevWalked = walked;
        walked += std::min(far, 1.);
        prevBob = bob;
        bob += ((grounded ? std::min(.1, far) : 0) - bob) * .4;
        if (bob < 1e-4) bob = 0;

        prevBody = body;
        double want = body;
        if (flat * flat > .0025 * std::min(1., size * size)) {
            want = std::atan2(step.z, step.x) / kRad - 90;
            if (const double off = std::abs(wrapDeg(yaw - want)); off > 95) want -= 180; // walking backwards
        }
        body += wrapDeg(want - body) * .3;
        const double left = wrapDeg(yaw - body);
        if (std::abs(left) > 50) body += left - std::copysign(50, left);
        prevBody = body - wrapDeg(body - prevBody); // no turn the long way round
    }
};
} // namespace gravityapi
