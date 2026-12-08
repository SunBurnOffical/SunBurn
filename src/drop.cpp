// SunBurn - Drop Items: spawn a small world item just in front of the player, GTA-Online money-drop style.
//
// Item model names are real GTA VI (build 1.0.2.1) archetypes verified via the HexM objects index; SunBurn
// resolves each to the game's 64-bit ModelHash64 with util::modelKey (the same hash it uses to spawn vehicles
// and peds). The item is streamed in, then ViceHook spawns it as a world Object at ~2.2 m in front of the
// player and ~1 m up, so physics drop the prop to the ground for pickup. Done on the worker fiber (jobs::post).
#include "sunburn.h"

namespace drop {
namespace {
// The pickups SunBurn has spawned, so World > Clear Area can also take them away (and only them, not every
// prop in the world). Dead handles are pruned on clear.
std::vector<Object> g_drops;

struct Item {
    const char* menu;   // what the user sees in the menu
    const char* model;  // GTA VI archetype name
};
// The interactable loot/stash items all share the `prop_am_com_*` family (the money ones you confirmed pick
// up into the stash bag). Drugs use the `prop_am_com_drugs_*_bagged_01a` set, not the plain prop_am_pills_*.
const Item kItems[] = {
    {"Marked money (roll)",   "prop_am_com_cash_roll_pocket_01a"},
    {"Cash pile",             "prop_am_com_cash_pile_pocket_01a"},
    {"Money clip",            "prop_am_com_cash_clip_pocket_01b"},
    {"Cash envelope",         "prop_am_com_cash_envelope_pocket_01a"},
    {"Pills / Ecstasy",       "prop_am_com_drugs_pharma_bagged_01a"},
    {"Cocaine",               "prop_am_com_drugs_coke_bagged_01a"},
    {"Meth",                  "prop_am_com_drugs_meth_bagged_01a"},
    {"Weed",                  "prop_am_com_drugs_weed_bagged_01a"},
    {"Lean (syrup)",          "prop_am_com_drugs_lean_bagged_01a"},
};

void dropItem(const char* menuName, const char* modelName) {
    const uint64_t key = util::modelKey(modelName);
    if (!game::loadModel(key, 4000)) {
        util::notify("Drop failed: couldn't stream %s", modelName);
        return;
    }
    Ped p = game::me();
    if (!p.valid()) { util::notify("Drop failed: no player"); game::releaseModel(key); return; }
    // Money-drop style: ~2.2 m ahead of the player, on the ground. A raw player-relative z lands some item
    // models up at head height (they don't fall if the archetype is static), so probe the ground under the
    // drop point and sit the prop just above it so it settles on the floor.
    Vector3 pos = game::offset(p, 0.f, 2.2f, 0.f);
    float gz = 0.f;
    pos.z = game::groundZ(pos, &gz) ? (gz + 0.5f) : (pos.z + 0.5f);
    Object obj;  // Entity
    const bool ok = spawnObject(key, pos, &obj) != 0;
    if (ok && obj.valid()) {
        if (g_drops.size() < 256) g_drops.push_back(obj);
        // The item archetypes spawn static (they only fall once bumped), so force the physics body on so the
        // prop drops to the ground and settles right away, like the cash drops do.
        PHYSICS::ACTIVATE_PHYSICS(obj);
        OBJECT::_SET_OBJECT_KICKABLE(obj, TRUE);
    }
    util::log("drop: %s at (%.1f %.1f %.1f) ok=%d key=%016llX", modelName, pos.x, pos.y, pos.z, ok ? 1 : 0,
              (unsigned long long)key);
    game::releaseModel(key);
    util::notify(ok ? "Dropped %s in front of you" : "Drop failed: %s", ok ? menuName : modelName);
}
}  // namespace

// Remove every pickup SunBurn has dropped (World > Clear Area). Returns how many were taken away.
int clear() {
    int n = 0;
    // Freshly-dropped props are often physics-active for a moment, so DELETE_ENTITY alone returns false on the
    // first Clear (the old code read 0). Instead: claim each one, best-effort delete, then mark it as no longer
    // needed so the game collects it even while settling, and count every drop we were tracking.
    for (Object& o : g_drops) {
        if (!game::exists(o)) { ++n; continue; }  // already gone (picked up or left the sim)
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, TRUE, TRUE);
        game::deleteEntity(o);                                                     // best-effort instant
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&o));        // the game collects it now
        ++n;
    }
    g_drops.clear();
    return n;
}

void rows(ui::Menu& m) {
    for (const auto& it : kItems)
        m.action(it.menu, "Drops it ~2 m in front of you to pick up. Press Select to drop.", [it] {
            jobs::post("Dropping item", [=] { dropItem(it.menu, it.model); });
        }).exp();
}

}  // namespace drop
