// SunBurn - Animations: every scenario animation set in the game, played on you or on peds around you.
//
// GTA VI plays its ambient and player animations through scenarios: a scenario info (data/scenario/info/*.zmt,
// keyed by name hash) picks conditional anim groups (data/scenario/conditionalanims) that play the clip
// dictionaries in anim.rpf. The list below is generated from those files, and each entry is labelled from the
// clip dictionaries it plays ("ambient@scenarios@stand@dance@techno@..." -> Dance / "Techno ..."). Individual
// clips can't be played on their own in this build: the clip-playing native takes a script object whose layout
// is reflection-driven (see CHANGELOG), so scenarios are the way in.
#include "sunburn.h"

namespace anims {
namespace {
struct AnimEntry { uint32_t hash; uint8_t group; const char* name; };
#include "animations_data.inc"
const int kCount = int(sizeof(kAnims) / sizeof(kAnims[0]));
const int kGroupCount = int(sizeof(kGroups) / sizeof(kGroups[0]));

int g_groupMenu = -1, g_group = 0, g_searchMenu = -1, g_goonerMenu = -1;
int g_target = 0;   // 0 you, 1 nearest ped, 2 everyone nearby
int g_method = 0;   // 0 in place, 1 at your position
bool g_enter = true;
uint32_t g_last = 0;
std::string g_lastName;
const std::vector<std::string> kTargets = {"You", "Nearest Ped", "Everyone Nearby"};
const std::vector<std::string> kMethods = {"In Place", "At Your Position"};

// A curated "Gooner Dances" list: the provocative twerk / sexy / cringe / drunk dances (and flirty) straight
// from the scenario set, gathered into one category so they're easy to reach. Scenario hashes are real and play.
const struct { uint32_t hash; const char* name; } kGooner[] = {
    {0x08F52994u, "Flirty (Female)"},
    {0x270C0D05u, "Lean Booth Dance Twerk (Female)"},
    {0xA7E4AEB4u, "Lean Railing Dance Twerk (Female)"},
    {0x56F2737Au, "Lean Railing Front Dance Sexy (Female)"},
    {0xBEB35F78u, "Lean Stage Dance Twerk (Female)"},
    {0x49BEC0A6u, "Stand Dance Drunk Med (Female)"},
    {0xEC6DDEF7u, "Stand Dance Hiphop Cringe Med (Male)"},
    {0xCB4A4E11u, "Stand Dance Hiphop Sexy High (Female) #1"},
    {0x8577605Bu, "Stand Dance Hiphop Sexy High (Female) #2"},
    {0x07A03705u, "Stand Dance Hiphop Sexy Low (Female, Male)"},
    {0x1A94DC17u, "Stand Dance Hiphop Sexy Max (Female)"},
    {0x332BA4D4u, "Stand Dance Hiphop Sexy Med (Female)"},
    {0xD6B091A2u, "Stand Dance Latin Sexy Cellphone High (Female) #1"},
    {0x214E873Du, "Stand Dance Latin Sexy Cellphone High (Female) #2"},
    {0x56700DD7u, "Stand Dance Latin Sexy Cellphone Low (Female)"},
    {0x110F689Au, "Stand Dance Latin Sexy Drink Low (Female)"},
    {0x53C30AFBu, "Stand Dance Latin Sexy Hands in Air High (Female)"},
    {0x1A2F6C3Cu, "Stand Dance Latin Sexy High (Female, Male) #1"},
    {0x92CC5281u, "Stand Dance Latin Sexy High (Female, Male) #2"},
    {0xC698A304u, "Stand Dance Latin Sexy Low (Female, Male)"},
    {0xD5B73992u, "Stand Dance Rock Sexy High (Female, Male)"},
    {0x183B34EEu, "Stand Dance Rock Sexy Low (Female, Male)"},
    {0xEF048FFDu, "Stand Dance Rock Sexy Max (Female, Male)"},
    {0x777E1C7Eu, "Stand Dance Rock Sexy Med (Female, Male)"},
    {0x2C16D55Cu, "Stand Dance Sexy Waiting Dancer (Female)"},
    {0x92372543u, "Stand Dance Techno Cringe High (Male) #1"},
    {0x4E6FC46Bu, "Stand Dance Techno Cringe High (Male) #2"},
    {0x554C8154u, "Stand Dance Techno Cringe Max (Male)"},
    {0x9C030B20u, "Stand Dance Techno Cringe Med (Male)"},
    {0xEB184842u, "Stand Dance Techno Sexy High (Female) #1"},
    {0x59CD7CA6u, "Stand Dance Techno Sexy High (Female) #2"},
    {0x05FC4868u, "Stand Dance Techno Sexy Low (Female, Male)"},
    {0xD447AFE4u, "Stand Dance Techno Sexy Max (Female)"},
    {0x84B11560u, "Stand Dance Techno Sexy Med (Female)"},
    {0xF9532E23u, "Stand Dance Twerk (Female)"},
};

void playOn(const Ped& p, uint32_t h) {
    if (!game::exists(p)) return;
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    if (g_method == 0) {
        TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, h, -1, g_enter ? TRUE : FALSE, 0, -1.0f, FALSE);
    } else {
        Vector3 c = game::coords(p);
        TASK::TASK_START_SCENARIO_AT_POSITION(p, h, c, game::heading(p), -1, FALSE, TRUE, 0, -1.0f, FALSE);
    }
}

std::vector<Ped> targets() {
    std::vector<Ped> out;
    Ped me = game::me();
    if (g_target == 0) out.push_back(me);
    else {
        std::vector<Ped> around = game::nearbyPeds(25.f, 32);
        for (const Ped& p : around) {
            if (p == me || !PED::IS_PED_HUMAN(p)) continue;
            out.push_back(p);
            if (g_target == 1) break;
        }
        if (out.empty()) util::notify("No peds nearby");
    }
    return out;
}

void play(uint32_t h, const std::string& name) {
    g_last = h;
    g_lastName = name;
    for (const Ped& p : targets()) playOn(p, h);
}

void stop() {
    Ped me = game::me();
    if (g_target == 0) TASK::CLEAR_PED_TASKS(me, TRUE, FALSE);
    else
        for (const Ped& p : game::nearbyPeds(25.f, 32))
            if (p != me) TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
}

void addItems(ui::Menu& m, int group, const std::string& filter) {
    const std::string f = util::lower(filter);
    for (int i = 0; i < kCount; ++i) {
        const AnimEntry& a = kAnims[i];
        if (group >= 0 && a.group != group) continue;
        if (!f.empty() && util::lower(a.name).find(f) == std::string::npos &&
            util::lower(kGroups[a.group]).find(f) == std::string::npos)
            continue;
        const uint32_t h = a.hash;
        const std::string name = a.name;
        m.action(name, util::fmt("%s. Scenario 0x%08X.", kGroups[a.group], h), [h, name] { play(h, name); })
            .val([h] { return std::string(h == g_last ? "Playing" : ""); });
    }
}

void search(int menuId) {
    ui::textInput("Search animations (e.g. dance, smoke, sit, phone):", ui::get(menuId).filter, [menuId](const std::string& s) {
        ui::get(menuId).filter = s;
        ui::refresh();
    });
}
}  // namespace

