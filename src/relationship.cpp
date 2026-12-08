// SunBurn - Relationship (the game's companion / romance tier).
//
// Ported from menyoo 3.x against this build's RVA table (menyoo-dx12-3.1.8 config/rvas.json). The
// Relationship manager is a single global object (unlike the two-per-protagonist criminal profile):
// dereference g_rel_temp_mgr (game+0x0a94b7a8) to get its pointer, then read/write the score, tier
// (0..3), "Frosty" (cold shoulder) and "Frozen" (held) flags from it. Writes go through the engine's
// dedicated set_* functions when they're present (the reliable path, like the temperament write),
// with direct offset writes as a fallback. Like the criminal profile, they're marshalled onto the
// game's script thread via jobs::post, and reads are SEH-guarded.
#include "sunburn.h"

namespace relationship {
namespace {
constexpr uint64_t kRelMgrPtrRva   = 0x0a94b7a8ull;  // u64*  -> Relationship manager
constexpr uint64_t kRelScoreOff    = 0x17cull;        // i32 relationship score (0..100)
constexpr uint64_t kRelTierOff     = 0x194ull;        // i32 tier (0..3)
constexpr uint64_t kRelFrostyOff   = 0x190ull;        // u8  "Frosty" (cold shoulder)
constexpr uint64_t kRelFrozenOff   = 0x191ull;        // u8  "Frozen" (held at current state)
constexpr uint64_t kRelMinFloorOff = 0x18cull;        // i32 floor (0)
constexpr uint64_t kRelMaxCapOff   = 0x188ull;        // i32 cap (100)
constexpr uint64_t kFnSetScore     = 0x02851bd0ull;   // void set_relationship_score(i32 score, u32)
constexpr uint64_t kFnSetTier      = 0x02853590ull;   // void set_relationship_tier(i32 tier)
constexpr uint64_t kFnSetFrosty    = 0x02851f70ull;   // void set_relationship_frosty()
constexpr uint64_t kFnSetFrozen    = 0x02852000ull;   // void set_relationship_frozen()
constexpr uint64_t kFnSetMinFloor  = 0x05f18420ull;   // void set_relationship_min_floor(i32)
constexpr uint64_t kFnSetMaxCap    = 0x05f18400ull;   // void set_relationship_max_cap(i32)

uint64_t g_base = 0;
int     g_state = 0;   // 0 unknown, 1 usable, -1 unusable
bool    g_checked = false;
bool    g_wantFrozen = false;
double  g_nextFrozen = 0;

bool relResolve() {
    if (g_checked) return g_state > 0;
    g_checked = true;
    g_base = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_base) return false;
    MEMORY_BASIC_INFORMATION mi;
    bool ok = VirtualQuery(reinterpret_cast<void*>(g_base + kRelMgrPtrRva), &mi, sizeof(mi)) &&
              mi.State == MEM_COMMIT && (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
    g_state = ok ? 1 : -1;
    return ok;
}

uint64_t relMgr() {
    if (!relResolve()) return 0;
    uint64_t mgr = 0;
    __try { memcpy(&mgr, reinterpret_cast<void*>(g_base + kRelMgrPtrRva), 8); }
    __except (EXCEPTION_EXECUTE_HANDLER) { mgr = 0; }
    return mgr > 0x10000 ? mgr : 0;
}

// ---------- live reads (SEH-guarded offset reads, safe on the UI fiber) ----------
int  relReadScore() { uint64_t m = relMgr(); int v = 0; if (m) __try { memcpy(&v, reinterpret_cast<void*>(m + kRelScoreOff), 4); } __except (EXCEPTION_EXECUTE_HANDLER) {} return v; }
int  relReadTier()  { uint64_t m = relMgr(); int v = 0; if (m) __try { memcpy(&v, reinterpret_cast<void*>(m + kRelTierOff), 4); } __except (EXCEPTION_EXECUTE_HANDLER) {} return v; }
bool relFrosty()    { uint64_t m = relMgr(); uint8_t v = 0; if (m) __try { memcpy(&v, reinterpret_cast<void*>(m + kRelFrostyOff), 1); } __except (EXCEPTION_EXECUTE_HANDLER) {} return v != 0; }
bool relFrozen()    { uint64_t m = relMgr(); uint8_t v = 0; if (m) __try { memcpy(&v, reinterpret_cast<void*>(m + kRelFrozenOff), 1); } __except (EXCEPTION_EXECUTE_HANDLER) {} return v != 0; }

void writeU8(uint64_t m, uint64_t off, uint8_t v) { __try { memcpy(reinterpret_cast<void*>(m + off), &v, 1); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
void write32(uint64_t m, uint64_t off, int32_t v) { __try { memcpy(reinterpret_cast<void*>(m + off), &v, 4); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
template <typename Fn> void tryCall(uint64_t rva, Fn fn) {
    if (g_base) __try { fn(reinterpret_cast<Fn*>(g_base + rva)); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

// mode 0 = Frosty; mode 1..4 = relationship level (tier = mode-1). Runs on the game script thread.
void apply(int mode) {
    if (!relResolve()) return;
    uint64_t mgr = relMgr();
    if (!mgr) return;
    if (mode == 0) {  // Frosty: cold shoulder, not held.
        writeU8(mgr, kRelFrozenOff, 0);
        tryCall(kFnSetFrosty, [](void* fn) { reinterpret_cast<void(__fastcall*)()>(fn)(); });
        if (relFrosty() == false) writeU8(mgr, kRelFrostyOff, 1);  // fallback if the function did nothing
        util::log("relationship: Frosty (score=%d tier=%d)", relReadScore(), relReadTier());
        util::notify("Relationship: Frosty");
        return;
    }
    const int tier = (mode - 1) & 3;
    writeU8(mgr, kRelFrostyOff, 0);
    writeU8(mgr, kRelFrozenOff, 0);
    // Unlock the range (floor 0 .. cap 100) like menyoo so the tier can move freely.
    tryCall(kFnSetMinFloor, [](void* fn) { reinterpret_cast<void(__fastcall*)(int32_t)>(fn)(0); });
    tryCall(kFnSetMaxCap,  [](void* fn) { reinterpret_cast<void(__fastcall*)(int32_t)>(fn)(100); });
    if (relReadTier() < 0 && relReadTier() > 3) { write32(mgr, kRelMinFloorOff, 0); write32(mgr, kRelMaxCapOff, 100); }
    // Score that lands the tier (menyoo's midpoint formula with the default 25/50/75 thresholds).
    const int t1 = 25, t2 = 50, t3 = 75;
    const int score = tier == 0 ? ((t1 / 2) >= 5 ? (t1 / 2) : 5)
                   : tier == 1 ? (((t1 + t2) / 2) >= 25 ? ((t1 + t2) / 2) : 25)
                   : tier == 2 ? (((t2 + t3) / 2) >= 55 ? ((t2 + t3) / 2) : 55)
                   : 100;
    tryCall(kFnSetTier, [tier](void* fn) { reinterpret_cast<void(__fastcall*)(int32_t)>(fn)(tier); });
    tryCall(kFnSetScore, [score](void* fn) { reinterpret_cast<void(__fastcall*)(int32_t, uint32_t)>(fn)(score, 0u); });
    // Direct fallbacks so the values always commit.
    if (relReadTier() != tier) write32(mgr, kRelTierOff, tier);
    if (relReadScore() != score) write32(mgr, kRelScoreOff, score);
    util::log("relationship: level %d (tier=%d score=%d)", mode, relReadTier(), relReadScore());
    util::notify("Relationship: level %d", mode);
}

const char* levelName(int tier) {
    switch (tier) {
        case 0: return "Level 1";
        case 1: return "Level 2";
        case 2: return "Level 3";
        default: return "Level 4";
    }
}
}  // namespace

void rows(ui::Menu& m) {
    // Live readout: current relationship level, score, and Frosty/Frozen status (refreshes each frame).
    m.info("Relationship", "Live companion relationship state for the current play.", [] {
        uint64_t mgr = relMgr();
        if (!mgr) return std::string("no relationship manager");
        std::string s = util::fmt("%s | Score %d", levelName(relReadTier()), relReadScore());
        if (relFrosty()) s += " | Frosty";
        if (g_wantFrozen || relFrozen()) s += " | Frozen";
        return s;
    });
    m.action("Frosty (cold shoulder)", "Turns on the cold-shoulder state. Press Select to apply.", []
        { jobs::post("Setting relationship", [] { apply(0); }); }).exp();
    for (int level = 1; level <= 4; ++level)
        m.action(util::fmt("Relationship: %s", levelName(level - 1)),
                 "Sets the companion relationship level. Written through the engine's relationship "
                 "manager for the current play. Press Select to apply.",
                 [level] { jobs::post("Setting relationship", [level] { apply(level); }); }).exp();
    m.toggle("Freeze Relationship (Frozen)", &g_wantFrozen,
             "Holds the relationship at its current level so it can't decay. Fires on change.", [] {
        if (uint64_t mgr = relMgr()) writeU8(mgr, kRelFrozenOff, g_wantFrozen ? 1 : 0);
    });
}

void tick(double now) {
    // Re-apply the hold every half second while on, because the game's scripts reset it.
    if (!g_wantFrozen || now < g_nextFrozen) return;
    g_nextFrozen = now + 0.5;
    if (uint64_t mgr = relMgr()) writeU8(mgr, kRelFrozenOff, 1);
}

}  // namespace relationship
