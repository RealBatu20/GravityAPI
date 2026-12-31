// SPDX-License-Identifier: MIT
#include "Runtime.h"
#include <pl/memory/Hook.hpp>

namespace gravityapi::runtime {
namespace {
using U = std::uintptr_t;
void *gOld[kFns]{};
template <class F> F old(Fn f) { return reinterpret_cast<F>(gOld[f]); }
Runtime &rt() { return runtime(); }

void localTick(Actor *p) { old<void (*)(Actor *)>(LocalTick)(p); rt().clientTick(p); rt().deliver(); }
void serverTick(Actor *p) { old<void (*)(Actor *)>(ServerTick)(p); rt().serverTick(p); rt().deliver(); }
U inputTick(U a, U b, U c, U d) { const U r = old<U (*)(U, U, U, U)>(InputTick)(a, b, c, d); rt().inputRead(); return r; }
U postMove(U a, U b, U c, U d) { const U r = old<U (*)(U, U, U, U)>(PostMove)(a, b, c, d); rt().moved(); return r; }
U postMoveSingle(U a, U b, U c, U d) { const U r = old<U (*)(U, U, U, U)>(PostMoveSingle)(a, b, c, d); rt().moved(); return r; }

/// The server compares its own walk with the place the client sends. For the host the client is right.
U moveCheck(U a, U b, U c, char *check, U e, void *state, U g) {
    const auto go = old<U (*)(U, U, U, char *, U, void *, U)>(MoveCheck);
    if (!check || !rt().trusts(state)) return go(a, b, c, check, e, state, g);
    const float limit = field<float>(check, 0xc);
    field<float>(check, 0xc) = 1e12f;
    field<std::uint8_t>(check, 0x10) = 1;
    const U r = go(a, b, c, check, e, state, g);
    field<float>(check, 0xc) = limit;
    return r;
}

Vec3f viewVector(Actor *a, float alpha) {
    const Vec3f v = old<Vec3f (*)(Actor *, float)>(ViewVector)(a, alpha);
    const auto o = rt().viewOf(a, alpha);
    return o ? Vec3f{(float)o->x, (float)o->y, (float)o->z} : v;
}
Vec3f eyePlace(Actor *a, float alpha) {
    const Vec3f v = old<Vec3f (*)(Actor *, float)>(EyePlace)(a, alpha);
    const auto o = rt().eyeOf(a, alpha);
    return o ? Vec3f{(float)o->x, (float)o->y, (float)o->z} : v;
}

U frame(U self, void *screen, U c, U d) {
    if (screen) rt().frame(screen);
    return old<U (*)(U, void *, U, U)>(Frame)(self, screen, c, d);
}
U cameraSetup(char *renderer, U matrices) {
    const auto e = rt().cameraBefore(renderer);
    const U r = old<U (*)(char *, U)>(CameraSetup)(renderer, matrices);
    rt().cameraAfter(e);
    return r;
}
std::uint8_t batchTake(U batch, Actor *a, U renderer, std::uint8_t x) {
    if (a && rt().drawnTurned(a)) return 0;
    return old<std::uint8_t (*)(U, Actor *, U, std::uint8_t)>(BatchTake)(batch, a, renderer, x);
}
/// Asked for every actor before the picture: is the box the game knows on the screen? If not, its bones stay as they are.
void inView(U renderer, Actor *a, float distance, bool seen) {
    old<void (*)(U, Actor *, float, bool)>(InView)(renderer, a, distance, seen || (a && rt().inView(a)));
}
void actorRender(U self, void *ctx, Actor *a, const Vec3f *camera, const Vec3f *place, U turn, bool x) {
    const auto go = [&] { old<void (*)(U, void *, Actor *, const Vec3f *, const Vec3f *, U, bool)>(ActorRender)(self, ctx, a, camera, place, turn, x); };
    const auto m = a && ctx && camera && place ? rt().drawMatrix(a, *camera, *place) : std::nullopt;
    if (!m) return go();
    const PushedMatrix pushed(ctx, m->data());
    go();
}
TagList nameTag(U self, U font, U list, Actor *a, const std::string *text, Vec3f camera, float alpha, float r, float g, float b, float o) {
    TagList t = old<TagList (*)(U, U, U, Actor *, const std::string *, Vec3f, float, float, float, float, float)>(NameTag)(self, font, list, a, text, camera, alpha, r, g, b, o);
    if (a && t.begin && t.end > t.begin) {
        const Vec3 d = rt().nameShift(a, alpha);
        if (d.len2() > 1e-10) for (char *e = t.begin; e + 0x88 <= t.end; e += 0x88) {
            Vec3f &p = field<Vec3f>(e, 0x48);
            p = {p.x + (float)d.x, p.y + (float)d.y, p.z + (float)d.z};
        }
    }
    return t;
}

Pair hurtActor(Actor *a, void *source, U options, U x, float amount) {
    if (!rt().hurts(a, source)) return call<Pair>(NoHurt);
    return old<Pair (*)(Actor *, void *, U, U, float)>(Hurt)(a, source, options, x, amount);
}
std::uint32_t command(U self, void *ctx, bool x) {
    if (ctx) if (const auto r = rt().command(ctx)) return *r;
    return old<std::uint32_t (*)(U, void *, bool)>(Command)(self, ctx, x);
}

U useItem(U mode, void *stack, U c, U d) {
    const auto u = rt().useBefore(reinterpret_cast<void *>(mode), stack, nullptr, 0);
    const U r = old<U (*)(U, void *, U, U)>(UseItem)(mode, stack, c, d);
    if (u.player) rt().useAfter(u);
    return r;
}
U useItemOn(U mode, void *stack, const BlockPos *at, U face, U e, U f, U g, U h) {
    const auto u = rt().useBefore(reinterpret_cast<void *>(mode), stack, at, (int)(face & 0xff));
    const U r = old<U (*)(U, void *, const BlockPos *, U, U, U, U, U)>(UseItemOn)(mode, stack, at, face, e, f, g, h);
    if (u.player) rt().useAfter(u);
    return r;
}

template <class F> bool put(Fn f, F detour, bool needed, std::string &report) {
    const int r = pl::memory::hook(reinterpret_cast<void *>(gFn[f]), reinterpret_cast<void *>(detour), &gOld[f], pl::memory::HookPriority::Normal);
    const bool ok = r == 0 && gOld[f];
    report += std::string("hook ") + fnName(f) + (ok ? ": ok\n" : ": FAILED (" + std::to_string(r) + ")\n");
    return ok || !needed;
}
} // namespace

bool installHooks(std::string &report) {
    bool ok = true;
    // first what only looks, last what acts: a failure on the way leaves the game as it was
    ok &= put(InputTick, inputTick, true, report);
    ok &= put(PostMove, postMove, true, report);
    ok &= put(PostMoveSingle, postMoveSingle, false, report);
    ok &= put(MoveCheck, moveCheck, true, report);
    ok &= put(ViewVector, viewVector, false, report);
    ok &= put(EyePlace, eyePlace, false, report);
    ok &= put(Frame, frame, true, report);
    ok &= put(CameraSetup, cameraSetup, true, report);
    ok &= put(BatchTake, batchTake, false, report);
    ok &= put(InView, inView, false, report);
    ok &= put(ActorRender, actorRender, false, report);
    ok &= put(NameTag, nameTag, false, report);
    ok &= put(Hurt, hurtActor, true, report);
    ok &= put(Command, command, false, report);
    ok &= put(UseItem, useItem, false, report);
    ok &= put(UseItemOn, useItemOn, false, report);
    if (!ok) return false;
    return put(ServerTick, serverTick, true, report) && put(LocalTick, localTick, true, report);
}
} // namespace gravityapi::runtime
