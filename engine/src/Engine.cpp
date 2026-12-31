// SPDX-License-Identifier: MIT
#include "gravityapi/engine/Engine.h"
#include <elf.h>
#include <link.h>

namespace gravityapi::engine {
std::uintptr_t gBase, gFn[kFns];
namespace {
struct Target { const char *name; std::uintptr_t rva; const char *sig; };
constexpr Target kTargets[] = {
#define GA_FN(n, rva, sig) {#n, rva, sig},
#include "gravityapi/engine/Signatures.inc"
#undef GA_FN
};
constexpr unsigned char kBuild[20] = {0xfe, 0x42, 0xaf, 0x05, 0x77, 0x97, 0x17, 0x40, 0xc9, 0x2f, 0xf1, 0x8c, 0xd3, 0x29, 0x78, 0xef, 0x42, 0x87, 0xd8, 0x24};

struct Found { std::uintptr_t base{}; bool build{}; };
int look(dl_phdr_info *i, size_t, void *out) {
    const char *n = i->dlpi_name ? i->dlpi_name : "";
    const char *file = std::strrchr(n, '/');
    if (std::strcmp(file ? file + 1 : n, "libminecraftpe.so") != 0) return 0;
    auto &f = *static_cast<Found *>(out);
    f.base = i->dlpi_addr;
    for (int k = 0; k < i->dlpi_phnum; k++) {
        const auto &p = i->dlpi_phdr[k];
        if (p.p_type != PT_NOTE) continue;
        const char *at = reinterpret_cast<const char *>(i->dlpi_addr + p.p_vaddr), *end = at + p.p_memsz;
        while (at + sizeof(ElfW(Nhdr)) <= end) {
            const auto *h = reinterpret_cast<const ElfW(Nhdr) *>(at);
            const char *name = at + sizeof *h, *desc = name + ((h->n_namesz + 3) & ~3u);
            if (h->n_type == NT_GNU_BUILD_ID && h->n_descsz == sizeof kBuild && std::memcmp(name, "GNU", 4) == 0) f.build = std::memcmp(desc, kBuild, sizeof kBuild) == 0;
            at = desc + ((h->n_descsz + 3) & ~3u);
        }
    }
    return 1;
}
/// Compares a loose pattern. The first instructions may already be another mod's hook, so they don't count.
bool matches(std::uintptr_t at, const char *sig) {
    const auto *p = reinterpret_cast<const unsigned char *>(at);
    for (size_t i = 0; *sig; i++) {
        while (*sig == ' ') sig++;
        if (*sig == '?') { sig++; continue; }
        const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'A' + 10; };
        const int v = digit(sig[0]) << 4 | digit(sig[1]);
        sig += 2;
        if (i >= 20 && p[i] != v) return false;
    }
    return true;
}
} // namespace

const char *fnName(int f) { return kTargets[f].name; }

bool bind(std::string &why) {
    Found f;
    dl_iterate_phdr(look, &f);
    if (!f.base) { why = "libminecraftpe.so is not loaded"; return false; }
    if (!f.build) { why = "this is not Minecraft 1.26.71.1 (arm64); the mod stays off"; return false; }
    gBase = f.base;
    for (int i = 0; i < kFns; i++) {
        gFn[i] = f.base + kTargets[i].rva;
        if (!matches(gFn[i], kTargets[i].sig)) { why = std::string("signature of ") + kTargets[i].name + " does not match"; return false; }
    }
    return true;
}

void *component(void *registry, std::uint32_t entity, std::uint32_t number, std::size_t size) {
    // entt: dense map of pools at +0x38 (buckets) and +0x50 (nodes of 32 bytes: next, number, pool)
    char *r = static_cast<char *>(registry);
    if (!r) return nullptr;
    auto *buckets = field<std::uint64_t *>(r, 0x38), *bucketsEnd = field<std::uint64_t *>(r, 0x40);
    char *nodes = field<char *>(r, 0x50), *nodesEnd = field<char *>(r, 0x58);
    if (!buckets || buckets == bucketsEnd) return nullptr;
    std::uint64_t i = buckets[number & (std::uint32_t)(bucketsEnd - buckets - 1)];
    char *pool = nullptr;
    while (i != ~0ull) {
        char *n = nodes + i * 32;
        if (n >= nodesEnd) return nullptr;
        if (field<std::uint32_t>(n, 8) == number) { pool = field<char *>(n, 0x10); break; }
        i = field<std::uint64_t>(n, 0);
    }
    if (!pool) return nullptr;
    auto **pages = field<std::uint32_t **>(pool, 8), **pagesEnd = field<std::uint32_t **>(pool, 0x10);
    const std::size_t page = entity >> 11 & 0x7f;
    if (page >= (std::size_t)(pagesEnd - pages) || !pages[page]) return nullptr;
    const std::uint32_t at = pages[page][entity & 0x7ff];
    if ((at ^ (entity & 0xfffc0000u)) > 0x3fffe) return nullptr;
    if (size == 0) return pool; // a flag: it is there
    char **data = field<char **>(pool, 0x50);
    const std::uint32_t k = at & 0x3ffff;
    return data && data[k >> 7] ? data[k >> 7] + (k & 0x7f) * size : nullptr;
}

