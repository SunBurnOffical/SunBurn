// SunBurn - World controls, Time & Weather, Mission.
#include "sunburn.h"

namespace world {
namespace {
// ---- world ----
bool g_freeze = false, g_riot = false, g_riotPlayer = false, g_flee = false, g_noCops = false, g_keepClear = false;
bool g_spareMission = true;
int g_traffic = 4, g_peds = 4, g_gravity = 0, g_clearR = 1, g_clearWhat = 0;
const float kDensity[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
const char* const kDensityNames[] = {"None", "x0.25", "x0.5", "x0.75", "Normal", "x1.5", "x2"};
const float kClearR[] = {25.f, 50.f, 100.f, 250.f};
const char* const kClearNames[] = {"25 m", "50 m", "100 m", "250 m"};
const char* const kClearWhatNames[] = {"Everything", "Items", "Peds", "Vehicles"};
const char* const kGravity[] = {"Normal", "Low", "Very Low", "None"};
const float kGravityScale[] = {1.0f, 0.5f, 0.25f, 0.0f};  // 1.0 = normal, 0.25 = Moon, 0 = none
// World Gravity: the physics pool (vehicles, peds that ragdoll, props, dropped items). The player character on foot
// runs on a character controller that ignores this pool, so it only reaches entities, which is what this covers.
constexpr uint64_t kWorldGravityScaleRva = 0x06c31090ull;   // global world gravity scale (float)
constexpr uint64_t kSetWorldGravityRva   = 0x01ca5040ull;   // CPhysics::SetGravityScale(f32): updates the global AND the whole physics pool
void applyGravity() {
    const uint64_t b = (uint64_t)getGameBase();
    if (!b) return;
    const float s = kGravityScale[g_gravity >= 0 && g_gravity < (int)(sizeof kGravityScale / sizeof *kGravityScale) ? g_gravity : 0];
    // Menyoo's approach: calling CPhysics::SetGravityScale is what actually makes physics objects respond
    // (a lone write to the global scale float does nothing in the pool). Fall back to the float write if the call faults.
    bool called = false;
    __try {
        using SetG = void(__cdecl*)(float);
        reinterpret_cast<SetG>(b + kSetWorldGravityRva)(s);
        called = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { called = false; }
    if (!called) __try { memcpy((void*)(b + kWorldGravityScaleRva), &s, 4); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// CLEAR_AREA takes (position, radius, flags) as in RDR2, whose known flag names include PROJECTILES 0x1,
// BROADCAST 0x80000 and AMBIENT_POPULATION 0x100000. Up to 0.9.0 SunBurn passed 0, and Clear Area did nothing
// visible in game. 0x0B5C0583 is the value gta6master (MIT) passes, taken from a reference trainer; it carries
// the ambient population and projectile bits. Not yet confirmed in game here: the sweep below does the work
// either way, with the deletion SunBurn's spawner already uses (tested).
constexpr int kClearAreaFlags = 0x0B5C0583;
std::vector<Entity> g_frozen;
std::vector<Ped> g_rioters;
double g_nextFreeze = 0, g_nextRiot = 0, g_nextKeepClear = 0;

// ---- what is around you ----
// GTA VI's nearby lists are short (yours holds about 16 entries), so a wide area is found the way Visuals finds it:
// your list, then the lists of up to `hops` peds found, then the people in the vehicles found. Every entry is
// checked to exist and to be within r of you.
struct Area {
    std::vector<Ped> peds;
    std::vector<Vehicle> vehs;
};

template <typename T>
void addOnce(std::vector<T>& v, const T& e, size_t cap) {
    if (!e.valid() || v.size() >= cap) return;
    for (const T& o : v)
        if (o == e) return;
    v.push_back(e);
}

int hopsFor(float r) { return r <= 30.f ? 4 : r <= 60.f ? 10 : r <= 120.f ? 20 : 40; }

Area gather(float r, size_t cap, int hops) {
    Area a;
    const Ped me = game::me();
    if (!game::exists(me)) return a;
    const Vector3 c = game::coords(me);
    const Vehicle mine = game::vehicle();
    auto within = [&](const Entity& e) { return game::exists(e) && game::dist(game::coords(e), c) <= r; };
    auto addPed = [&](const Ped& p) {
        if (p.valid() && p != me && within(p) && !PED::IS_PED_A_PLAYER(p)) addOnce(a.peds, p, cap);
    };
    auto addVeh = [&](const Vehicle& v) {
        if (v.valid() && v != mine && within(v)) addOnce(a.vehs, v, cap);
    };
    for (const Ped& p : game::nearbyPeds(r, int(cap))) addOnce(a.peds, p, cap);
    for (const Vehicle& v : game::nearbyVehicles(r, int(cap))) addOnce(a.vehs, v, cap);
    for (size_t i = 0; i < a.peds.size() && hops > 0 && a.peds.size() < cap; ++i, --hops) {
        const Ped src = a.peds[i];
        if (!game::exists(src)) continue;
        for (const Ped& p : game::pedsNear(src, 64)) addPed(p);
        for (const Vehicle& v : game::vehiclesNear(src, 32)) addVeh(v);
    }
    // Drivers and passengers: the nearby lists don't always carry the people in vehicles (seats -1..2, as Visuals).
    for (const Vehicle& v : a.vehs)
        for (int seat = -1; seat < 3; ++seat) addPed(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat));
    return a;
}

bool inVehicle(const Ped& p, const Vehicle& v) {
    if (!p.valid() || !game::exists(v)) return false;
    for (int seat = -1; seat < 3; ++seat)
        if (Entity(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat)) == p) return true;
    return false;
}

// Left alone by Clear Area, Freeze and Riot: you, your story character while you are another ped (hidden under
// you), your bodyguards and anyone riding with you.
bool yours(const Ped& p, const Vehicle& mine) {
    return p == game::me() || p == game::basePed() || PED::IS_PED_A_PLAYER(p) || bodyguards::isBodyguard(p) ||
           (mine.valid() && inVehicle(p, mine));
}

// A story mission's own character or vehicle. IS_ENTITY_A_MISSION_ENTITY can't tell: in game (2026-12-06) it was
// true for all 18 ordinary peds and vehicles around you, so GTA VI's ambient population is script-owned, and the
// game's CLEAR_AREA spared them all too. The population type tells: GTA V's ePopulationType has 7 = mission and
// 1-5 = the random kinds (permanent, parked, patrol, scenario, ambient). What SunBurn spawned is never one.
constexpr uint32_t kPopMission = 7;
bool storyMission(const Entity& e) {
    return g_spareMission && !game::spawnedBySunBurn(e) && ENTITY::GET_ENTITY_POPULATION_TYPE(e) == kPopMission;
}

// For the log: how many of each population type, and how many say "mission entity" (one line per Clear Area).
std::string census(const std::vector<Entity>& all) {
    int types[16] = {}, other = 0, mission = 0, ours = 0;
    for (const Entity& e : all) {
        if (!game::exists(e)) continue;
        const uint32_t t = ENTITY::GET_ENTITY_POPULATION_TYPE(e);
        if (t < 16) ++types[t]; else ++other;
        mission += ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) ? 1 : 0;
        ours += game::spawnedBySunBurn(e) ? 1 : 0;
    }
    std::string s = "population types";
    for (int t = 0; t < 16; ++t)
        if (types[t]) s += util::fmt(" %d:%d", t, types[t]);
    if (other) s += util::fmt(" other:%d", other);
    return s + util::fmt(", mission-entity flag %d, SunBurn's %d", mission, ours);
}

// ---- Clear Area ----
// Kept: you and yours (above), your current and last vehicle and, with Spare Story Missions on, a story mission's
// own peds and vehicles (storyMission). What you spawned with SunBurn goes too. A vehicle carrying a kept ped is
// kept with it.
struct Cleared {
    int peds = 0, vehs = 0, drops = 0, kept = 0;
};

Cleared clearArea(float r, int what, int hops, bool log = false) {
    Cleared out;
    const Ped me = game::me();
    if (!game::exists(me)) return out;
    const Vector3 c = game::coords(me);
    const Vehicle mine = game::vehicle();
    const Vehicle last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    const bool clearPeds = (what == 0 || what == 2);   // Everything / Peds
    const bool clearVehs = (what == 0 || what == 3);   // Everything / Vehicles
    const bool clearDrops = (what == 0 || what == 1);  // Everything / Items
    // Found before the game's own clear, so what it removes is counted too.
    Area a = gather(r, 400, hops);
    if (log) {
        std::vector<Entity> all(a.peds.begin(), a.peds.end());
        all.insert(all.end(), a.vehs.begin(), a.vehs.end());
        util::log("world: clear %.0f m found %d peds, %d vehicles; %s", r, int(a.peds.size()), int(a.vehs.size()), census(all).c_str());
    }

    if (what == 0 && ui::settings.experimental) {
        MISC::CLEAR_AREA(c, r, kClearAreaFlags);
        FIRE::STOP_FIRE_IN_RANGE(c, r);
        GRAPHICS::REMOVE_DECALS_IN_RANGE(c, r);
    }

    auto keptPed = [&](const Ped& p) { return yours(p, mine) || storyMission(p); };
    std::vector<Vehicle> keptVehs;
    for (Vehicle v : a.vehs) {
        if (!game::exists(v)) continue;
        bool keep = v == mine || v == last || storyMission(v);
        for (int seat = -1; seat < 3 && !keep; ++seat) {
            const Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
            keep = occ.valid() && game::exists(occ) && keptPed(occ);
        }
        if (keep) keptVehs.push_back(v);
    }
    auto inKeptVehicle = [&](const Ped& p) {
        for (const Vehicle& v : keptVehs)
            if (inVehicle(p, v)) return true;
        return false;
    };

    if (clearPeds)
        for (Ped p : a.peds) {
            if (!game::exists(p)) { ++out.peds; continue; }  // the game's clear took it
            if (keptPed(p) || inKeptVehicle(p)) { ++out.kept; continue; }
            if (game::deleteEntity(p)) ++out.peds;
        }
    if (clearVehs)
        for (Vehicle v : a.vehs) {
            if (!game::exists(v)) { ++out.vehs; continue; }
            if (std::find(keptVehs.begin(), keptVehs.end(), v) != keptVehs.end()) { ++out.kept; continue; }
            // Its driver and passengers go with it (none of them is kept, or the vehicle would be), so nobody is
            // left standing in the road.
            for (int seat = -1; seat < 3; ++seat) {
                Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
                if (occ.valid() && game::exists(occ) && !PED::IS_PED_A_PLAYER(occ)) game::deleteEntity(occ);
            }
            if (game::deleteEntity(v)) ++out.vehs;
        }
    g_frozen.erase(std::remove_if(g_frozen.begin(), g_frozen.end(), [](const Entity& e) { return !game::exists(e); }), g_frozen.end());
    g_rioters.erase(std::remove_if(g_rioters.begin(), g_rioters.end(), [](const Ped& e) { return !game::exists(e); }), g_rioters.end());
    if (clearDrops) out.drops = drop::clear();  // take away the pickups SunBurn has dropped
    return out;
}

void clearNow() {
    const Cleared c = clearArea(kClearR[g_clearR], g_clearWhat, hopsFor(kClearR[g_clearR]), true);
    std::vector<std::string> bits;
    if (g_clearWhat == 0 || g_clearWhat == 2) bits.push_back(util::fmt("%d ped%s", c.peds, c.peds == 1 ? "" : "s"));  // Everything / Peds
    if (g_clearWhat == 0 || g_clearWhat == 3) bits.push_back(util::fmt("%d vehicle%s", c.vehs, c.vehs == 1 ? "" : "s"));  // Everything / Vehicles
    if (g_clearWhat == 0 || g_clearWhat == 1) bits.push_back(util::fmt("%d item%s", c.drops, c.drops == 1 ? "" : "s"));  // Everything / Items
    std::string body;
    for (size_t i = 0; i < bits.size(); ++i) body += (i ? ", " : "") + bits[i];
    if (c.kept) body += ", kept " + std::to_string(c.kept) + " (yours or story mission)";
    util::notify("Cleared %s: %s", kClearNames[g_clearR], body.empty() ? "nothing" : body.c_str());
    if (c.peds + c.vehs == 0 && c.kept > 0 && g_spareMission)
        util::notify("Everything here counts as a story mission's: switch off Spare Story Missions to clear it");
    util::log("world: clear %s (%s): %d peds, %d vehicles, %d drops removed, %d kept, game clear %s", kClearNames[g_clearR],
              kClearWhatNames[g_clearWhat], c.peds, c.vehs, c.drops, c.kept,
              g_clearWhat == 0 && ui::settings.experimental ? "on" : "off");
}

// ---- time & weather ----
float g_speed = 1.0f;
int g_speedPreset = 0;
const float kSpeeds[] = {1.0f, 0.5f, 0.25f, 0.1f};
const char* const kSpeedNames[] = {"1.0x (normal)", "0.5x", "0.25x", "0.1x"};
int g_hour = 12, g_minute = 0;
bool g_clockFrozen = false, g_holdWeather = false;
int g_weather = 0, g_rain = 0;
double g_nextWeather = 0;
// Weather now comes from the engine's live CWeather (g_Weather) slot array, discovered at runtime (the same
// approach Menyoo uses: read the CWeather struct, its slot-name hash array, then label each slot against the
// known meteorological vocabulary). Setting a slot writes the struct directly (prev/next type index + force lock)
// instead of guessing hashes for SET_WEATHER_TYPE, which silently no-ops on wrong names. If discovery fails we
// fall back to the native call.
constexpr uint64_t kWeatherStructRva    = 0x0ab45e80ull;  // g_Weather (CWeather)
constexpr uint64_t kWeatherTypesPtrOff  = 0x38ull;        // CWeather+0x38 = u64* slot array
constexpr uint64_t kWeatherSlotStride   = 0x38ull;        // each slot is 0x38 bytes
constexpr uint64_t kWeatherSlotHashOff  = 0x00ull;        // slot+0x00 = u32 name hash32
constexpr uint64_t kWeatherPrevTypeOff  = 0x310ull;       // CWeather+0x310 = i32 slot index (current)
constexpr uint64_t kWeatherNextTypeOff  = 0x314ull;       // CWeather+0x314 = i32 slot index (next)
constexpr uint64_t kWeatherInterpOff    = 0x318ull;       // CWeather+0x318 = f32 blend
constexpr uint64_t kWeatherForceLockOff = 0x350ull;       // CWeather+0x350 = u8 force lock
std::vector<uint32_t> g_weatherHashes;   // engine slot -> name hash
std::vector<std::string> g_weatherNames; // engine slot -> display name
bool g_weatherDiscovered = false;

static uint32_t wHash(const char* s) { return util::joaat(s); }
static const struct { const char* key; const char* name; } kWeatherVocab[] = {
    {"extrasunny","Extra Sunny"}, {"clear","Clear"}, {"sunny","Sunny"}, {"clouds","Clouds"},
    {"cloudy","Cloudy"}, {"partlycloudy","Partly Cloudy"}, {"mostlycloudy","Mostly Cloudy"}, {"overcast","Overcast"},
    {"smog","Smog"}, {"foggy","Foggy"}, {"fog","Fog"}, {"misty","Misty"}, {"mist","Mist"}, {"haze","Haze"}, {"hazy","Hazy"},
    {"drizzle","Drizzle"}, {"lightrain","Light Rain"}, {"rain","Rain"}, {"rainy","Rainy"}, {"heavyrain","Heavy Rain"},
    {"shower","Shower"}, {"thunder","Thunder"}, {"thunderstorm","Thunderstorm"}, {"storm","Storm"},
    {"tropicalstorm","Tropical Storm"}, {"hurricane","Hurricane"}, {"monsoon","Monsoon"}, {"downpour","Downpour"},
    {"highpressure","High Pressure"}, {"lowpressure","Low Pressure"}, {"windy","Windy"}, {"breezy","Breezy"},
    {"humid","Humid"}, {"neutral","Neutral"}, {"snow","Snow"}, {"lightsnow","Light Snow"}, {"blizzard","Blizzard"},
    {"hail","Hail"}, {"sleet","Sleet"}, {"sunnywindy","Sunny & Windy"}, {"tropical","Tropical"}, {"seafog","Sea Fog"},
};
std::vector<uint32_t> g_weatherVocabHashes;  // lazily filled, parallel to kWeatherVocab
const char* wVocabLabel(uint32_t h) {
    if (g_weatherVocabHashes.empty()) {
        for (auto& e : kWeatherVocab) g_weatherVocabHashes.push_back(wHash(e.key));
    }
    for (size_t i = 0; i < sizeof(kWeatherVocab) / sizeof(kWeatherVocab[0]); ++i)
        if (g_weatherVocabHashes[i] == h) return kWeatherVocab[i].name;
    return nullptr;
}
// SEH-guarded raw read, kept in its own tiny function: __try can't live next to C++ locals that need
// unwinding (std::vector temporaries in weatherDiscover), so all touching of raw game memory goes here.
static bool wRead(uint64_t addr, void* out, size_t n) {
    bool ok = false;
    __try { memcpy(out, (void*)addr, n); ok = true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; }
    return ok;
}
void weatherDiscover() {
    g_weatherHashes.clear(); g_weatherNames.clear(); g_weatherDiscovered = false;
    uint64_t base = (uint64_t)getGameBase();
    if (!base) return;
    uint64_t wb = base + kWeatherStructRva;
    uint32_t count = 0; uint64_t arr = 0;
    if (!wRead(wb, &count, 4) || !wRead(wb + kWeatherTypesPtrOff, &arr, 8)) return;
    if (count == 0 || count > 512 || arr < 0x10000) return;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t h = 0;
        wRead(arr + (uint64_t)i * kWeatherSlotStride + kWeatherSlotHashOff, &h, 4);
        g_weatherHashes.push_back(h);
        const char* lbl = h ? wVocabLabel(h) : nullptr;
        g_weatherNames.push_back(lbl ? lbl : util::fmt("Weather #%u", i));
    }
    g_weatherDiscovered = !g_weatherNames.empty();
}
std::vector<std::string> weatherNames() {
    if (g_weatherDiscovered) return g_weatherNames;
    return {"Sunny","Clear","High Pressure","Rain","Thunderstorm","Fog","Hurricane"};
}

void applyWeather() {
    const uint64_t base = (uint64_t)getGameBase();
    if (g_weatherDiscovered) {
        if (base && g_weather >= 0 && (size_t)g_weather < g_weatherHashes.size()) {
            uint64_t wb = base + kWeatherStructRva;
            int32_t id = g_weather; float zero = 0.f; uint8_t lock = 1;
            __try {
                memcpy((void*)(wb + kWeatherPrevTypeOff), &id, 4);
                memcpy((void*)(wb + kWeatherNextTypeOff), &id, 4);
                memcpy((void*)(wb + kWeatherInterpOff), &zero, 4);
                memcpy((void*)(wb + kWeatherForceLockOff), &lock, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
        }
        return;
    }
    static const char* fb[] = {"sunny","am_clear","highpressure","am_rain","am_thunderstorm","am_fog","am_hurricane"};
    const int i = g_weather >= 0 && g_weather < (int)(sizeof fb / sizeof *fb) ? g_weather : 0;
    MISC::SET_WEATHER_TYPE(util::joaat(fb[i]), TRUE, FALSE, TRUE, 0.0f, FALSE, FALSE);
}
void applyNormalWeather() {  // unlock + let the engine cycle on its own
    g_holdWeather = false;
    const uint64_t base = (uint64_t)getGameBase();
    if (base && g_weatherDiscovered) {
        uint8_t lock = 0;
        __try { memcpy((void*)(base + kWeatherStructRva + kWeatherForceLockOff), &lock, 1); }
        __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    MISC::CLEAR_WEATHER_TYPE_PERSIST();
}
const float kRain[] = {0.0f, 0.25f, 0.5f, 1.0f};
const char* const kRainNames[] = {"Off", "Light", "Medium", "Heavy"};

// ---- mission ----
double g_failArmed = 0;

void unfreezeAll() {
    for (Entity& e : g_frozen)
        if (game::exists(e)) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    g_frozen.clear();
}

void stopRiot() {
    for (Ped& p : g_rioters)
        if (game::exists(p)) {
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        }
    g_rioters.clear();
}

template <typename T>
std::vector<std::string> names(const T& arr) { return std::vector<std::string>(std::begin(arr), std::end(arr)); }
}  // namespace

void reset() {
    unfreezeAll();
    stopRiot();
    g_freeze = g_riot = g_flee = g_keepClear = false;
    g_traffic = g_peds = 4;  // the density natives are per frame: not calling them hands density back to the game
    if (g_noCops) { g_noCops = false; PED::SET_CREATE_RANDOM_COPS(TRUE); }
    if (g_gravity != 0) { g_gravity = 0; applyGravity(); }
    if (std::fabs(g_speed - 1.f) > 0.001f) { g_speed = 1.f; MISC::SET_TIME_SCALE(1.0f); }
}

int buildWorld() {
    int id = ui::create("World", "world");
    drop::rows(ui::get(id));
    ui::get(id)
        .list("Clear Radius", &g_clearR, names(kClearNames), "How far around you Clear Area and Keep Area Clear reach.")
        .list("Clear What", &g_clearWhat, names(kClearWhatNames),
              "Everything: peds, vehicles, dropped items, and (with Experimental Options on) the game's own area "
              "clear for fires, projectiles and debris. Items: the things you dropped with Drop Items. Peds: people "
              "only. Vehicles: vehicles and the people in them.")
        .action("Clear Area",
                "Removes the peds and vehicles around you, also the ones you spawned with SunBurn. Keeps you, your "
                "bodyguards, anyone riding with you and your current and last vehicle. The notification says how many "
                "went. New ones keep arriving: set the densities to None to keep it empty.",
                [] { clearNow(); })
        .toggle("Spare Story Missions", &g_spareMission,
                "Leaves a story mission's own characters and vehicles alone, so Clear Area can't break a mission. If "
                "Clear Area keeps everything, switch this off (and tell us: ViceHook.log has a 'world: clear' line).")
        .exp()
        .toggle("Keep Area Clear", &g_keepClear,
                "Clears the area again every 1.5 s while you move (same radius and keeps as Clear Area), silently.")
        .toggle("Freeze Traffic & Peds", &g_freeze,
                "Freezes every ped and vehicle around you (rescanned every second, 80 m). Switching it off unfreezes them all. "
                "Not your bodyguards or anyone in your vehicle.",
                [] { if (!g_freeze) unfreezeAll(); })
        .toggle("Riot Mode", &g_riot,
                "Arms the peds around you and sets them on each other (not your bodyguards). Off: they calm down (tasks cleared).",
                [] { if (!g_riot) stopRiot(); })
        .toggle("Riot Includes You", &g_riotPlayer, "Rioters may target you too.")
        .list("Traffic Density", &g_traffic, names(kDensityNames),
              "How many new cars the game creates (moving and parked), held every frame. Cars already there stay: use "
              "Clear Area. Above Normal the game may cap it.")
        .exp()
        .list("Pedestrian Density", &g_peds, names(kDensityNames),
              "How many new people the game creates (walking, ambient and scenario), held every frame. People already "
              "there stay: use Clear Area. Above Normal the game may cap it.")
        .exp()
        .toggle("Peds Flee From You", &g_flee, "Every ambient ped runs from you (held every frame).")
        .exp()
        .toggle("No Random Police", &g_noCops,
                "No ambient police are created (patrols). Police sent after a wanted level still come.",
                [] { PED::SET_CREATE_RANDOM_COPS(g_noCops ? FALSE : TRUE); })
        .exp()
        .list("Gravity", &g_gravity, names(kGravity),
              "Gravity for the physics pool: vehicles, ragdolled peds, props and dropped items. The player on foot isn't affected "
              "(it uses a character controller). 1.0 = Normal, 0.5 = Low, 0.25 = Moon, 0 = None, held every frame so the game can't revert it.", [] {});
    return id;
}

// Lab: `area R [FLAGS]` runs only the game's CLEAR_AREA with those flags (default SunBurn's) and logs how many of
// the peds and vehicles within R it removed, to settle which flags do what in game.
void labArea(float r, uint32_t flags) {
    const Ped me = game::me();
    if (!game::exists(me)) return util::log("lab: area: no player");
    Area a = gather(r, 400, hopsFor(r));
    std::vector<Entity> all(a.peds.begin(), a.peds.end());
    all.insert(all.end(), a.vehs.begin(), a.vehs.end());
    util::log("lab: area %.0f: %s", r, census(all).c_str());
    MISC::CLEAR_AREA(game::coords(me), r, int(flags));
    int peds = 0, vehs = 0;
    for (const Ped& p : a.peds) peds += !game::exists(p);
    for (const Vehicle& v : a.vehs) vehs += !game::exists(v);
    util::log("lab: area %.0f flags 0x%08X: %d of %d peds, %d of %d vehicles gone", r, flags, peds, int(a.peds.size()), vehs,
              int(a.vehs.size()));
}

int buildTime() {
    weatherDiscover();  // read the engine's live weather slot list once
    int id = ui::create("Time & Weather", "time_weather");
    ui::get(id)
        .list("Slow Motion Preset", &g_speedPreset, names(kSpeedNames), "Game speed presets.", [] { g_speed = kSpeeds[g_speedPreset]; })
        .real("Game Speed", &g_speed, 0.1f, 1.0f, 0.05f, "%.2fx", "Fine control of game speed (MISC::SET_TIME_SCALE, held every frame).")
        .integer("Time of Day", &g_hour, 0, 23, 1, "%02d:00", "Scrub the clock: the game follows as you scroll.",
                 [] { CLOCK::SET_CLOCK_TIME(g_hour, g_minute, 0, FALSE); })
        .integer("Minute", &g_minute, 0, 55, 5, ":%02d", "Fine-tune the minute.", [] { CLOCK::SET_CLOCK_TIME(g_hour, g_minute, 0, FALSE); })
        .action("Dawn 06:30", "Gentle sunrise light — warm low sun, long soft shadows (just after first light).", [] { g_hour = 6; g_minute = 30; CLOCK::SET_CLOCK_TIME(6, 30, 0, FALSE); }).exp()
        .action("Golden Hour 17:30", "Warm late-afternoon sun, long golden shadows — the classic shooting light.", [] { g_hour = 17; g_minute = 30; CLOCK::SET_CLOCK_TIME(17, 30, 0, FALSE); }).exp()
        .action("Morning 07:00", "", [] { g_hour = 7; g_minute = 0; CLOCK::SET_CLOCK_TIME(7, 0, 0, FALSE); })
        .action("Noon 12:00", "", [] { g_hour = 12; g_minute = 0; CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); })
        .action("Sunset 19:00", "", [] { g_hour = 19; g_minute = 0; CLOCK::SET_CLOCK_TIME(19, 0, 0, FALSE); })
        .action("Midnight 00:00", "", [] { g_hour = 0; g_minute = 0; CLOCK::SET_CLOCK_TIME(0, 0, 0, FALSE); })
        .toggle("Freeze Clock", &g_clockFrozen, "Stops time from passing.", [] { CLOCK::PAUSE_CLOCK(g_clockFrozen ? TRUE : FALSE, FALSE); })
        .list("Weather", &g_weather, weatherNames(), "Changes the weather as you scroll. The list is read live from the engine's weather slots.", [] { applyWeather(); })
        .toggle("Keep This Weather", &g_holdWeather, "Re-applies the weather every 5 s so the game can't change it.")
        .action("Back to Normal Weather", "Unlocks the weather and lets the game cycle on its own.", [] { applyNormalWeather(); })
        .list("Rain", &g_rain, names(kRainNames), "Rain intensity override.", [] { MISC::SET_RAIN(kRain[g_rain]); });
    return id;
}

int buildMission() {
    int id = ui::create("Mission", "mission");
    ui::get(id)
        .action("Force Mission Fail (Wasted)",
                "GTA VI has no mission-abort native, so this fails the active mission the way the game does: you get "
                "wasted (God Mode is switched off first) and the game's fail screen offers its retry / skip options. "
                "Press twice to confirm.",
                [] {
                    double t = util::now();
                    if (t > g_failArmed) {
                        g_failArmed = t + 3.0;
                        return util::notify("Press Force Mission Fail again within 3 s to confirm");
                    }
                    g_failArmed = 0;
                    player::State before = player::state();
                    player::state().god = false;
                    player::applyOffs(before);
                    ENTITY::SET_ENTITY_HEALTH(game::me(), 0, Entity{}, FALSE, FALSE);
                }).exp()
        .action("Abort Mission Directly",
                "Not possible yet: no mission, checkpoint or script-flow native has been identified in GTA VI 1.0.2.1. "
                "Force Mission Fail is the working route.", {}).na()
        .action("Skip to Next Checkpoint", "Not possible yet: no checkpoint native in this build.", {}).na();
    return id;
}

void tick(double now) {
    Ped me = game::me();
    if (!me.valid()) return;
    // Every frame. SET_TIME_SCALE is held while slowed (as ViceMenu does) and set back to 1.0 once.
    static bool s_slowed = false;
    if (std::fabs(g_speed - 1.f) > 0.001f) { MISC::SET_TIME_SCALE(g_speed); s_slowed = true; }
    else if (s_slowed) { MISC::SET_TIME_SCALE(1.0f); s_slowed = false; }

    // World Gravity is held every frame (Menyoo-style) so the engine can't revert it. Back to 1.0 once when set to Normal.
    static bool s_gravApplied = false;
    if (g_gravity != 0) { applyGravity(); s_gravApplied = true; }
    else if (s_gravApplied) { g_gravity = 0; applyGravity(); s_gravApplied = false; }

    if (g_traffic != 4) {
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_traffic]);
        VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_traffic]);
        VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_traffic]);
    }
    if (g_peds != 4) {
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_peds]);
        PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_peds]);
        PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[g_peds]);  // as gta6master holds it too
    }
    if (g_flee) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(me);
    static double s_nextCops = 0;  // a switch, not a per-frame native: held every 0.75 s in case a script turns it back
    if (g_noCops && now >= s_nextCops) { s_nextCops = now + 0.75; PED::SET_CREATE_RANDOM_COPS(FALSE); }
    if (g_keepClear && now >= g_nextKeepClear) {
        g_nextKeepClear = now + 1.5;
        clearArea(kClearR[g_clearR], g_clearWhat, std::max(2, hopsFor(kClearR[g_clearR]) / 2));  // lighter: it repeats
    }

    if (g_holdWeather && now >= g_nextWeather) { g_nextWeather = now + 5.0; applyWeather(); }

    // Freeze traffic & peds: once a second, freeze whatever is new around you.
    if (g_freeze && now >= g_nextFreeze) {
        g_nextFreeze = now + 1.0;
        auto add = [](const Entity& e) {
            for (const Entity& f : g_frozen) if (f == e) return;
            ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
            g_frozen.push_back(e);
        };
        const Area a = gather(80.f, 96, 8);
        const Vehicle mine = game::vehicle();
        for (const Ped& p : a.peds)
            if (!yours(p, mine) && !PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) add(p);
        for (const Vehicle& v : a.vehs) {
            bool carriesYours = false;
            for (int seat = -1; seat < 3 && !carriesYours; ++seat) {
                const Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
                carriesYours = occ.valid() && game::exists(occ) && yours(occ, mine);
            }
            if (!carriesYours) add(v);
        }
        g_frozen.erase(std::remove_if(g_frozen.begin(), g_frozen.end(), [](const Entity& e) { return !game::exists(e); }), g_frozen.end());
    }
    // Riot: every 2 s, arm new peds and point each idle one at a random neighbour.
    if (g_riot && now >= g_nextRiot) {
        g_nextRiot = now + 2.0;
        std::vector<Ped> crowd;
        const Vehicle mine = game::vehicle();
        for (const Ped& p : gather(60.f, 32, 6).peds)
            if (crowd.size() < 24 && !yours(p, mine)) crowd.push_back(p);
        for (size_t i = 0; i < crowd.size(); ++i) {
            Ped p = crowd[i];
            if (PED::IS_PED_DEAD_OR_DYING(p, TRUE)) continue;
            bool known = false;
            for (const Ped& r : g_rioters) known = known || r == p;
            if (!known) {
                game::giveWeaponSet(p, int(i % 3));
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
                g_rioters.push_back(p);
            }
            Ped target;
            if (g_riotPlayer && rand() % 4 == 0) target = me;
            else if (crowd.size() > 1) target = crowd[(i + 1 + size_t(rand()) % (crowd.size() - 1)) % crowd.size()];
            if (target.valid() && target != p && !PED::IS_PED_IN_COMBAT(p, target)) TASK::TASK_COMBAT_PED(p, target, 0, 0, 0, 0);
        }
        g_rioters.erase(std::remove_if(g_rioters.begin(), g_rioters.end(), [](const Ped& e) { return !game::exists(e); }), g_rioters.end());
    }
}

}  // namespace world