int buildMenu() {
    int id = ui::create("Animations", "animations");
    g_groupMenu = ui::create("Animations", "anim_group");
    g_searchMenu = ui::create("Search Animations", "anim_search");
    g_goonerMenu = ui::create("Gooner Dances", "anim_gooner");

    ui::get(id).rebuild = [](ui::Menu& m) {
        m.action("Stop Animation", "End the current animation (on whoever \"Play On\" points at).", [] { stop(); });
        m.list("Play On", &g_target, kTargets, "Who plays the animation you pick.");
        m.list("Method", &g_method, kMethods, "In place plays where they stand; At Your Position anchors the scenario there.");
        m.toggle("Enter Animation", &g_enter, "Play the scenario's intro (sitting down, lighting up...) instead of snapping into it.");
        m.action("Replay Last", "Play the last animation again.", [] {
            if (!g_last) return util::notify("Nothing played yet");
            play(g_last, g_lastName);
        }).val([] { return g_lastName.empty() ? std::string("-") : g_lastName; });
        m.action("Random Animation", "Something different every time (people animations only).", [] {
            int tries = 0, i;
            do { i = rand() % kCount; } while (std::string(kGroups[kAnims[i].group]) == "Animals" && ++tries < 50);
            play(kAnims[i].hash, kAnims[i].name);
            util::notify("%s", kAnims[i].name);
        });
        m.link("Search All Animations", g_searchMenu, "Find an animation by name: dance, smoke, sit, lean, phone, workout...");
        for (int g = 0; g < kGroupCount; ++g) {
            int n = 0;
            for (int i = 0; i < kCount; ++i) n += kAnims[i].group == g;
            if (!n) continue;
            const int gi = g;
            m.link(kGroups[g], g_groupMenu, util::fmt("%d animations.", n), [gi] { g_group = gi; ui::get(g_groupMenu).filter.clear(); })
                .val([n] { return util::fmt("%d", n); });
        }
        {
            const int n = int(sizeof(kGooner) / sizeof(kGooner[0]));
            m.link("Gooner Dances", g_goonerMenu, util::fmt("The twerks and sexy dances. %d animations.", n))
                .val([n] { return util::fmt("%d", n); });
        }
        m.info("Animations", "Scenario animation sets in the game's data (people and animals).", [] { return util::fmt("%d", kCount); });
    };
    ui::get(g_groupMenu).rebuild = [](ui::Menu& m) {
        if (g_group < 0 || g_group >= kGroupCount) return;
        m.title = kGroups[g_group];
        m.action("Stop Animation", "End the current animation.", [] { stop(); });
        m.action("Search in " + m.title, "Filter by name.", [] { search(ui::currentMenu()); });
        if (!m.filter.empty()) m.action("Clear Search", "Show the whole group.", [] { ui::get(ui::currentMenu()).filter.clear(); ui::refresh(); });
        addItems(m, g_group, m.filter);
    };
    ui::get(g_searchMenu).rebuild = [](ui::Menu& m) {
        m.action("Search...", "Type part of a name.", [] { search(g_searchMenu); })
            .val([] { return ui::get(g_searchMenu).filter.empty() ? std::string("(type)") : "\"" + ui::get(g_searchMenu).filter + "\""; });
        m.action("Stop Animation", "End the current animation.", [] { stop(); });
        if (ui::get(g_searchMenu).filter.empty()) return;
        addItems(m, -1, m.filter);
    };
    ui::get(g_goonerMenu).rebuild = [](ui::Menu& m) {
        m.title = "Gooner Dances";
        m.action("Stop Animation", "End the current animation.", [] { stop(); });
        for (const auto& g : kGooner) {
            const uint32_t h = g.hash;
            const std::string name = g.name;
            m.action(name, util::fmt("Gooner Dances. Scenario 0x%08X.", h), [h, name] { play(h, name); })
                .val([h] { return std::string(h == g_last ? "Playing" : ""); });
        }
    };
    return id;
}

}  // namespace anims