long long uniqueId(Actor *a) {
    const auto *p = static_cast<long long *>(component(a, 0x18f957af, 8));
    return p ? *p : 0;
}

std::string text(const char *h) {
    if (field<std::uint32_t>(const_cast<char *>(h), 0x20) == 1) return {field<const char *>(const_cast<char *>(h), 8), field<std::size_t>(const_cast<char *>(h), 0x10)};
    return *reinterpret_cast<const std::string *>(h + 8);
}
std::string kindOf(Actor *a) {
    const char *i = call<const char *>(ActorInfo, a);
    return i ? text(i + 0x60) : "";
}
std::string nameOf(Actor *a) {
    std::string out;
    if (const auto *s = call<const std::string *>(NameText, a + 0x140, 4)) {
        for (size_t i = 0; i < s->size(); i++) {
            if ((unsigned char)(*s)[i] == 0xc2 && i + 2 < s->size() && (unsigned char)(*s)[i + 1] == 0xa7) { i += 2; continue; }
            if ((*s)[i] == '\n') break;
            out += (*s)[i];
        }
    }
    if (out.empty()) { out = kindOf(a); if (const auto c = out.find(':'); c != std::string::npos) out.erase(0, c + 1); }
    return out;
}

std::vector<Actor *> entities(void *source, const Box &b) {
    if (!source) return {};
    const BoxF area{{(float)b.lo.x, (float)b.lo.y, (float)b.lo.z}, {(float)b.hi.x, (float)b.hi.y, (float)b.hi.z}};
    const Pair p = slot<Pair>(source, 0xf0, (void *)nullptr, &area, false, false);
    auto **at = reinterpret_cast<Actor **>(p.a);
    if (!at || p.b > 100000) return {};
    return {at, at + p.b};
}

// ------------------------------------------------------------------ blocks

namespace {
bool has(const std::string &s, const char *w) { return s.find(w) != std::string::npos; }
void traitsOf(const std::string &n, BlockTraits &t) {
    if (has(n, "water")) t.water = n == "minecraft:water" || n == "minecraft:flowing_water";
    if (has(n, "lava")) t.lava = n == "minecraft:lava" || n == "minecraft:flowing_lava";
    if (has(n, "vine") || n == "minecraft:ladder" || n == "minecraft:scaffolding") t.climbable = true;
    t.vine = n == "minecraft:vine";
    t.scaffolding = n == "minecraft:scaffolding";
    if (n == "minecraft:slime") t.bounce = 1;
    else if (n == "minecraft:bed") t.bounce = .75;
    if (n == "minecraft:soul_sand") t.speedFactor = .4;
    if (n == "minecraft:honey_block") { t.speedFactor = .4; t.jumpFactor = .5; }
}
struct GameVector { BoxF *begin{}, *end{}, *cap{}; }; // grown by the game with the game's allocator; kept for ever
} // namespace

Blocks::Cell &Blocks::cell(const BlockPos &p) {
    if (const auto it = mCells.find(p); it != mCells.end()) return it->second;
    Cell &c = mCells[p];
    if (!mSource) return c;
    static thread_local GameVector found;
    found.end = found.begin;
    const BlockPos at = p;
    char *b = slot<char *>(mSource, 0x10, &at);
    if (!b) return c;
    call<bool>(Collision, b, mSource, &at, (const BoxF *)nullptr, &found, (void *)nullptr);
    for (auto *i = found.begin; i != found.end; i++) c.boxes.push_back({{i->lo.x, i->lo.y, i->lo.z}, {i->hi.x, i->hi.y, i->hi.z}});
    return c;
}

void Blocks::boxes(const Box &a, const std::function<void(const Box &)> &out) {
    const BlockPos lo = BlockPos::of(a.lo), hi = BlockPos::of(a.hi);
    if ((long)(hi.x - lo.x) * (hi.y - lo.y + 1) * (hi.z - lo.z) > 200000) return;
    for (int y = lo.y - 1; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++) for (int z = lo.z; z <= hi.z; z++) // y - 1: fences are higher than their block
        for (const Box &b : cell({x, y, z}).boxes) if (b.lo.x <= a.hi.x && b.hi.x >= a.lo.x && b.lo.y <= a.hi.y && b.hi.y >= a.lo.y && b.lo.z <= a.hi.z && b.hi.z >= a.lo.z) out(b);
}

