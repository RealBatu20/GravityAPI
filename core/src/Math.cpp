// SPDX-License-Identifier: MIT
#include "gravityapi/core/Math.h"

namespace gravityapi {
std::optional<Dir> parseDir(const std::string &s) {
    for (Dir d : kDirs) if (s == name(d)) return d;
    return std::nullopt;
}

Quat Quat::between(const Vec3 &a, const Vec3 &b) {
    const double d = clampd(a.dot(b), -1, 1);
    if (d > .999999) return {};
    if (d < -.999999) {
        Vec3 side = Vec3{1, 0, 0}.cross(a);
        if (side.len2() < 1e-6) side = Vec3{0, 0, 1}.cross(a);
        return axisAngle(side, 180 * kRad);
    }
    return axisAngle(a.cross(b), std::acos(d));
}

Quat Quat::slerp(const Quat &a, Quat b, double t) {
    double d = a.dot(b);
    if (d < 0) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; }
    double ka = 1 - t, kb = t;
    if (d < .9995) {
        const double o = std::acos(d), s = std::sin(o);
        ka = std::sin((1 - t) * o) / s;
        kb = std::sin(t * o) / s;
    }
    return Quat{a.x * ka + b.x * kb, a.y * ka + b.y * kb, a.z * ka + b.z * kb, a.w * ka + b.w * kb}.unit();
}

Box orientedBox(const Vec3 &f, Dir axis, double w, double h) {
    const double r = w * .5;
    Box b{{f.x - r, f.y - r, f.z - r}, {f.x + r, f.y + r, f.z + r}};
    const int a = axisOf(axis);
    at(b.lo, a) = at(f, a) - (positive(axis) ? 0 : h);
    at(b.hi, a) = at(f, a) + (positive(axis) ? h : 0);
    return b;
}
} // namespace gravityapi
