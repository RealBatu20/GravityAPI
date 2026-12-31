// SPDX-License-Identifier: MIT
// Writes on the screen which way you fall, how strongly and why. Shows: events, the pose, drawing with the launcher.
#include <cstdio>
#include <gravityapi/gravityapi.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class GravityHud {
public:
    bool load(pl::mod::ModContext &) { return true; }
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        if (!mGravity.open("therealbatu.gravityhud", MOD_VERSION)) c.logger().error("{}", mGravity.problem());
        (void)pl::modmenu::ModuleBuilder("gravityhud.main", "Gravity HUD").description("Direction, strength and reason of your gravity.").modId(self ? self->getId() : c.id()).defaultEnabled(true).registerModule();
        mEvents = mGravity.onEvents(GRAVITY_MASK(GRAVITY_EVENT_TICK) | GRAVITY_MASK(GRAVITY_EVENT_LANDED) | GRAVITY_MASK(GRAVITY_EVENT_WORLD_CLOSED), [this](const gravity::Event &e) {
            if (e.type == GRAVITY_EVENT_WORLD_CLOSED) return pl::modmenu::submitDrawCommands("gravityhud.main", {});
            if (e.type == GRAVITY_EVENT_LANDED) mFell = e.value;
            else if (++mTicks % 4 == 0) draw(e); // five times a second is enough
        });
        return true;
    }
    bool disable(pl::mod::ModContext &) {
        mGravity.close(); // first: no more drawing
        pl::modmenu::submitDrawCommands("gravityhud.main", {});
        pl::modmenu::unregisterModule("gravityhud.main");
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    void draw(const gravity::Event &e) {
        const auto me = mGravity.pose();
        const auto screen = pl::modmenu::getHudSurfaceSize();
        if (!me || screen.width <= 0) return;
        char b[200];
        std::snprintf(b, sizeof b, "Gravity %s x%.2f  %s  %.1f blocks/s%s", gravity::nameOf(static_cast<gravity::Direction>(e.direction)), e.strength, e.source,
                      gravity::Vec3(me->velocity).length() * 20, me->turned ? "  turned" : "");
        std::vector<pl::modmenu::DrawCommand> all(1);
        all[0].type = pl::modmenu::DrawCommandType::Text;
        all[0].text = b;
        all[0].x = screen.width * .02f;
        all[0].y = screen.height * .5f;
        all[0].size = screen.height * .03f;
        all[0].color = 0xffe8e8e8;
        if (mFell > 0) {
            std::snprintf(b, sizeof b, "Last fall: %.1f blocks", mFell);
            all.push_back(all[0]);
            all[1].text = b;
            all[1].y += screen.height * .04f;
        }
        pl::modmenu::submitDrawCommands("gravityhud.main", all);
    }
    gravity::Connection mGravity;
    gravity::Handle mEvents;
    long mTicks = 0; // both only touched by the listener
    double mFell = 0;
};
GravityHud gMod;
PL_REGISTER_MOD(GravityHud, gMod)
