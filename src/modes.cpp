// SunBurn - Modes & Cheats (simple, proven single-player cheats).
//
// Super Jump, Explosive Ammo, Fire Ammo and Explosive Melee use GTA's classic *reset-flag* system:
// writing the matching bit into the player info's per-frame reset flags (CPlayerInfo + 0x14) each
// tick, exactly as menyoo 3.x does. The player info pointer comes from the engine's get_player_info
// function (RVA from menyoo's table for this build). Drunk uses the SET_PED_DRUNKNESS native.
//
// All raw reads/writes are SEH-guarded and nothing is applied until the engine base is resolvable.
#include "sunburn.h"

namespace modes {
namespace {

constexpr uint64_t kLocalPlayerPedRva = 0x0ab56e38ull;  // u64* -> local CPed*
constexpr uint64_t kGetPlayerInfoRva  = 0x020a0320ull;  // u64 get_player_info(CPed*)
constexpr uint64_t kResetFlagsOff     = 0x14ull;        // CPlayerInfo + 0x14 = per-frame reset-flag byte

// Player info reset-flag bits (the game ORs these into effect when we set them each frame).
// Explosive and Fire Ammo are omitted on purpose: Weapons > Impact already covers explosive / incendiary rounds.
constexpr uint8_t kFlagExplosiveMelee= 0x04;
constexpr uint8_t kFlagSuperJump     = 0x08;

bool g_explMelee = false, g_superJump = false;
bool g_drunk = false;
float g_drunkStrength = 1.0f;

uint64_t g_base = 0;
bool g_resolved = false;

bool resolve() {
    if (g_resolved) return g_base != 0;
    g_resolved = true;
    g_base = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_base) return false;
    MEMORY_BASIC_INFORMATION mi;
    bool ok = VirtualQuery(reinterpret_cast<void*>(g_base + kGetPlayerInfoRva), &mi, sizeof(mi)) &&
              mi.State == MEM_COMMIT && (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
    if (!ok) g_base = 0;
    return g_base != 0;
}

uint64_t playerInfo() {
    if (!resolve()) return 0;
    uint64_t ped = 0;
    __try { memcpy(&ped, reinterpret_cast<void*>(g_base + kLocalPlayerPedRva), 8); }
    __except (EXCEPTION_EXECUTE_HANDLER) { ped = 0; }
    if (ped < 0x10000) return 0;
    uint64_t pi = 0;
    __try {
        using Fn = uint64_t(__cdecl*)(uint64_t);
        pi = reinterpret_cast<Fn>(g_base + kGetPlayerInfoRva)(ped);
    } __except (EXCEPTION_EXECUTE_HANDLER) { pi = 0; }
    return pi > 0x10000 ? pi : 0;
}

void applyResetFlags() {
    uint64_t pi = playerInfo();
    if (!pi) return;
    const uint8_t mask = uint8_t((g_explMelee ? kFlagExplosiveMelee : 0) | (g_superJump ? kFlagSuperJump : 0));
    if (!mask) return;
    uint8_t cur = 0;
    __try { memcpy(&cur, reinterpret_cast<void*>(pi + kResetFlagsOff), 1); } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    const uint8_t next = uint8_t(cur | mask);
    __try { memcpy(reinterpret_cast<void*>(pi + kResetFlagsOff), &next, 1); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

void applyDrunk() {
    Ped p = game::me();
    if (!p.valid()) return;
    PED::_SET_PED_DRUNKNESS(p, g_drunk, g_drunkStrength);
}

}  // namespace

void rows(ui::Menu& m) {
    if (!g_resolved && !resolve()) {
        m.info("Modes & Cheats", "Not available on this build: could not resolve the engine base.", [] { return std::string("n/a"); }).na();
        return;
    }
    m.toggle("Super Jump", &g_superJump, "Huge jumps while sprinting, via the player reset-flag system (held every frame). WIP: experimental, feel may need tuning.")
      .exp()
      .toggle("Explosive Melee", &g_explMelee, "Your melee hits explode (reset-flag, held every frame).")
      .toggle("Drunk Camera", &g_drunk, "Staggering drunk camera sway on foot.", [] { applyDrunk(); })
      .real("Drunk Strength", &g_drunkStrength, 0.1f, 2.0f, 0.1f, "%.1f", "How strong the Drunk Camera sway is.", [] { if (g_drunk) applyDrunk(); });
}

void tick(double now) {
    static double s_next = 0;
    // Reset flags are per-frame (the game clears them), so re-apply at 60 Hz while any are on.
    static double s_nextFlags = 0;
    if ((g_explMelee || g_superJump) && now >= s_nextFlags) {
        s_nextFlags = now + 1.0 / 60.0;
        applyResetFlags();
    }
    if (g_drunk && now >= s_next) { s_next = now + 0.5; applyDrunk(); }
}

}  // namespace modes
