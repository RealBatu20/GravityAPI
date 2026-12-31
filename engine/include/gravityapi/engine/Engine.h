// SPDX-License-Identifier: MIT
// The game functions and data this mod uses (Minecraft 1.26.71.1 arm64). Names are ours; see docs/ENGINE.md.
#pragma once
#include "gravityapi/core/World.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

namespace gravityapi::engine {
struct Vec3f { float x, y, z; };          // comes back in s0-s2
struct Vec2f { float x, y; };
struct BoxF { Vec3f lo, hi; };
struct Pair { std::uint64_t a, b; };      // 16 bytes in x0, x1
/// Results that the engine writes through x8: a destructor makes the compiler use the same convention.
struct MatrixRef { void *stack{}; float *top{}; ~MatrixRef() {} };
struct Hidden64 { std::uint64_t v[8]{}; ~Hidden64() {} };
struct TagList { char *begin{}, *end{}, *cap{}; ~TagList() {} };   // the caller of the original frees it
struct alignas(16) TextPacket { unsigned char v[0x100]; TextPacket() { std::memset(v, 0, sizeof v); } ~TextPacket() {} };

using Actor = char;
using Any = void *;

enum Fn : int {
#define GA_FN(n, rva, sig) n,
#include "gravityapi/engine/Signatures.inc"
#undef GA_FN
    kFns
};
const char *fnName(int f);
/// Finds the game and checks build and signatures. False = nothing may be used; `why` tells.
bool bind(std::string &why);
extern std::uintptr_t gBase;
extern std::uintptr_t gFn[kFns];

template <class R, class... A> R call(Fn f, A... a) { return reinterpret_cast<R (*)(A...)>(gFn[f])(a...); }
template <class R, class... A> R slot(void *o, int offset, A... a) {
    return reinterpret_cast<R (*)(void *, A...)>(*reinterpret_cast<void **>(*static_cast<char **>(o) + offset))(o, a...);
}
template <class T> T &field(void *o, std::size_t offset) { return *reinterpret_cast<T *>(static_cast<char *>(o) + offset); }

// ------------------------------------------------------------------ actors
struct StateVector { Vec3f pos, prev, delta; };
struct Turn { float pitch, yaw, prevPitch, prevYaw; };
inline StateVector *place(Actor *a) { return field<StateVector *>(a, 0x230); }
inline BoxF *box(Actor *a) { return field<BoxF *>(a, 0x238); }
inline Turn *turn(Actor *a) { return field<Turn *>(a, 0x240); }
inline void *level(Actor *a) { return field<void *>(a, 0x1f0); }
inline bool alive(Actor *a) { return slot<bool>(a, 0x178); }
/// A component of the actor by its number (FNV-1a of the type's name), or null.
void *component(void *registry, std::uint32_t entity, std::uint32_t number, std::size_t size);
inline void *component(Actor *a, std::uint32_t number, std::size_t size) { return component(field<void *>(a, 0x10), field<std::uint32_t>(a, 0x18), number, size); }
constexpr std::uint32_t number(const char *s) { std::uint32_t h = 0x811c9dc5; while (*s) h = (h ^ (unsigned char)*s++) * 0x01000193u; return h; }
long long uniqueId(Actor *a);
std::string nameOf(Actor *a);             // name tag without colour codes, or the kind of entity
std::string kindOf(Actor *a);             // "minecraft:cow"
inline bool isPlayer(Actor *a) { return call<std::uint32_t>(ActorType, a) == 0x13f; }
inline int dimensionOf(Actor *a) { void *s = call<void *>(SourceOf, a); return s ? slot<int>(s, 0x98) : 0; }
std::string text(const char *hashed);     // HashedString

/// Entities whose box touches `area` (server or client source).
std::vector<Actor *> entities(void *source, const Box &area);

// ------------------------------------------------------------------ blocks
class Blocks final : public World {
public:
    void use(void *source) { if (source != mSource) mCells.clear(); mSource = source; }
    void forget() { mCells.clear(); }     // once a tick: blocks may have changed
    [[nodiscard]] void *source() const { return mSource; }
    std::string kind(const BlockPos &p);  // "minecraft:stone", always fresh
    void boxes(const Box &area, const std::function<void(const Box &)> &out) override;
    BlockTraits block(const BlockPos &p) override;

private:
    struct Cell { std::vector<Box> boxes; BlockTraits traits; bool traitsKnown{}; };
    struct Hash { std::size_t operator()(const BlockPos &p) const { return (std::size_t)p.x * 73856093u ^ (std::size_t)p.y * 19349663u ^ (std::size_t)p.z * 83492791u; } };
    Cell &cell(const BlockPos &p);
    void *mSource{};
    std::unordered_map<BlockPos, Cell, Hash> mCells;
};

// ------------------------------------------------------------------ items
struct Item { char *stack{}; int count{}; std::string kind, name; }; // name: from an anvil, or empty
Item itemOf(void *stack);
inline Item held(Actor *player, int hand) { return itemOf(call<void *>(HeldItem, player, hand)); }
/// Gives the thing in the main hand a name, for everybody to see. Server side.
bool nameHeld(Actor *player, const std::string &name);

// ------------------------------------------------------------------ server
void say(Actor *serverPlayer, const std::string &line);
void hurt(Actor *victim, int cause, float amount);
/// Size by the game itself, sent to every client. `wide`, `tall`: hitbox beside the model (1 = the same).
void resize(Actor *a, float scale, float wide = 1, float tall = 1);

// ------------------------------------------------------------------ drawing
inline float frameAlpha(void *screen) { return call<float>(FrameAlpha, screen); }
/// Multiplies the world matrix of a render context (column major) for the lifetime of the object.
class PushedMatrix {
public:
    PushedMatrix(void *context, const float m[16]);
    ~PushedMatrix();
    PushedMatrix(const PushedMatrix &) = delete;
    PushedMatrix &operator=(const PushedMatrix &) = delete;
private:
    MatrixRef mRef;
};
/// Camera component of the picture: quaternion +0x30, place +0x40, field of view +0x50, near +0x54.
char *camera(void *client);
} // namespace gravityapi::engine
