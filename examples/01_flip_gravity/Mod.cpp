// SPDX-License-Identifier: MIT
// A floating button that turns your gravity round. The smallest complete mod: copy it to start your own.
#include <gravityapi/gravityapi.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class FlipGravity {
public:
    bool load(pl::mod::ModContext &) { return true; }

    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        const std::string owner = self ? self->getId() : c.id();
        if (!mGravity.open("therealbatu.flipgravity", MOD_VERSION)) c.logger().error("{}", mGravity.problem()); // the button then says so, too
        (void)pl::modmenu::ModuleBuilder("flipgravity.main", "Flip Gravity").description("Turns your gravity round.").modId(owner).defaultEnabled(true)
            .onToggle([this](std::string_view, bool on) { mOn = on; if (!on) mGravity.resetGravity(mGravity.player()); })
            .registerModule();
        return pl::modmenu::ButtonBuilder("flipgravity.flip", "Flip").moduleId("flipgravity.main").modId(owner).label("Flip")
            .onEvent([this, log = c.logger()](std::string_view, pl::modmenu::ButtonEvent e, float) mutable {
                if (e != pl::modmenu::ButtonEvent::Click || !mOn) return;
                const auto now = mGravity.gravityOf(mGravity.player());
                if (!now) return log.warn("{}", mGravity.problem()); // no GravityAPI, or no world of this phone
                mGravity.setGravity(mGravity.player(), gravity::opposite(static_cast<gravity::Direction>(now->own_direction)), now->own_strength);
            })
            .registerButton();
    }

    bool disable(pl::mod::ModContext &) {
        pl::modmenu::unregisterButton("flipgravity.flip");
        pl::modmenu::unregisterModule("flipgravity.main");
        mGravity.resetGravity(mGravity.player()); // his own gravity is saved with the world: put it back
        mGravity.close();
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    gravity::Connection mGravity;
    bool mOn = true;
};
FlipGravity gMod;
PL_REGISTER_MOD(FlipGravity, gMod)
