// SPDX-License-Identifier: MIT
// For modders who go deeper: an own hook with the engine layer. Counts how far you fall in normal gravity, which
// GravityAPI leaves to the game. Shows: bind(), a hook, reading an actor. Works without the GravityAPI mod.
#include <gravityapi/engine/Engine.h>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>
#include <pl/memory/Hook.hpp>
#include <thread>

namespace {
using namespace gravityapi::engine;
void (*gTick)(Actor *){};
double gTop = -1e9;
std::atomic<bool> gOn{};

/// Client thread, 20 times a second. `player` is a LocalPlayer.
void localTick(Actor *player) {
    gTick(player); // the game first
    if (!gOn || !player || !place(player)) return;
    const double y = place(player)->pos.y, speed = place(player)->delta.y;
    if (speed >= 0) gTop = y;
    const float *fall = static_cast<const float *>(component(player, number("FallDistanceComponent"), 4)); // a component by the name of its type
    const auto screen = pl::modmenu::getHudSurfaceSize();
    if (gTop - y < 1 || screen.width <= 0) return pl::modmenu::submitDrawCommands("ownhook.main", {});
    char b[120];
    std::snprintf(b, sizeof b, "Falling: %.1f blocks (the game says %.1f)", gTop - y, fall ? *fall : 0.f);
    pl::modmenu::DrawCommand c;
    c.type = pl::modmenu::DrawCommandType::Text;
    c.text = b;
    c.x = screen.width * .02f;
    c.y = screen.height * .6f;
    c.size = screen.height * .03f;
    c.color = 0xffffd666;
    pl::modmenu::submitDrawCommands("ownhook.main", std::span<const pl::modmenu::DrawCommand>(&c, 1));
}

/// False only while the game's library is not loaded yet.
bool attach() {
    std::string why;
    if (!bind(why)) { // checks the build of the game and every signature: never hook without it
        if (!gBase) return false;
        pl::log::Logger::getOrCreate("OwnHook").error("{}", why);
        return true;
    }
    pl::memory::hook(reinterpret_cast<void *>(gFn[LocalTick]), reinterpret_cast<void *>(&localTick), reinterpret_cast<void **>(&gTick), pl::memory::HookPriority::Normal);
    return true;
}
} // namespace

class OwnHook {
public:
    bool load(pl::mod::ModContext &) { return true; }
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        (void)pl::modmenu::ModuleBuilder("ownhook.main", "Own Hook").description("Shows how far you fall.").modId(self ? self->getId() : c.id()).defaultEnabled(true)
            .onToggle([](std::string_view, bool on) { gOn = on; }).registerModule();
        gOn = true;
        static bool once = false;
        if (!std::exchange(once, true)) std::thread([] { while (!attach()) std::this_thread::sleep_for(std::chrono::milliseconds(50)); }).detach();
        return true;
    }
    bool disable(pl::mod::ModContext &) {
        gOn = false; // the hook stays and only passes on
        pl::modmenu::submitDrawCommands("ownhook.main", {});
        pl::modmenu::unregisterModule("ownhook.main");
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }
};
OwnHook gMod;
PL_REGISTER_MOD(OwnHook, gMod)
