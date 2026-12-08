// SunBurn - "heat" / bounty clear through the game's own code (build 1.0.2.1).
//
// Clear Wanted Level and the script clear-crime native (0xDE5E897C76041647) clear the wanted level and the
// crime *score*, but the persistent red "bounty / regional heat" (the crimson badges and the red radar wash)
// is a separate state cleared only by the engine's own `clear_bounty_global`. Menyoo DX12 publishes that RVA
// (and the ped-config-flags accessor for PCF_HasBounty) in its v2.0.0 rvas.json for this exact build.
//
// Everything here is build-gated and SEH-guarded: a bad build or a fault leaves the heat up rather than
// crashing the game. Mirrors vehmods.cpp's guarded-read pattern.
#include "sunburn.h"

#include <cstring>

namespace bounty {

#if defined(_WIN32) && defined(_MSC_VER)
namespace {

constexpr uint32_t kImageSize = 0x0B06D000u;   // OptionalHeader.SizeOfImage for 1.0.2.1

constexpr uint64_t kClearBountyRva    = 0x2af50a0;  // void clear_bounty_global()
constexpr uint64_t kSetMaxWantedRva   = 0x0582f080;  // void set_max_wanted_level(u32) (also bumps max_wanted_points)
constexpr uint64_t kSetWantedRva      = 0x2367480;  // void set_wanted_level(CPed*, int, u8, u8, u8)
constexpr uint64_t kGetConfigFlagsRva = 0x4ef6280;  // CPedConfigFlagsComp* get_ped_config_flags_comp(uint32 ecs)
constexpr uint64_t kGetPedNetPlayerRva= 0x0e4f330;  // net player* get_ped_net_player(uint32 ecs, u8, u8)
constexpr uint64_t kGetWantedCompRva   = 0x0d01e10;  // comp* get_wanted_comp_ex(uint32 ent_id) (Menyoo)
constexpr uint64_t kLocalPlayerPedRva = 0xab56e38;  // CPed* g_localPlayerPed
constexpr uint64_t kMaxWantedLevelRva = 0x0a0206cc;  // u32 max wanted stars (global; 6-star must stay 6)
constexpr uint64_t kMaxWantedPointsRva = 0x0a0206c8;  // u32 max wanted points (score cap; set_max may not lift this)
constexpr uint64_t kWantedMaxPtsCapRva = 0x09e44cbc;  // u32 wanted-max-points cap (the source ceiling value)
constexpr uint64_t kWantedPtsForLevelRva = 0x009b1520;  // wanted points threshold per level (score->star table)
constexpr uint64_t kWantedLevelForPtsRva = 0x009b1490;  // level for points (the 0..5 score table CWanted::Update uses)
constexpr uint32_t kMinWantedFloorOff = 0xb224;     // net player min-wanted floor (red search-zone heat)
constexpr uint32_t kWantedScoreOff    = 0x5f28;     // CWanted wanted score (points); 6-star needs >= 17011
constexpr uint32_t kWantedLevelOff    = 0x5f2c;     // CWanted wanted level (set_wanted_level/GWPL; forced to 6)
constexpr uint32_t kWantedHudLevelOff = 0x5f30;     // CWanted HUD/display level (CWanted::Update keeps 0..5; 6 must be forced too)
constexpr uint32_t kSixStarScore      = 20000u;     // a wanted score comfortably inside the 6-star band (> 17011)
constexpr uint32_t kPedEntityIdOff    = 0x9c;       // ECS entity id inside CPed
constexpr uint32_t kConfigFlagsBase   = 0x10;       // base flags word0
constexpr uint32_t kConfigFlagsAlt    = 0x9c;       // override flags word0
constexpr uint32_t kPCFHasBounty      = 5;          // ePedScriptConfigFlags::PCF_HasBounty

using ClearBountyFn = void(__fastcall*)();
using SetMaxWantedFn = void(__fastcall*)(uint32_t);
using SetWantedFn = void(__fastcall*)(uint64_t, int, uint8_t, uint8_t, uint8_t);
using GetConfigFlagsFn = uint64_t(__fastcall*)(uint32_t);
using GetPedNetPlayerFn = uint64_t(__fastcall*)(uint32_t, uint8_t, uint8_t);
using GetWantedCompFn = uint64_t(__fastcall*)(uint32_t);

uint64_t g_base = 0;
int g_state = 0;

bool readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000)
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    return true;
}
bool peek(uint64_t p, void* out, size_t n) {
    if (!readable(p, n)) return false;
    memcpy(out, reinterpret_cast<const void*>(p), n);
    return true;
}
bool executable(uint64_t rva) {
    MEMORY_BASIC_INFORMATION mi;
    return VirtualQuery(reinterpret_cast<void*>(g_base + rva), &mi, sizeof(mi)) && mi.State == MEM_COMMIT &&
           (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
bool write32(uint64_t p, uint32_t v) {
    if (!readable(p, 4)) return false;
    __try {
        memcpy(reinterpret_cast<void*>(p), &v, 4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool check() {
    if (g_state) return g_state > 0;
    g_state = -1;
    g_base = reinterpret_cast<uint64_t>(getGameBase());
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!g_base || !peek(g_base + 0x3C, &pe, 4) || pe < 0x40 || pe > 0x1000 || !peek(g_base + pe + 8, &stamp, 4) ||
        !peek(g_base + pe + 0x18 + 0x38, &size, 4))
        return false;
    if (stamp != SUNBURN_GAME_BUILD || size != kImageSize) return false;
    for (uint64_t rva : {kClearBountyRva, kSetMaxWantedRva, kSetWantedRva, kGetConfigFlagsRva, kGetPedNetPlayerRva, kGetWantedCompRva})
        if (!executable(rva)) return false;
    g_state = 1;
    return true;
}

// Clear one ped-script-config flag bit in both the base and override word tables (mirrors Menyoo's
// set_ped_config_flag: word = flag >> 5, bit = 1 << (flag & 31)).
void clearConfigFlag(uint64_t comp, uint32_t flag) {
    const uint32_t wordOff = (flag >> 5) * 4;
    const uint32_t bit = 1u << (flag & 31);
    for (uint32_t off : {kConfigFlagsBase, kConfigFlagsAlt}) {
        uint64_t addr = comp + off + wordOff;
        uint32_t cur = 0;
        if (!peek(addr, &cur, 4)) continue;
        uint32_t next = cur & ~bit;
        __try {
            memcpy(reinterpret_cast<void*>(addr), &next, 4);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

}  // namespace

bool clear() {
    if (!check()) return false;

    // 0. Resolve the local ped + its ECS id first so we can snapshot the heat state before altering it.
    uint64_t ped = 0;
    if (!peek(g_base + kLocalPlayerPedRva, &ped, 8) || ped <= 0x10000) {
        util::log("bounty: no local player ped");
        return false;
    }
    uint32_t ecs = 0;
    const bool haveEcs = peek(ped + kPedEntityIdOff, &ecs, 4) && ecs != 0;

    // Snapshot the wanted component (score@0x5f28, level@0x5f2c, unknown neighbours) and the net player
    // (floor@0xb224) so the red-zone field can be identified from a live log.
    if (haveEcs) {
        uint64_t wc = 0;
        __try { wc = reinterpret_cast<GetWantedCompFn>(g_base + kGetWantedCompRva)(ecs); } __except (EXCEPTION_EXECUTE_HANDLER) { wc = 0; }
        if (wc > 0x10000) {
            uint32_t v[12];
            for (int i = 0; i < 12; i++) peek(wc + 0x5f10 + i * 4, &v[i], 4);
            util::log("bounty: wc=%llX [5f10..5f3c] %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X",
                      (unsigned long long)wc, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]);
        } else {
            util::log("bounty: get_wanted_comp_ex returned 0");
        }
        uint64_t np = 0;
        __try { np = reinterpret_cast<GetPedNetPlayerFn>(g_base + kGetPedNetPlayerRva)(ecs, 0, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { np = 0; }
        if (np > 0x10000) {
            uint32_t n[6];
            for (int i = 0; i < 6; i++) peek(np + 0xb214 + i * 4, &n[i], 4);
            util::log("bounty: np=%llX [b214..b228] %08X %08X %08X %08X %08X %08X",
                      (unsigned long long)np, n[0], n[1], n[2], n[3], n[4], n[5]);
        }
    }

    // 1. The engine's own global bounty/heat clear (the thing no script native reaches).
    __try {
        reinterpret_cast<ClearBountyFn>(g_base + kClearBountyRva)();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        util::log("bounty: clear_bounty_global faulted");
        return false;
    }

    // Clear PCF_HasBounty.
    if (haveEcs) {
        uint64_t comp = 0;
        __try {
            comp = reinterpret_cast<GetConfigFlagsFn>(g_base + kGetConfigFlagsRva)(ecs);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            comp = 0;
        }
        if (comp > 0x10000) clearConfigFlag(comp, kPCFHasBounty);
    }

    // The red search-zone "heat" is the net player's min-wanted floor ([net_player + 0xb224]); it keeps the
    // zone up after the stars drop. Zero it (Menyoo's "Capstone-verified min-wanted floor" note).
    if (haveEcs) {
        uint64_t np = 0;
        __try {
            np = reinterpret_cast<GetPedNetPlayerFn>(g_base + kGetPedNetPlayerRva)(ecs, 0, 0);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            np = 0;
        }
        if (np > 0x10000) {
            uint32_t floor = 0;
            peek(np + kMinWantedFloorOff, &floor, 4);
            write32(np + kMinWantedFloorOff, 0u);
            util::log("bounty: net-player min-wanted floor %u -> 0 (np %llX)", floor, (unsigned long long)np);
        } else {
            util::log("bounty: get_ped_net_player returned 0");
        }
    }

    // The engine's own clear (level 0 + clear-heat flag) rather than just the script native.
    __try {
        reinterpret_cast<SetWantedFn>(g_base + kSetWantedRva)(ped, 0, 1, 1, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        util::log("bounty: set_wanted_level faulted");
    }
    return true;
}

// True 6-star wanted (Menyoo's recipe): CWanted::Update only maps score -> level over a 0..5 table, so 6 has
// to be forced: unlock the cap via set_max_wanted_level(6) (which also bumps max_wanted_points), set the level
// through the engine, then write the level field directly. holdSixStar() re-writes just the field, so the
// caller's tick can keep 6 up the same way Menyoo's six-star lock does.
bool setWantedLevel(int stars) {
    if (!check()) return false;
    uint64_t ped = 0;
    if (!peek(g_base + kLocalPlayerPedRva, &ped, 8) || ped <= 0x10000) return false;
    uint32_t ecs = 0;
    const bool haveEcs = peek(ped + kPedEntityIdOff, &ecs, 4) && ecs != 0;

    if (stars >= 6) {
        __try {
            reinterpret_cast<SetMaxWantedFn>(g_base + kSetMaxWantedRva)(6);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            util::log("bounty: set_max_wanted_level faulted");
        }
        write32(g_base + kMaxWantedPointsRva, kSixStarScore);  // lift the score cap so points can reach 6-star
    }

    // set_wanted_level(6) clamps the wanted *score* to the 5-star ceiling (17010) rather than the 6-star band
    // (17011+), which is what made the HUD revert 6 -> 5. For 6 we skip it: player.cpp raises the score through
    // the normal VI_RAISE path instead, and here we only unlock the cap + force the level fields.
    if (stars < 6) {
        __try {
            reinterpret_cast<SetWantedFn>(g_base + kSetWantedRva)(ped, stars, stars == 0 ? 1 : 0, 1, 1);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            util::log("bounty: set_wanted_level(%d) faulted", stars);
            return false;
        }
    }

    if (stars >= 6 && haveEcs) {
        uint64_t wc = 0;
        __try {
            wc = reinterpret_cast<GetWantedCompFn>(g_base + kGetWantedCompRva)(ecs);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            wc = 0;
        }
        if (wc > 0x10000) {
            write32(wc + kWantedScoreOff, kSixStarScore);  // force points into the 6-star band
            // Keep the actual wanted *level* at 5: police dispatch/spawn only has a 0..5 table, so a
            // forced 6 spawns no cops. Force only the HUD display level to 6, so the screen shows six
            // stars while the game spawns police at the normal 5-star rate.
            write32(wc + kWantedLevelOff, 5u);
            write32(wc + kWantedHudLevelOff, 6u);
        }
    }

    if (stars >= 6) {  // diagnostic read-back
        uint32_t maxw = 0, maxp = 0, score = 0, lvl = 0, hud = 0;
        peek(g_base + kMaxWantedLevelRva, &maxw, 4);
        peek(g_base + kMaxWantedPointsRva, &maxp, 4);
        if (haveEcs) {
            uint64_t wc = 0;
            __try {
                wc = reinterpret_cast<GetWantedCompFn>(g_base + kGetWantedCompRva)(ecs);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                wc = 0;
            }
            if (wc > 0x10000) {
                peek(wc + kWantedScoreOff, &score, 4);
                peek(wc + kWantedLevelOff, &lvl, 4);
                peek(wc + kWantedHudLevelOff, &hud, 4);
            }
        }
        util::log("bounty: 6-star -> max_level=%u max_points=%u score=%u level=%u hud=%u", maxw, maxp, score, lvl, hud);
    }
    return true;
}

bool holdSixStar() {
    if (!check()) return false;
    uint64_t ped = 0;
    if (!peek(g_base + kLocalPlayerPedRva, &ped, 8) || ped <= 0x10000) return false;
    uint32_t ecs = 0;
    if (!peek(ped + kPedEntityIdOff, &ecs, 4) || ecs == 0) return false;

    // CWanted::Update recomputes the max cap, the score->level and both level fields from a 0..5 points table;
    // re-force all of them so the HUD can't clamp 6 back to 5.
    write32(g_base + kMaxWantedLevelRva, 6u);
    write32(g_base + kMaxWantedPointsRva, kSixStarScore);

    uint64_t wc = 0;
    __try {
        wc = reinterpret_cast<GetWantedCompFn>(g_base + kGetWantedCompRva)(ecs);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wc = 0;
    }
    if (wc > 0x10000) {
        write32(wc + kWantedScoreOff, kSixStarScore);
        // level stays at 5 so police dispatch/spawn keeps its 5-star spawn table (6 spawns no cops);
        // the HUD display level is forced to 6 so the screen still shows six stars.
        write32(wc + kWantedLevelOff, 5u);
        write32(wc + kWantedHudLevelOff, 6u);
    }
    return true;
}

#else  // the simulator, and builds that aren't MSVC
bool clear() { return false; }
bool setWantedLevel(int) { return false; }
bool holdSixStar() { return false; }
#endif

}  // namespace bounty
