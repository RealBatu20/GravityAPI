// SPDX-License-Identifier: MIT
#include "gravityapi/core/World.h"

namespace gravityapi {
namespace {
double slide(int a, const Box &b, const std::vector<Box> &all, double v) {
    if (std::abs(v) < 1e-7) return 0;
    const int p = (a + 1) % 3, q = (a + 2) % 3;
    constexpr double e = 1e-7;
    for (const Box &o : all) {
        if (at(b.hi, p) - e <= at(o.lo, p) || at(b.lo, p) + e >= at(o.hi, p) || at(b.hi, q) - e <= at(o.lo, q) || at(b.lo, q) + e >= at(o.hi, q)) continue;
        if (v > 0 && at(b.hi, a) - e <= at(o.lo, a)) v = std::min(v, at(o.lo, a) - at(b.hi, a));
        else if (v < 0 && at(b.lo, a) + e >= at(o.hi, a)) v = std::max(v, at(o.hi, a) - at(b.lo, a));
    }
    return std::abs(v) < 1e-7 ? 0 : v;
}
} // namespace

Vec3 World::collide(const Vec3 &v, const Box &box) {
    std::vector<Box> all;
    boxes(box.toward(v).grow(1e-4), [&](const Box &o) { all.push_back(o); });
    if (all.empty()) return v;
    Vec3 done;
    Box b = box;
    const int second = std::abs(v.x) < std::abs(v.z) ? 2 : 0;
    for (int a : {1, second, 2 - second}) {
        const double d = slide(a, b, all, at(v, a));
        at(done, a) = d;
        at(b.lo, a) += d;
        at(b.hi, a) += d;
    }
    return done;
}

double World::ray(const Vec3 &from, const Vec3 &dir, double reach) {
    const Vec3 to = from + dir * reach;
    const Box area{{std::min(from.x, to.x), std::min(from.y, to.y), std::min(from.z, to.z)},
                   {std::max(from.x, to.x), std::max(from.y, to.y), std::max(from.z, to.z)}};
    double best = reach;
    boxes(area.grow(1e-3), [&](const Box &o) {
        double t0 = 0, t1 = best;
        for (int a = 0; a < 3; a++) {
            const double d = at(dir, a), f = at(from, a);
            if (std::abs(d) < 1e-9) {
                if (f <= at(o.lo, a) || f >= at(o.hi, a)) return;
                continue;
            }
            double p = (at(o.lo, a) - f) / d, q = (at(o.hi, a) - f) / d;
            if (p > q) std::swap(p, q);
            t0 = std::max(t0, p);
            t1 = std::min(t1, q);
            if (t0 > t1) return;
        }
        best = std::min(best, t0);
    });
    return best;
}
} // namespace gravityapi
