// SPDX-License-Identifier: MIT
// A button that makes the 33 blocks around you a piece of moon: a sixth of the gravity for you, mobs and items.
// Shows: zones, world events, and that a zone ends with its handle.
#include <gravityapi/gravityapi.hpp>
#include <mutex>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class MoonZone {
public:
    bool load(pl::mod::ModContext &) { return true; }
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        const std::string owner = self ? self->getId() : c.id();
        if (!mGravity.open("therealbatu.moonzone", MOD_VERSION)) c.logger().error("{}", mGravity.problem());
        // A zone ends with the world, so its old handle is worth nothing in the next one.
        mWorlds = mGravity.on(GRAVITY_EVENT_WORLD_CLOSED, [this](const gravity::Event &) { std::lock_guard g(mLock); mZone.reset(); });
        (void)pl::modmenu::ModuleBuilder("moonzone.main", "Moon Zone").description("Low gravity around the place where you press the button.").modId(owner).defaultEnabled(true).registerModule();
        return pl::modmenu::ButtonBuilder("moonzone.toggle", "Moon").moduleId("moonzone.main").modId(owner).label("Moon")
            .onEvent([this](std::string_view, pl::modmenu::ButtonEvent e, float) { if (e == pl::modmenu::ButtonEvent::Click) toggle(); })
            .registerButton();
    }
    bool disable(pl::mod::ModContext &) {
        pl::modmenu::unregisterButton("moonzone.toggle");
        pl::modmenu::unregisterModule("moonzone.main");
        mGravity.close(); // takes the zone and the listener with it
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    void toggle() {
        std::lock_guard g(mLock); // the button runs on the launcher's thread, the event on the game's
        if (mZone) return mZone.reset();
        const auto me = mGravity.pose();
        if (!me) return;
        gravity::Zone z;
        z.name = "moon";
        z.dimension = me->dimension;
        z.min = gravity::Vec3(me->feet) - gravity::Vec3(16.5, 16.5, 16.5);
        z.max = gravity::Vec3(me->feet) + gravity::Vec3(16.5, 16.5, 16.5);
        z.strength = 1 / 6.;
        mZone = mGravity.addZone(z);
    }
    gravity::Connection mGravity;
    std::mutex mLock;
    gravity::Handle mZone, mWorlds;
};
MoonZone gMod;
PL_REGISTER_MOD(MoonZone, gMod)
