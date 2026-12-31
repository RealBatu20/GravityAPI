// SPDX-License-Identifier: MIT
// Lifecycle of the LeviLauncher mod. Exactly one PL_REGISTER_MOD.
#include "Menu.h"
#include "Runtime.h"
#include <link.h>
#include <pl/Mod.hpp>

namespace gravityapi::runtime {
namespace {
/// Two mods that both walk the player would tear him apart.
bool rival() {
    bool found = false;
    dl_iterate_phdr([](dl_phdr_info *i, size_t, void *out) {
        if (i->dlpi_name && std::strstr(i->dlpi_name, "libGravityClimb")) *static_cast<bool *>(out) = true;
        return 0;
    }, &found);
    return found;
}
} // namespace

class GravityApiMod {
public:
    bool load(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        mMenu.open(self ? self->getId() : c.id(), c.configDir() / "gravityapi.json", c.dataDir() / "status.txt"); // exact id of the lifecycle owner
        runtime().open(c.dataDir());
        return true;
    }
    bool enable(pl::mod::ModContext &c) {
        if (!mTried) { // the hooks stay for the life of the game; switched off they pass everything on
            mTried = true;
            if (rival()) fail(GRAVITY_STATE_CONFLICT, "GravityClimb is installed, too. It has its own gravity: use one of the two.");
            else if (!attach()) std::thread([this] { // the game's library comes later: wait for it
                for (int i = 0; i < 1200 && !attach(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }).detach();
        }
        if (mOff) {
            std::lock_guard g(runtime().lock);
            runtime().settings.enabled = mWas;
            mOff = false;
        }
        if (!mMenu.show()) c.logger().error("GravityAPI: the Mod Menu page could not be registered");
        c.logger().info("GravityAPI " GRAVITYAPI_VERSION " enabled");
        return true;
    }
    bool disable(pl::mod::ModContext &) {
        auto &r = runtime();
        r.save(true);
        {
            std::lock_guard g(r.lock);
            mWas = r.settings.enabled;
            r.settings.enabled = false;
            mOff = true;
        }
        r.watch();
        r.deliver(); // connected mods hear of it
        mMenu.hide();
        return true;
    }
    bool unload(pl::mod::ModContext &) {
        mMenu.close();
        runtime().close();
        return true;
    }

private:
    void fail(int state, const std::string &why) {
        runtime().setState(state, why);
        pl::log::Logger::getOrCreate("GravityAPI").error("{}", why);
    }
    /// False only while libminecraftpe.so is not there yet.
    bool attach() {
        std::string why, report;
        const bool found = engine::bind(why);
        if (!found && !engine::gBase && why.find("not loaded") != std::string::npos) return false;
        if (found && !installHooks(report)) why = "A hook could not be placed, see status.txt.";
        {
            std::lock_guard g(runtime().lock);
            runtime().hooks = report;
        }
        if (why.empty()) runtime().setState(GRAVITY_STATE_READY, "");
        else fail(GRAVITY_STATE_UNSUPPORTED, why);
        return true;
    }
    Menu mMenu;
    bool mTried{}, mOff{}, mWas{true};
};
GravityApiMod &gMod = *new GravityApiMod; // never destroyed: its worker may still run when the game ends
} // namespace gravityapi::runtime

PL_REGISTER_MOD(gravityapi::runtime::GravityApiMod, gravityapi::runtime::gMod)