BlockTraits Blocks::block(const BlockPos &p) {
    Cell &c = cell(p);
    if (c.traitsKnown || !mSource) return c.traits;
    c.traitsKnown = true;
    c.traits.solid = !c.boxes.empty();
    const BlockPos at = p;
    if (char *b = slot<char *>(mSource, 0x10, &at)) {
        if (const float f = field<float>(b, 0xb0); f > .05f && f < 2) c.traits.friction = f;
        traitsOf(text(field<char *>(b, 0x68) + 0xd0), c.traits);
    }
    if (char *b = slot<char *>(mSource, 0x28, &at)) { // water inside a block
        BlockTraits w;
        traitsOf(text(field<char *>(b, 0x68) + 0xd0), w);
        c.traits.water |= w.water;
    }
    return c.traits;
}

std::string Blocks::kind(const BlockPos &p) {
    if (!mSource) return {};
    const BlockPos at = p;
    char *b = slot<char *>(mSource, 0x10, &at);
    return b ? text(field<char *>(b, 0x68) + 0xd0) : "";
}

// ------------------------------------------------------------------ items

Item itemOf(void *stack) {
    Item i;
    if (!stack) return i;
    void *item = field<void *>(stack, 8); // weak pointer to the kind of thing
    if (!item || !*static_cast<char **>(item)) return i;
    i.count = field<std::uint8_t>(stack, 0x22);
    if (i.count == 0) return i;
    i.stack = static_cast<char *>(stack);
    i.kind = text(*static_cast<char **>(item) + 0xf0);
    if (void *data = field<void *>(stack, 0x10))
        if (void *display = call<void *>(TagFind, data, "display", (std::size_t)7)) i.name = *call<const std::string *>(TagText, display, "Name", (std::size_t)4);
    return i;
}

bool nameHeld(Actor *player, const std::string &name) {
    const Item i = held(player, 0);
    if (!i.stack) return false;
    struct { std::string text; char hidden[0x20]{}; } words{name}; // the second half is an optional text for filtered chat
    alignas(16) char copy[0xa0]{};
    call<void>(ItemCopy, (void *)copy, (void *)i.stack);
    call<void>(ItemName, (void *)copy, &words);
    slot<void>(player, 0x278, (void *)copy); // the player's own "put this in the hand": also tells the clients
    call<void>(ItemEnd, (void *)copy);
    return true;
}

// ------------------------------------------------------------------ server

void say(Actor *p, const std::string &line) {
    TextPacket t = call<TextPacket>(SystemText, &line);
    slot<void>(p, 0x728, &t);
    call<void>(TextEnd, &t);
}

void hurt(Actor *victim, int cause, float amount) {
    alignas(16) char source[0x40]{};
    struct { std::uint16_t kind = 1; unsigned char rest[0x3e]{}; } options;
    const std::string none;
    call<void>(DamageMake, source, cause, &none);
    call<Pair>(Hurt, victim, source, &options, (void *)nullptr, amount);
}

void resize(Actor *a, float scale, float wide, float tall) {
    call<void>(SetScale, a + 8, scale);
    // size as defined {scale, width, height}; the game multiplies it with the scale
    const auto *d = static_cast<const float *>(component(a, 0x5acd5a3e, 12));
    call<void>(SetSize, a, (d ? d[1] : .6f) * wide, (d ? d[2] : 1.8f) * tall);
}

// ------------------------------------------------------------------ drawing

PushedMatrix::PushedMatrix(void *context, const float m[16]) : mRef(call<MatrixRef>(MatrixPush, call<void *>(WorldStack, context), false)) {
    float r[16];
    for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) {
        r[c * 4 + k] = 0;
        for (int i = 0; i < 4; i++) r[c * 4 + k] += mRef.top[i * 4 + k] * m[c * 4 + i];
    }
    std::memcpy(mRef.top, r, sizeof r);
}
PushedMatrix::~PushedMatrix() { call<void>(MatrixPop, &mRef); }

char *camera(void *client) {
    if (!client) return nullptr;
    Hidden64 e = call<Hidden64>(CameraEntity, client);
    if (!(e.v[3] & 0xff) || !e.v[1]) return nullptr;
    return static_cast<char *>(component(reinterpret_cast<void *>(e.v[1]), (std::uint32_t)e.v[2], 0x4f6047c7, 0x120));
}
} // namespace gravityapi::engine
