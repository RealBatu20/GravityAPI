// SPDX-License-Identifier: MIT
// A button that lets every mob within 10 blocks fall up for three seconds. Shows: finding entities, overrides with a time.
#include <gravityapi/gravityapi.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class MobLift {
public:
    bool load(pl::mod::ModContext &) { return true; }
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        const std::string owner = self ? self->getId() : c.id();
        if (!mGravity.open("therealbatu.moblift", MOD_VERSION)) c.logger().error("{}", mGravity.problem());
        // The list of entities is only kept while somebody asks. Ask now and then, so the first press finds them.
        mTicks = mGravity.on(GRAVITY_EVENT_TICK, [this](const gravity::Event &e) { if (++mCount % 40 == 0) (void)mGravity.entitiesNear(e.position, 1); });
        (void)pl::modmenu::ModuleBuilder("moblift.main", "Mob Lift").description("Mobs near you fall up for three seconds.").modId(owner).defaultEnabled(true).registerModule();
        return pl::modmenu::ButtonBuilder("moblift.lift", "Lift").moduleId("moblift.main").modId(owner).label("Lift")
            .onEvent([this](std::string_view, pl::modmenu::ButtonEvent e, float) {
                const auto me = e == pl::modmenu::ButtonEvent::Click ? mGravity.pose() : std::nullopt;
                if (!me) return;
                for (const auto &mob : mGravity.entitiesNear(me->feet, 10))
                    if (mob.movable && !mob.is_player) mGravity.overrideGravity(mob.id, gravity::Direction::Up, 1, 60).release(); // it ends by itself
            })
            .registerButton();
    }
    bool disable(pl::mod::ModContext &) {
        pl::modmenu::unregisterButton("moblift.lift");
        pl::modmenu::unregisterModule("moblift.main");
        mGravity.close(); // mobs still in the air come down
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    gravity::Connection mGravity;
    gravity::Handle mTicks;
    int mCount = 0; // only touched by the listener
};
MobLift gMod;
PL_REGISTER_MOD(MobLift, gMod)
