// SunBurn - vehicle tracker jam / removal through the game's own code (build 1.0.2.1).
//
// The script side (SET_VEHICLE_INFLUENCES_WANTED_LEVEL + SET_VEHICLE_IS_STOLEN) only silences the wanted
// ping, which is all the Standard (yellow) tracker does. The Advanced/Military (red) tracker is a physical
// CVehicleTrackerComponent with its own flags + countdown timestamp; only touching that component stops it.
//
// Offsets come from Menyoo DX12 v3.1.2's rvas.json for this exact build (clear_bounty_global in the same file
// matches bounty.cpp, so the build line is consistent). Build-gated + SEH-guarded like bounty.cpp.
#include "sunburn.h"

#include <cstring>

namespace trackers {

#if defined(_WIN32) && defined(_MSC_VER)
namespace {

constexpr uint32_t kImageSize = 0x0B06D000u;

constexpr uint64_t kEntityResolveRva  = 0x007BA630;  // entity* (const guid16*)
constexpr uint64_t kVehicleResolveRva = 0x00D35050;  // CVehicle* (const guid16*)
constexpr uint64_t kGetTrackerCompRva = 0x04fc0920;  // CVehicleTrackerComponent* (uint32 ecs handle)
constexpr uint64_t kGetModByCatRva    = 0x01244dc0;  // uint32* (uint32* out, uint32 ecs, uint32 cat hash)
constexpr uint64_t kRemoveModItemRva  = 0x04aa5360;  // void (ScriptHandle*, uint32 item hash)
constexpr uint64_t kGetScriptHandleRva= 0x02a6520;   // void (entity*, ScriptHandle*, uint32 mode=2)

constexpr uint32_t kEntIdOff         = 0x9c;         // ECS entity id inside CEntity
constexpr uint32_t kTrackerCatHash   = 0x8c570222;   // "Tracker" mod category
constexpr uint32_t kTrackerFlagsOff  = 0x168;        // CVehicleTrackerComponent flags byte
constexpr uint32_t kTrackerTimerOff  = 0x160;        // CVehicleTrackerComponent countdown timestamp (u32)

using ResolveFn = uint64_t(__fastcall*)(const void*);
using GetCompFn = uint64_t(__fastcall*)(uint32_t);
using GetModByCatFn = uint32_t*(__fastcall*)(uint32_t*, uint32_t, uint32_t);
using GetScriptHandleFn = void(__fastcall*)(uint64_t, void*, uint32_t);
using RemoveModItemFn = void(__fastcall*)(const void*, uint32_t);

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
bool writeByte(uint64_t p, uint8_t v) {
    if (!readable(p, 1)) return false;
    __try {
        memcpy(reinterpret_cast<void*>(p), &v, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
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
    for (uint64_t rva : {kGetTrackerCompRva, kGetModByCatRva, kRemoveModItemRva, kGetScriptHandleRva})
        if (!executable(rva)) return false;
    g_state = 1;
    return true;
}

uint64_t resolve(uint64_t rva, uint64_t a, uint64_t b) {
    alignas(16) uint64_t guid[2] = {a, b};
    __try {
        return reinterpret_cast<ResolveFn>(g_base + rva)(guid);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// Set TRACKER_BLOCKED (0x40) and clear the active-countdown bit (0x10) + zero the timestamp, leaving every
// other bit intact. Mirrors Menyoo's compute_disabled_tracker_flags / Layer 2.
bool jamTrackerComp(uint32_t ecs) {
    uint64_t comp = 0;
    __try {
        comp = reinterpret_cast<GetCompFn>(g_base + kGetTrackerCompRva)(ecs);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        comp = 0;
    }
    if (comp <= 0x10000) return false;

    uint8_t flags = 0;
    if (!peek(comp + kTrackerFlagsOff, &flags, 1)) return false;
    uint8_t next = static_cast<uint8_t>((flags | 0x40) & ~0x10);
    writeByte(comp + kTrackerFlagsOff, next);

    uint32_t ts = 0;
    if (peek(comp + kTrackerTimerOff, &ts, 4) && ts != 0) write32(comp + kTrackerTimerOff, 0u);
    return true;
}

}  // namespace

Result disable(const Entity& veh) {
    Result r;
    if (!check()) return r;
    r.supported = true;

    uint64_t car = resolve(kVehicleResolveRva, veh.a, veh.b);
    if (!car) car = resolve(kEntityResolveRva, veh.a, veh.b);
    if (car <= 0x10000) return r;

    uint32_t ecs = 0;
    if (!peek(car + kEntIdOff, &ecs, 4) || !ecs) return r;

    // Layer 2: jam CVehicleTrackerComponent (the red-tracker fix).
    r.jammed = jamTrackerComp(ecs);

    // Layer 1: actually uninstall the installed tracker mod item (clears SECURITY/TRACKER, makes it sellable).
    uint32_t modHash = 0;
    __try {
        reinterpret_cast<GetModByCatFn>(g_base + kGetModByCatRva)(&modHash, ecs, kTrackerCatHash);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        modHash = 0;
    }
    r.modHash = modHash;
    if (modHash != 0) {
        alignas(16) uint64_t handle[2] = {0, 0};
        __try {
            reinterpret_cast<GetScriptHandleFn>(g_base + kGetScriptHandleRva)(car, &handle[0], 2);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            handle[0] = handle[1] = 0;
        }
        if (handle[0] || handle[1]) {
            __try {
                reinterpret_cast<RemoveModItemFn>(g_base + kRemoveModItemRva)(&handle[0], modHash);
                r.removedMod = true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                r.removedMod = false;
            }
        }
    }
    return r;
}

#else  // the simulator, and builds that aren't MSVC
Result disable(const Entity&) { return Result{}; }
#endif

}  // namespace trackers
