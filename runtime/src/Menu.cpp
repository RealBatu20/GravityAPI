// SPDX-License-Identifier: MIT
#include "Menu.h"
#include "Runtime.h"
#include <cstdlib>
#include <fstream>
#include <pl/ModMenu.hpp>

namespace gravityapi::runtime {
namespace {
using namespace pl::modmenu;
using T = ConfigControlTypeV2;
constexpr const char *kModule = "gravityapi.main";
std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); std::string s = b; while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); return s; }
std::string yes(bool b) { return b ? "true" : "false"; }
struct Switch { const char *key, *title, *text; bool Settings::*at; };
constexpr Switch kSwitches[] = {
    {"hide_chat", "Hide chat messages", "/gravity works without a line in the chat. Questions (get, list) and errors still answer.", &Settings::hideChat},
    {"show_plates", "Show plates", "Coloured squares on walls that a command or a mod made to pull.", &Settings::showPlates},
    {"bobbing", "View bobbing", "The picture moves with your steps while you walk turned.", &Settings::viewBobbing},
    {"gravity_all", "Everyone may use /gravity", "For themselves, without operator rights.", &Settings::gravityForEveryone},
    {"guests_op", "Friends may use everything", "Zones, plates and other targets, too.", &Settings::guestsAreOperators},
    {"void_above", "Damage far above the world", "When you fall up, 3200 blocks over the top.", &Settings::voidAbove},
    {"void_side", "Damage after a very long fall", "After falling 3200 blocks up or sideways.", &Settings::voidSideways},
    {"respawn_gravity", "Normal gravity after death", "", &Settings::resetGravityOnRespawn},
};
struct Slider { const char *key, *title, *text; double Settings::*at; double lo, hi, step; };
constexpr Slider kSliders[] = {
    {"multiplier", "Gravity of everything", "A factor for you, mobs and items in every dimension.", &Settings::gravityMultiplier, 0, 5, .05},
    {"turn", "Turning speed of the view", "Share of the way per tick.", &Settings::cameraTurnSpeed, .05, 1, .05},
};
} // namespace

void Menu::open(std::string owner, const std::filesystem::path &configFile, const std::filesystem::path &statusFile) {
    mOwner = std::move(owner);
    mConfig = configFile;
    mStatus = statusFile;
    std::error_code e;
    std::filesystem::create_directories(mConfig.parent_path(), e);
    std::filesystem::create_directories(mStatus.parent_path(), e);
    load();
}
void Menu::load() {
    std::ifstream in(mConfig);
    if (!in) return;
    const auto j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object()) return;
    auto &r = runtime();
    std::lock_guard g(r.lock);
    if (const auto i = j.find("enabled"); i != j.end() && i->is_boolean()) r.settings.enabled = i->get<bool>();
    for (const auto &x : kSwitches) if (const auto i = j.find(x.key); i != j.end() && i->is_boolean()) r.settings.*x.at = i->get<bool>();
    for (const auto &x : kSliders) if (const auto i = j.find(x.key); i != j.end() && i->is_number()) r.settings.*x.at = clampd(i->get<double>(), x.lo, x.hi);
}
void Menu::store() {
    nlohmann::json j;
    {
        auto &r = runtime();
        std::lock_guard g(r.lock);
        j["enabled"] = r.settings.enabled;
        for (const auto &x : kSwitches) j[x.key] = r.settings.*x.at;
        for (const auto &x : kSliders) j[x.key] = r.settings.*x.at;
    }
    const auto part = mConfig.string() + ".part";
    { std::ofstream out(part, std::ios::trunc); out << j.dump(1); if (!out.flush()) return; }
    std::error_code e;
    std::filesystem::rename(part, mConfig, e);
}

void Menu::changed(const std::string &key, const std::string &value) {
    std::lock_guard m(mLock);
    auto &r = runtime();
    mTouched = now();
    mTurn = !mTurn;
    if (key == "reset") return r.queue("/gravity reset");
    if (key == "zones") return r.queue("/gravity zone show");
    std::lock_guard g(r.lock);
    for (const auto &x : kSwitches) if (key == x.key) { r.settings.*x.at = value == "true" || value == "1"; mDirty = true; }
    for (const auto &x : kSliders) if (key == x.key) {
        char *end{};
        const double v = std::strtod(value.c_str(), &end);
        if (end != value.c_str() && std::isfinite(v)) { r.settings.*x.at = clampd(v, x.lo, x.hi); mDirty = true; }
    }
}

