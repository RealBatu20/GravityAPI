// SPDX-License-Identifier: MIT
// The menu page against the launcher's limits (ModMenuBridge.cpp of the Preloader), and what its controls do.
#include "Menu.h"
#include "Runtime.h"
#include "check.h"
#include <fstream>
#include <pl/ModMenu.hpp>
#include <set>

using namespace gravityapi;
static pl::modmenu::ModuleInfo gModule;
static std::string gSchema;
namespace pl::modmenu {
bool registerModule(const ModuleInfo &i) { gModule = i; return true; }
void unregisterModule(std::string_view) {}
void submitDrawCommands(std::string_view, std::span<const DrawCommand>) {}
HudSurfaceSize getHudSurfaceSize() { return {1000, 500}; }
bool setConfigSchemaJson(std::string_view, std::string_view s) { gSchema = s; return true; }
}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / "gravityapi_menu";
    std::filesystem::remove_all(dir);
    auto &r = runtime::runtime();
    {
        runtime::Menu m;
        m.open("GravityAPI", dir / "config" / "gravityapi.json", dir / "data" / "status.txt");
        r.open(dir / "data");
        CHECK(m.show() && gModule.modId == "GravityAPI");
        GravityClient *c{};
        CHECK(r.connect("some.mod", "2.0", &c) == GRAVITY_OK);
        const auto j = nlohmann::json::parse(m.schema());
        CHECK(j["version"] == 2 && j["nodes"].size() < 512);
        std::set<std::string> cats, ids;
        for (const auto &k : j["categories"]) CHECK(cats.insert(k["id"]).second);
        bool named = false;
        for (const auto &n : j["nodes"]) {
            const std::string type = n["type"], id = n["id"], text = n["description"];
            CHECK(!id.empty() && ids.insert(id).second && cats.count(n["category"]) && text.size() <= 1024);
            CHECK(type == "info" || !n["key"].get<std::string>().empty());
            named |= text.find("some.mod 2.0") != std::string::npos;
            if (type == "slider_float") {
                const auto v = [&](const char *k) { return std::stod(n[k].get<std::string>()); };
                CHECK(v("min_value") < v("max_value") && v("current_value") >= v("min_value") && v("current_value") <= v("max_value") && v("step") > 0);
            }
        }
        CHECK(named);
        const std::string before = m.schema();
        gModule.onConfigChanged("gravityapi.main", "multiplier", "99");
        CHECK(r.settings.gravityMultiplier == 5 && m.schema() != before); // clamped, and the page differs so the launcher shows it
        gModule.onConfigChanged("gravityapi.main", "hide_chat", "false");
        gModule.onConfigChanged("gravityapi.main", "multiplier", "rubbish");
        gModule.onToggle("gravityapi.main", false);
        CHECK(!r.settings.hideChat && r.settings.gravityMultiplier == 5 && r.state() == GRAVITY_STATE_WAITING);
        std::this_thread::sleep_for(std::chrono::milliseconds(2600));
        CHECK(!gSchema.empty() && std::filesystem::exists(dir / "data" / "status.txt"));
        m.hide();
    }
    r.settings = {};
    runtime::Menu again;
    again.open("GravityAPI", dir / "config" / "gravityapi.json", dir / "data" / "status.txt");
    CHECK(!r.settings.enabled && !r.settings.hideChat && r.settings.gravityMultiplier == 5);
    std::ofstream(dir / "config" / "gravityapi.json") << "{broken";
    again.open("GravityAPI", dir / "config" / "gravityapi.json", dir / "data" / "status.txt"); // does no harm
    return report("menu");
}
