// SPDX-License-Identifier: @LICENSE@
// @TITLE@
#include <gravityapi/gravityapi.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class @NAME@ {
public:
    /// The library is there, the game is not. Read your settings here.
    bool load(pl::mod::ModContext &) { return true; }

    /// All mods are loaded: connect now. May run again after disable().
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        const std::string owner = self ? self->getId() : c.id();
        if (!mGravity.open("@ID@", MOD_VERSION)) c.logger().error("{}", mGravity.problem());

        mWorlds = mGravity.on(GRAVITY_EVENT_WORLD_OPENED, [this](const gravity::Event &) {
            // A world of this phone is open: add your zones, plates and generators here.
        });

        (void)pl::modmenu::ModuleBuilder("@LOWER@.main", "@TITLE@").description("Made with GravityAPI.").modId(owner).defaultEnabled(true).registerModule();
        return pl::modmenu::ButtonBuilder("@LOWER@.button", "@TITLE@").moduleId("@LOWER@.main").modId(owner).label("Up")
            .onEvent([this](std::string_view, pl::modmenu::ButtonEvent e, float) {
                if (e == pl::modmenu::ButtonEvent::Click) mGravity.setGravity(mGravity.player(), gravity::Direction::Up);
            })
            .registerButton();
    }

    bool disable(pl::mod::ModContext &) {
        pl::modmenu::unregisterButton("@LOWER@.button");
        pl::modmenu::unregisterModule("@LOWER@.main");
        mGravity.close(); // ends everything made through it; no callback runs after this
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    gravity::Connection mGravity;
    gravity::Handle mWorlds;
};
@NAME@ gMod;
PL_REGISTER_MOD(@NAME@, gMod)