std::string Menu::schema() {
    auto &r = runtime();
    Settings c;
    { std::lock_guard g(r.lock); c = r.settings; }
    const bool ready = r.state() == GRAVITY_STATE_READY;
    ConfigSchemaBuilder b;
    b.category("main", "GravityAPI").category("settings", "Settings").category("help", "Commands", mTurn ? " " : "").defaultCategory("main");
    const auto add = [&](const char *category, T type, std::string key, std::string title, std::string text, std::string value = {}, std::string normal = {}) {
        ConfigNodeV2 n;
        n.id = n.key = std::move(key);
        n.category = category;
        n.type = type;
        n.title = std::move(title);
        n.description = std::move(text);
        n.defaultValue = normal.empty() ? value : std::move(normal);
        n.currentValue = std::move(value);
        n.hasCurrentValue = type != T::Info && type != T::Button;
        return n;
    };
    std::string mods;
    for (const auto &m : r.mods()) if (mods.size() + m.size() < 900) mods += (mods.empty() ? "" : "\n") + m;
    std::string what = "This mod lets other mods turn gravity. By itself it only adds /gravity.\n" + r.stateText();
    if (GravityInfo i{}; i.struct_size = sizeof i, ready && r.gravityOf(r.localPlayer(), &i) == GRAVITY_OK)
        what += std::string("\nYour gravity: ") + name(static_cast<Dir>(i.direction)) + " x" + num(i.strength) + ", by " + (std::string(i.source) == "own" ? "yourself" : i.source);
    b.node(add("main", T::Info, "state", "State", what));
    b.node(add("main", T::Info, "mods", "Connected mods", mods.empty() ? "None. Mods that need GravityAPI appear here." : mods));
    auto reset = add("main", T::Button, "reset", "Normal gravity", "Takes back your own gravity. What a mod, a zone or an effect does goes on.");
    reset.disabled = !ready;
    b.node(reset);
    auto zones = add("main", T::Button, "zones", "Show or hide gravity zones", "Outlines of all zones and generators.");
    zones.disabled = !ready;
    b.node(zones);
    const Settings normal;
    for (const auto &x : kSwitches) b.node(add("settings", T::Toggle, x.key, x.title, x.text, yes(c.*x.at), yes(normal.*x.at)));
    for (const auto &x : kSliders) {
        auto n = add("settings", T::SliderFloat, x.key, x.title, x.text, num(c.*x.at), num(normal.*x.at));
        n.minValue = num(x.lo);
        n.maxValue = num(x.hi);
        n.step = num(x.step);
        b.node(n);
    }
    b.node(add("help", T::Info, "help_gravity", "/gravity", "/gravity set direction <down|up|north|south|west|east> [targets]\n/gravity set strength <0-20> [targets]\n/gravity rotate <left|right|forward|back|flip> [targets]\n/gravity get, reset [direction|strength] [targets]\n/gravity mods"));
    b.node(add("help", T::Info, "help_zone", "/gravity zone", "/gravity zone add <name> <x y z> <x y z> <direction> [strength] [priority]\n/gravity zone set <name> <direction|strength|priority> <value>\n/gravity zone list, show, remove <name>"));
    b.node(add("help", T::Info, "help_plate", "/gravity plate, generator", "/gravity plate add [range] [attract|repulse], remove, list, clear\n/gravity generator add [radius] [direction|center], on, off, remove, list\nBoth use the block you look at."));
    b.node(add("help", T::Info, "help_effect", "/gravity effect, dimension, item", "/gravity effect give <effect> [seconds] [level] [targets], clear, get\n/gravity dimension [-20 to 20]\n/gravity item <anchor|changer|aoe> <direction>, plating, generator, potion <effect>"));
    return b.toJson();
}

bool Menu::show() {
    auto &r = runtime();
    r.screenSize = [] { const auto s = getHudSurfaceSize(); return std::pair{s.width, s.height}; };
    r.onLines = [](const std::vector<Line> &lines) {
        std::vector<DrawCommand> out;
        out.reserve(lines.size());
        for (const auto &l : lines) {
            DrawCommand c;
            c.type = DrawCommandType::Line;
            c.x = l.x1; c.y = l.y1; c.w = l.x2 - l.x1; c.h = l.y2 - l.y1;
            c.color = l.color;
            c.size = 3;
            if (l.filled) { c.type = DrawCommandType::TriangleFilled; c.w = l.x2; c.h = l.y2; c.x3 = l.x3; c.y3 = l.y3; }
            out.push_back(std::move(c));
        }
        submitDrawCommands(kModule, out);
    };
    bool enabled;
    { std::lock_guard g(r.lock); enabled = r.settings.enabled; }
    mSent.clear();
    mShown = ModuleBuilder(kModule, "GravityAPI").description("Gravity in six directions, for other mods.").modId(mOwner).defaultEnabled(enabled).hideInHudEditor()
        .onToggle([this](std::string_view, bool on) {
            auto &rt = runtime();
            std::lock_guard m(mLock);
            { std::lock_guard g(rt.lock); rt.settings.enabled = on; }
            if (!on) submitDrawCommands(kModule, {});
            mTouched = now();
            mDirty = true;
        })
        .onConfigChanged([this](std::string_view, std::string_view key, std::string_view value) { changed(std::string(key), std::string(value)); })
        .registerModule();
    if (!mRun.exchange(true)) mWorker = std::thread([this] { work(); });
    return mShown;
}
void Menu::hide() {
    mShown = false;
    mRun = false;
    if (mWorker.joinable()) mWorker.join();
    unregisterModule(kModule);
    close();
}
void Menu::close() {
    std::lock_guard m(mLock);
    if (std::exchange(mDirty, false)) store();
}

/// Files, the page and the events no tick can report, away from the game's threads.
void Menu::work() {
    while (mRun) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        auto &r = runtime();
        r.watch();
        r.deliver();
        r.save();
        const double t = now();
        std::lock_guard m(mLock);
        if (mDirty && t - mTouched > 1) { store(); mDirty = false; }
        if (mShown && t - mTouched > .9) { // the launcher rebuilds the open page: leave a slider in motion alone
            std::string s = schema();
            if (s != mSent && setConfigSchemaJson(kModule, s)) mSent = std::move(s);
        }
        if (t - mWrote > 5) {
            mWrote = t;
            std::ofstream(mStatus, std::ios::trunc) << "GravityAPI " GRAVITYAPI_VERSION "\n" << r.status();
        }
    }
}
} // namespace gravityapi::runtime
