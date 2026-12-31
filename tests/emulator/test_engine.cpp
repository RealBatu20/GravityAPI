// SPDX-License-Identifier: MIT
// The mod's own calls against the real functions of libminecraftpe.so 1.26.71.1.
#include "gravityapi/engine/Engine.h"
#include "registry.h"
#include "loader.h"
#include <cmath>
#include <cxxabi.h>
#include <math.h>
#include <pthread.h>
#include <vector>

using namespace gravityapi;
using namespace gravityapi::engine;
static int good, bad;
#define CHECK(x) do { if (x) good++; else { bad++; printf("  FAILED line %d: %s\n", __LINE__, #x); } } while (0)

int main(int, char **v) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::map<std::string, void *> imports{
        {"malloc", (void *)malloc}, {"free", (void *)free}, {"calloc", (void *)calloc}, {"realloc", (void *)realloc}, {"memcpy", (void *)memcpy}, {"memmove", (void *)memmove},
        {"memset", (void *)memset}, {"memcmp", (void *)memcmp}, {"strlen", (void *)strlen}, {"__memcpy_chk", (void *)memcpy}, {"posix_memalign", (void *)posix_memalign},
        {"aligned_alloc", (void *)+[](size_t a, size_t n) { return aligned_alloc(a, (n + a - 1) / a * a); }},
        {"sinf", (void *)(float (*)(float))sinf}, {"cosf", (void *)(float (*)(float))cosf}, {"fmodf", (void *)(float (*)(float, float))fmodf}, {"sincosf", (void *)sincosf},
        {"atan2f", (void *)(float (*)(float, float))atan2f}, {"powf", (void *)(float (*)(float, float))powf},
        {"pthread_mutex_lock", (void *)pthread_mutex_lock}, {"pthread_mutex_unlock", (void *)pthread_mutex_unlock}, {"pthread_self", (void *)pthread_self},
        {"pthread_getspecific", (void *)pthread_getspecific}, {"pthread_setspecific", (void *)pthread_setspecific}, {"pthread_once", (void *)pthread_once}, {"pthread_key_create", (void *)pthread_key_create},
        {"_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6__initEPKcm", (void *)+[](std::string *s, const char *t, size_t n) { new (s) std::string(t, n); }},
        {"_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS5_", (void *)+[](std::string *s, const std::string *o) { new (s) std::string(*o); }},
        {"_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED1Ev", (void *)+[](std::string *s) { s->~basic_string(); }},
        {"_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSERKS5_", (void *)+[](std::string *s, const std::string *o) { return &(*s = *o); }},
        {"_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE25__init_copy_ctor_externalEPKcm", (void *)+[](std::string *s, const char *t, size_t n) { new (s) std::string(t, n); }},
        {"_ZdlPv", (void *)free}, {"_Znwm", (void *)malloc},
        {"abort", (void *)+[] { fprintf(stderr, "the game called abort\n"); _exit(4); }}, {"pthread_cond_broadcast", (void *)pthread_cond_broadcast}, {"pthread_cond_wait", (void *)pthread_cond_wait}};
    gBase = loadGame(v[1], imports);
    static const std::uintptr_t rvas[] = {
#define GA_FN(n, rva, sig) rva,
#include "gravityapi/engine/Signatures.inc"
#undef GA_FN
    };
    for (int i = 0; i < kFns; i++) gFn[i] = gBase + rvas[i];

    // the game fills its sine table when it starts
    for (int i = 0; i < 65536; i++) reinterpret_cast<float *>(gBase + 0x14417e18)[i] = (float)std::sin(i * M_PI * 2 / 65536);
    printf("components\n");
    Registry r;
    alignas(16) char actor[0x800]{};
    const std::uint32_t e = 0x2c0000 | 5003; // version 11, crosses the first sparse page
    field<void *>(actor, 0x10) = r.raw;
    field<std::uint32_t>(actor, 0x18) = e;
    auto *def = (float *)r.put(0x5acd5a3e, 12, e, 200); // second payload page
    def[0] = 2.5f; def[1] = .6f; def[2] = 1.8f;
    CHECK(component(actor, 0x5acd5a3e, 12) == def);
    CHECK(component(actor, 0x12345678, 12) == nullptr);
    field<std::uint32_t>(actor, 0x18) = e + 0x40000; // another version of the same slot
    CHECK(component(actor, 0x5acd5a3e, 12) == nullptr);
    field<std::uint32_t>(actor, 0x18) = e;
    const auto sizeOf = [&] { return reinterpret_cast<Vec2f (*)(void *)>(gBase + 0x1171b1a4)(actor + 8); };
    CHECK(sizeOf().x == .6f && sizeOf().y == 1.8f); // the game finds the same component
    auto *uid = (long long *)r.put(0x18f957af, 8, e, 3);
    *uid = -4294967295ll;
    CHECK(uniqueId(actor) == -4294967295ll);
    CHECK(call<float>(GetScale, (void *)(actor + 8)) == 2.5f);

    *(std::uint32_t *)r.put(0x4f6ba419, 4, e, 9) = 0x13f;
    CHECK(isPlayer(actor));

    printf("named items\n");
    {
        alignas(16) char stack[0xa0]{}, kindOfItem[0x400]{};
        void *weak[4]{kindOfItem, nullptr, nullptr, nullptr}; // the shared counter block starts with the item
        field<void *>(stack, 8) = weak;
        field<std::uint8_t>(stack, 0x22) = 1;
        CHECK(itemOf(stack).name.empty());
        for (const char *n : {"Up Gravity Anchor", "Gravity Plating (Range: 3, Force: Repulse)"}) {
            struct { std::string text; char hidden[0x20]{}; } words{n};
            call<void>(ItemName, (void *)stack, &words); // the game writes the name into the item's data
            CHECK(field<void *>(stack, 0x10) != nullptr);
            CHECK(itemOf(stack).name == n);                // and its own look-up finds it again
            printf("  %s\n", itemOf(stack).name.c_str());
        }
    }

    printf("status\n");
    auto *flags = (std::uint64_t *)r.put(0xc67426f3, 24, e, 4), *dirty = (std::uint64_t *)r.put(0xc131f6a8, 24, e, 4);
    CHECK(!call<bool>(StatusFlag, (Actor *)actor, 114));
    call<void>(StatusSet, (void *)(actor + 8), 114, true);
    CHECK(call<bool>(StatusFlag, (Actor *)actor, 114) && flags[1] == 1ull << 50);
    dirty[1] = 0;
    call<void>(StatusSet, (void *)(actor + 8), 114, false);
    CHECK(!call<bool>(StatusFlag, (Actor *)actor, 114) && flags[1] == 0 && dirty[1] != 0); // and it will be sent
    // what the animations read
    auto *walk = (float *)r.put(0xda4b8efd, 0x14, e, 4), *dist = (float *)r.put(0xcf59bfcf, 8, e, 4), *bob = (float *)r.put(0x21ab4526, 8, e, 4), *swim = (float *)r.put(0xcf19787c, 8, e, 4);
    const float w4[] = {0, .5f, .7f, 12, 0};
    memcpy(walk, w4, sizeof w4);
    const Vec2f speeds = reinterpret_cast<Vec2f (*)(void *)>(gBase + 0xfad0cf8)(walk);
    CHECK(speeds.x == .7f && speeds.y == .5f); // now, before
    dist[0] = 5; dist[1] = 4; bob[0] = .1f; bob[1] = .05f; swim[0] = 1; swim[1] = 0;
    CHECK(std::abs(reinterpret_cast<float (*)(void *, float)>(gBase + 0xfaf7734)(actor + 8, .5f) - 5.5f) < 1e-6f); // Java's walkDist + step * part
    CHECK(reinterpret_cast<float (*)(void *)>(gBase + 0xfad3d50)(actor + 8) == .1f && reinterpret_cast<float (*)(void *)>(gBase + 0xfad3e20)(actor + 8) == .05f);
    CHECK(std::abs(reinterpret_cast<float (*)(void *, float)>(gBase + 0xf59b03c)(actor, .25f) - .25f) < 1e-6f);

    printf("bones of a player outside the picture\n");
    {
        static char bones[0x400]{};
        static void *table[0x400 / 8]{};
        table[0x360 / 8] = (void *)+[](void *) -> void * { return bones; }; // his AnimationComponent
        void *was = field<void *>(actor, 0);
        field<void *>(actor, 0) = table;
        field<std::uint16_t>(actor, 0x366) = 0;
        field<char>(actor, 0x368) = 0;
        call<void>(InView, (void *)bones, (Actor *)actor, 7.5f, true); // what the hook makes of "not seen"
        CHECK(field<char>(actor, 0x366) == 1 && field<char>(actor, 0x367) == 1 && field<char>(actor, 0x368) == 1);
        CHECK(field<float>(bones, 0x70 + 0x100) == 7.5f);
        field<void *>(actor, 0) = was;
    }

    printf("places\n");
    StateVector sv{{10, 65.62f, -3}, {9, 65.62f, -3}, {0, 0, 0}};
    BoxF bx{{9.7f, 64, -3.3f}, {10.3f, 65.8f, -2.7f}};
    Turn &tn = *(Turn *)r.put(0x75df36b7, 16, e, 7); // ActorRotationComponent
    tn = {30, 90, 10, 80};
    field<void *>(actor, 0x230) = &sv;
    field<void *>(actor, 0x238) = &bx;
    field<void *>(actor, 0x240) = &tn;
    const Vec3f half = call<Vec3f>(InterpPlace, (Actor *)actor, .5f);
    CHECK(std::abs(half.x - 9.5f) < 1e-4 && std::abs(half.y - 65.62f) < 1e-4 && std::abs(half.z + 3) < 1e-4);
    const Vec3f look = call<Vec3f>(ViewVector, (Actor *)actor, 1.f);
    const Vec3 mine = lookVector(30, 90);
    printf("  view of the game %.4f %.4f %.4f, ours %.4f %.4f %.4f\n", look.x, look.y, look.z, mine.x, mine.y, mine.z);
    CHECK((Vec3{look.x, look.y, look.z} - mine).len() < 1e-3);
    const Vec3f eye = call<Vec3f>(EyePlace, (Actor *)actor, 1.f);
    printf("  eye %.3f %.3f %.3f\n", eye.x, eye.y, eye.z);

    printf("matrices\n");
    alignas(16) char stack[0x48]{};
    std::vector<char *> table{(char *)calloc(64, 64)};
    table.reserve(8);
    field<void *>(stack, 8) = table.data();
    field<void *>(stack, 0x10) = table.data() + 1;
    field<void *>(stack, 0x18) = table.data() + 8;
    field<std::uint64_t>(stack, 0x20) = 0;
    field<std::uint64_t>(stack, 0x28) = 1;
    float *top = (float *)table[0];
    const float world[16] = {0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 5, 6, 7, 1}; // a turn and a step
    memcpy(top, world, 64);
    const float put[16] = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 1, 2, 3, 1};
    alignas(16) char ctx[0x100]{};
    alignas(16) char camera3[0x200]{};
    field<void *>(ctx, 0x28) = camera3;
    char *inner = (char *)calloc(1, 0x200);
    field<void *>(camera3, 0x18) = inner;
    field<void *>(camera3, 0) = inner;
    char *w = call<char *>(WorldStack, (void *)ctx);
    CHECK(w == inner + 0x48);
    memcpy(inner + 0x48, stack, 0x48);
    {
        const PushedMatrix m(ctx, put);
        CHECK(field<std::uint64_t>(inner, 0x48 + 0x28) == 2);
        const float *now = top + 16;
        // world * put, applied to (1, 1, 1): put gives (3, 4, 5), world (z, y, -x) + (5, 6, 7) = (10, 10, 4)
        const float x = now[0] + now[4] + now[8] + now[12], y = now[1] + now[5] + now[9] + now[13], z = now[2] + now[6] + now[10] + now[14];
        printf("  %g %g %g\n", x, y, z);
        CHECK(x == 10 && y == 10 && z == 4);
        CHECK(memcmp(top, world, 64) == 0);
    }
    CHECK(field<std::uint64_t>(inner, 0x48 + 0x28) == 1);

    printf("damage\n");
    alignas(16) char source[0x40]{};
    const std::string none;
    call<void>(DamageMake, (void *)source, 5, &none);
    CHECK(field<int>(source, 8) == 5);
    CHECK(slot<long long>(source, 0x68) == -1);
    const Pair no = call<Pair>(NoHurt);
    printf("  no damage: %llx %llx\n", (unsigned long long)no.a, (unsigned long long)no.b);

    printf("text to a player\n");
    const std::string line = "Climb mode ON: walk into a wall to climb it, jump to let go.";
    {
        TextPacket t = call<TextPacket>(SystemText, &line);
        bool found = false;
        for (size_t i = 0; i + 24 <= sizeof t.v && !found; i += 8) { // a long std::string: capacity | 1, length, text
            if (field<std::uint64_t>(t.v, i + 8) != line.size() || !(field<std::uint64_t>(t.v, i) & 1)) continue;
            found = *reinterpret_cast<std::string *>(t.v + i) == line;
            if (found) printf("  text at +0x%zx\n", i);
        }
        CHECK(found);
        call<void>(TextEnd, &t);
    }
    printf("%d checks, %d failed\n", good + bad, bad);
    return bad != 0;
}
