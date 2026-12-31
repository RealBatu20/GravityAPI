// SPDX-License-Identifier: MIT
// Gravity that swells and fades like waves, for you and everything around. Shows: modifiers, the last word on every gravity.
#include <atomic>
#include <chrono>
#include <cmath>
#include <gravityapi/gravityapi.hpp>
#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

class GravityStorm {
public:
    bool load(pl::mod::ModContext &) { return true; }
    bool enable(pl::mod::ModContext &c) {
        const auto *self = pl::mod::NativeMod::current();
        const std::string owner = self ? self->getId() : c.id();
        if (!mGravity.open("therealbatu.gravitystorm", MOD_VERSION)) c.logger().error("{}", mGravity.problem());
        (void)pl::modmenu::ModuleBuilder("gravitystorm.main", "Gravity Storm").description("Waves of strong and weak gravity.").modId(owner).defaultEnabled(false)
            .config("height", "Height of the waves", pl::modmenu::ConfigType::SliderFloat, "0.8", "0.1", "1.5")
            .onToggle([this](std::string_view, bool on) { on ? start() : mWaves.reset(); })
            .onConfigChanged([this](std::string_view, std::string_view key, std::string_view value) { if (key == "height") mHeight = std::strtof(std::string(value).c_str(), nullptr); })
            .registerModule();
        return true;
    }
    bool disable(pl::mod::ModContext &) {
        pl::modmenu::unregisterModule("gravitystorm.main");
        mGravity.close();
        return true;
    }
    bool unload(pl::mod::ModContext &) { return true; }

private:
    void start() {
        mWaves = mGravity.modify(gravity::Targets::All, [this](gravity::ModifierContext &x) {
            // Runs for every entity in every tick, while GravityAPI is locked: only a little arithmetic.
            const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            x.strength *= 1 + mHeight * std::sin(t * 1.5 + x.feet.x * .1); // below 0 everything falls the other way
        }, 100);
    }
    gravity::Connection mGravity;
    gravity::Handle mWaves;
    std::atomic<float> mHeight{.8f};
};
GravityStorm gMod;
PL_REGISTER_MOD(GravityStorm, gMod)
