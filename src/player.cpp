// SunBurn - Player.
//
// Every option here uses the natives and the re-apply rhythm ViceMenu ships with (tried in game on
// 2026-11-30): the game's own scripts set these states back, so toggles are re-applied every 500 ms
// (move rate every frame) and switching one off applies the "off" value once.
#include "sunburn.h"

namespace player {
namespace {
State S;
double g_nextSlow = 0;
int g_savedMaxWanted = -1;
int g_crimSel = -1;
bool g_crimSelInit = false;
int g_savedAcc = -1;  // the vanilla weapon accuracy before No Recoil was toggled on

// Infinite Focus / Eagle Eye: keeps the special-ability bar full by calling the engine's
// ped_replenish_special_cores on the local player ped (menyoo's Loop Infinite Focus/Eagle).
constexpr uint64_t kLocalPlayerPedRva   = 0x0ab56e38ull;  // u64* -> local CPed* object pointer
constexpr uint64_t kPedReplenishSpecRva  = 0x028302c0ull;  // void ped_replenish_special_cores(u64 ped)
bool replenishFocus() {
    const uint64_t base = reinterpret_cast<uint64_t>(getGameBase());
    if (!base) return false;
    uint64_t ped = 0;
    __try { memcpy(&ped, reinterpret_cast<void*>(base + kLocalPlayerPedRva), 8); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (ped <= 0x10000) return false;
    __try { reinterpret_cast<void(__fastcall*)(uint64_t)>(base + kPedReplenishSpecRva)(ped); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}

void heal() {
    Ped p = game::me();
    ENTITY::SET_ENTITY_HEALTH(p, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), Entity{}, FALSE, FALSE);
    for (int i = 0; i < 6; ++i) {  // the six per-ped vitals {current, max}
        float mx = PED::VI_GET_PED_VITAL_MAX(p, i);
        if (mx > 0) PED::VI_SET_PED_VITAL(p, mx, i);
    }
}

void dropSixStar();  // fwd (defined below)

void setWanted(int level) {
    if (level >= 6) {
        S.sixStar = true;
        Ped p = game::me();
        // Raise the wanted SCORE into the 6-star band (>= 17011) through the normal path. The engine
        // set_wanted_level(6) clamps the score to the 5-star ceiling instead, which is what reverted 6 -> 5.
        PLAYER::SET_MAX_WANTED_LEVEL(6);
        PLAYER::_SET_MAX_WANTED_LEVEL_2(6);
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(p, 6);
        bounty::setWantedLevel(6);  // unlock cap + force/hold the level fields
        const int sc = LAW::GET_WANTED_SCORE(p);
        util::log("6star: score=%d level=%d (6-star needs %d)", sc, PLAYER::GET_PLAYER_WANTED_LEVEL(p),
                  PLAYER::GET_WANTED_LEVEL_THRESHOLD(6));
        return;
    }
    dropSixStar();
    Ped p = game::me();
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    if (level > 0) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(p, level);  // only raises, hence the clear first
}

void dropSixStar() {  // leave the 6-star lock and restore the normal 5-star cap
    if (S.sixStar) {
        S.sixStar = false;
        PLAYER::SET_MAX_WANTED_LEVEL(5);
    }
}

void neverWantedChanged() {
    dropSixStar();  // 6-star and Never Wanted fight over the cap; never-wanted wins
    Ped p = game::me();
    if (S.neverWanted) {
        g_savedMaxWanted = PLAYER::GET_MAX_WANTED_LEVEL();
        PLAYER::SET_MAX_WANTED_LEVEL(0);
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    } else {
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, FALSE);
        PLAYER::SET_MAX_WANTED_LEVEL(g_savedMaxWanted > 0 ? g_savedMaxWanted : 5);
    }
}

// "Heat": GTA VI's persistent law heat / bounty (the red "search area" and the backgrounded red stars) that
// Clear Wanted Level does NOT clear. It lives in the wanted score (LAW::GET_WANTED_SCORE) and the law
// search/incident state, and decays on its own over time. The exact clear native is unnamed in this build; the
// two calls below are the closest mapped (and safe) candidates. Marked EXP: in game, build some heat, press the
// action, and check ViceHook.log for the "clearHeat" line to see whether the score actually dropped.
void clearHeat() {
    dropSixStar();  // a held 6-star would re-assert over the clear
    Ped p = game::me();
    const int scoreBefore = LAW::GET_WANTED_SCORE(p);
    const int wantedBefore = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    PLAYER::SUPPRESS_CRIME_THIS_FRAME(p, 0, 0, 0, 0);
    // LAW::_CLEAR_CRIME_RECORD_FOR_PED (0xDE5E897C76041647, unnamed in this SDK as MISC::_0x...): clears the ped's
    // whole crime record -- the bounty (PCF_HasBounty) and regional heat that Clear Wanted Level leaves up.
    vh::invoke<void>(0xDE5E897C76041647ull, p, TRUE);
    const int wantedAfter = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    const int scoreAfter = LAW::GET_WANTED_SCORE(p);
    // The red bounty/heat (crimson badges + red radar wash) is a separate state; only the engine's own
    // clear_bounty_global touches it. bounty::clear() is build-gated and SEH-guarded.
    const bool bountyCleared = bounty::clear();
    util::log("clearHeat: wanted %d->%d, law score %d->%d, bounty clear %s", wantedBefore, wantedAfter, scoreBefore,
              scoreAfter, bountyCleared ? "ok" : "N/A (off build/fault)");
    util::notify("Heat wipe: wanted %d->%d, score %d->%d%s", wantedBefore, wantedAfter, scoreBefore, scoreAfter,
                 bountyCleared ? " (+bounty)" : "");
}
}  // namespace

// Run Speed. Why the old slider did nothing: SET_PED_MOVE_RATE_OVERRIDE drops any value above 1.15 (its handler
// at game+0x4BE35C0 returns early when rate > 1.15f), and SunBurn sent 1.1-3.0. In GTA VI the player's on-foot
// speed comes from the animation (root motion): SET_ENTITY_VELOCITY is overwritten the next frame and warping the
// ped every frame stops it dead. What does move a sprinting player is a small relative forward force of type 1
// (measured in game 2026-12-02: sprint peak 7.0 m/s -> 7.5 m/s at 0.6, 7.8 m/s at 1.0; a type-0 push of 3.0 flung
// the player 230 m, so pushes are kept small and stop in the air or above the target speed).
// So: the move rate goes to min(mult, 1.15) and a proportional push holds about mult x the normal speed, up to
// what the engine allows (roughly +15-20%).
void runBoost(const Ped& p, float mult) {
    PED::SET_PED_MOVE_RATE_OVERRIDE(p, std::min(mult, 1.15f));
    if (mult <= 1.001f) return;
    if (!PED::IS_PED_ON_FOOT(p) || ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_RAGDOLL(p) || PED::IS_PED_SWIMMING(p) ||
        PED::IS_PED_CLIMBING(p) || PED::IS_PED_FALLING(p))
        return;
    const float base = TASK::IS_PED_SPRINTING(p) ? 7.0f : TASK::IS_PED_RUNNING(p) ? 4.5f : TASK::IS_PED_WALKING(p) ? 1.6f : 0.f;
    if (base <= 0.f) return;
    const float hs = ENTITY::GET_ENTITY_SPEED(p);
    const float target = base * mult;
    if (hs < 0.8f || hs > target + 0.5f || hs > 12.f) return;
    const float f = std::max(0.f, std::min(1.5f, 0.6f * (target - hs) + 0.3f));
    ENTITY::APPLY_FORCE_TO_ENTITY(p, 1, game::vec(0.f, f, 0.f), game::vec(0, 0, 0), 0, TRUE, TRUE, TRUE, FALSE, TRUE);
}

// The story wallet is inventory item 7C407083 in slot F8248DC6 of your story character; the record's quantity (+0x30) is the
// cash on the HUD (2480 -> 2447 when 33 was spent, 2026-12). This read is for the display; wallet.cpp changes it (research\cash\NOTES.md).
bool walletRecord(uint64_t guid[2], uint32_t* qty) {
    constexpr uint32_t kWalletItem = 0x7C407083u, kWalletSlot = 0xF8248DC6u;
    const int inv = vh::invoke<int>(0x5C09919CEC2DCB5Dull, game::basePed());  // _INVENTORY_GET_INVENTORY_ID_FROM_PED
    if (inv == -1) return false;
    alignas(16) uint64_t zero[8] = {}, g[8] = {}, d[16] = {};
    if (!vh::invoke<BOOL>(0xE7A37576779202C1ull, inv, zero, kWalletItem, kWalletSlot, g)) return false;  // INVENTORY_GET_GUID_FROM_ITEMID
    if (!vh::invoke<BOOL>(0x3B546F7668FF1710ull, inv, g, d, FALSE)) return false;                        // INVENTORY_GET_INVENTORY_ITEM
    guid[0] = g[0];
    guid[1] = g[1];
    memcpy(qty, reinterpret_cast<const uint8_t*>(d) + 0x30, 4);
    return true;
}

namespace {
// Player > Cash: "$12,345", refreshed at most twice a second while the row is on screen.
std::string cashText() {
    static double s_next = 0;
    static std::string s_text;
    const double t = util::now();
    if (t < s_next) return s_text;
    s_next = t + 0.5;
    uint64_t g[2] = {};
    uint32_t q = 0;
    if (!walletRecord(g, &q)) return s_text = "n/a";
    std::string digits = std::to_string(q), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return s_text = "$" + out;
}
}  // namespace

namespace {
int g_cashIdx = 3;  // $10,000
const int64_t kCashSteps[] = {1000, 2500, 5000, 10000, 15000, 20000};
std::string money(int64_t v) {
    std::string d = std::to_string(v), out;
    for (size_t i = 0; i < d.size(); ++i) {
        if (i && (d.size() - i) % 3 == 0) out += ',';
        out += d[i];
    }
    return "$" + out;
}
std::vector<std::string> cashLabels() {
    std::vector<std::string> v;
    for (int64_t a : kCashSteps) v.push_back(money(a));
    return v;
}
int g_buckIdx = 4;  // $100,000
const int64_t kBuckSteps[] = {1000, 5000, 15000, 50000, 100000, 500000, 1000000, 10000000, 100000000, 999999999};
std::vector<std::string> buckLabels() {
    std::vector<std::string> v;
    for (int64_t a : kBuckSteps) v.push_back(money(a));
    return v;
}
// Player > BuckMe: your bank balance as the game counts it (every bank account), at most once a second while on screen.
std::string buckText() {
    static double s_next = 0;
    static std::string s_text;
    const double t = util::now();
    if (t < s_next) return s_text;
    s_next = t + 1.0;
    int64_t all[4] = {};
    return s_text = wallet::balances(all) == wallet::Result::Ok ? money(all[1]) : "n/a";
}
void buckChange(bool absolute) {
    const int64_t amount = kBuckSteps[std::max(0, std::min(g_buckIdx, int(sizeof kBuckSteps / sizeof *kBuckSteps) - 1))];
    int64_t before = 0, after = 0;
    const wallet::Result r = absolute ? wallet::set(amount, &before, &after, wallet::Bucket::Bank)
                                      : wallet::add(amount, &before, &after, wallet::Bucket::Bank);
    if (r == wallet::Result::Ok) {
        util::notify("BuckMe %s -> %s. The game's bank screens show it once you open them", money(before).c_str(), money(after).c_str());
        if (after < before + amount && !absolute) util::notify("BuckMe holds at most %s here", money(wallet::kBuckMeCap).c_str());
    }
    else if (r == wallet::Result::AtLimit) util::notify("BuckMe is already at %s", money(wallet::kBuckMeCap).c_str());
    else util::notify("BuckMe not changed: %s", wallet::text(r));
}
void cashChange(bool absolute) {
    const int64_t amount = kCashSteps[std::max(0, std::min(g_cashIdx, int(sizeof kCashSteps / sizeof *kCashSteps) - 1))];
    int64_t before = 0, after = 0;
    const wallet::Result r = absolute ? wallet::set(amount, &before, &after) : wallet::add(amount, &before, &after);
    if (r == wallet::Result::Ok) {
        util::notify("Cash %s -> %s. The game shows it after your next purchase or shop visit", money(before).c_str(), money(after).c_str());
        if (after < before + amount && !absolute) util::notify("The wallet holds at most %s; bigger purchases come out of your BuckMe account", money(wallet::kWalletCap).c_str());
    }
    else util::notify("Cash not changed: %s", wallet::text(r));
}
}  // namespace

State& state() { return S; }

void applyOffs(const State& b) {
    Ped p = game::me();
    if (!p.valid()) return;
    if (b.god && !S.god) { ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, TRUE); }
    if (b.invisible && !S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
    if (b.freeze && !S.freeze) ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
    if (b.policeIgnore && !S.policeIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(p, FALSE);
    if (b.everyoneIgnore && !S.everyoneIgnore) PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, FALSE);
    if (b.noRagdoll && !S.noRagdoll) PED::SET_PED_CAN_RAGDOLL(p, TRUE);
    if (b.neverWanted != S.neverWanted) neverWantedChanged();
    if (std::fabs(b.runSpeed - 1.f) > 0.001f && std::fabs(S.runSpeed - 1.f) <= 0.001f) PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.0f);
    g_nextSlow = 0;  // apply the "on" side at once
}

// Player > Criminal Profile (the game's "psycho" / criminal temperament tier).
//
// Menyoo 3.x writes this through the engine's dedicated Temperament manager functions (RVAs below,
// read from menyoo's own RVA table for this build), NOT the script stat native (which faults on a raw
// hash — that froze the game). It resolves the active character's temp-entry key, then calls:
//     set_temperament_score(u32 key, f32 score)   score -1000 (Psycho) .. +500 (Neutral)
//     set_temperament_lock (u32 key, i32 lock)    lock 3 = held, 0 = not held
// each guarded with SEH and resolved once off the game image.
namespace {
constexpr uint64_t kTempSetScoreRva    = 0x0450fb70ull;  // void set_temperament_score(u32 key, f32 score)
constexpr uint64_t kTempSetLockRva     = 0x0450fbe0ull;  // void set_temperament_lock(u32 key, i32 lock)
constexpr uint64_t kGetLocalTempRva    = 0x00bf0840ull;  // u64 get_local_temp_entry()
constexpr uint64_t kTempTierFromScore  = 0x051ccc70ull;  // i32 get_temp_tier_from_score(f32)
constexpr uint64_t kTempTierToHud      = 0x00bf0860ull;  // i32 temp_tier_to_hud(i32)
constexpr uint64_t kTempFindEntry      = 0x01b36c20ull;  // u64 find_temp_entry_by_key(u32 key)
constexpr uint64_t kTempGetScoreRva    = 0x04516290ull;  // float get_temperament_score(u32 key)
constexpr uint64_t kTempGetTierRva     = 0x045162c0ull;  // i32   get_temperament_tier (u32 key)
constexpr uint32_t kTempCharKeyOff    = 0x04;           // entry+0x04 = active character's temp key
constexpr uint32_t kTempCharKeyP0     = 0x257e5bacu;    // protagonist 0 (Jason)
constexpr uint32_t kTempCharKeyP1     = 0x2fe5af54u;    // protagonist 1 (Lucia)
constexpr uint32_t kTempEntryScoreOff = 0x144;          // entry+0x144 = float temp score (menyoo fallback write)
constexpr uint32_t kTempEntryLockOff  = 0x148;          // entry+0x148 = i32 temp lock (menyoo fallback write)
constexpr uint32_t kTempEntryIrrStateOff = 0x158;        // entry+0x158 = i32 temperament state: 8 = Irredeemable, 4 = Psycho (measured live on this build)

uint64_t g_crimBase = 0;
int     g_crimState = 0;  // 0 unknown, 1 usable, -1 unusable
bool    g_crimChecked = false;

bool crimResolve() {
    if (g_crimChecked) return g_crimState > 0;
    g_crimChecked = true;
    g_crimBase = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_crimBase) return false;
    MEMORY_BASIC_INFORMATION mi;
    bool ok = VirtualQuery(reinterpret_cast<void*>(g_crimBase + kTempSetScoreRva), &mi, sizeof(mi)) &&
             mi.State == MEM_COMMIT && (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
    g_crimState = ok ? 1 : -1;
    return ok;
}
// Resolve which character's temperament we edit: the active character's key from its temp entry,
// falling back to the active protagonist key.
uint32_t crimActiveKey() {
    if (!crimResolve()) return 0;
    uint64_t entry = 0;
    using GetLocalFn = uint64_t(__fastcall*)();
    __try { entry = reinterpret_cast<GetLocalFn>(g_crimBase + kGetLocalTempRva)(); }
    __except (EXCEPTION_EXECUTE_HANDLER) { entry = 0; }
    if (entry > 0x10000) {
        uint32_t k = 0;
        __try { memcpy(&k, reinterpret_cast<void*>(entry + kTempCharKeyOff), 4); }
        __except (EXCEPTION_EXECUTE_HANDLER) { k = 0; }
        if (k != 0) return k;
    }
    // Fallback: use the active protagonist's fixed key (0 = Jason, else Lucia).
    return PLAYER::GET_PLAYER_INDEX() == 0 ? kTempCharKeyP0 : kTempCharKeyP1;
}
bool crimWriteScore(uint32_t key, float score) {
    if (!key || !crimResolve()) return false;
    // 1) Engine call (mirrors menyoo apply_temperament_profile).
    using SetScoreFn = void(__fastcall*)(uint32_t, float);
    __try { reinterpret_cast<SetScoreFn>(g_crimBase + kTempSetScoreRva)(key, score); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    // 2) Fallback: write the temp entry field directly so the score always commits (menyoo does this).
    uint64_t entry = 0;
    using FindFn = uint64_t(__fastcall*)(uint32_t);
    __try { entry = reinterpret_cast<FindFn>(g_crimBase + kTempFindEntry)(key); }
    __except (EXCEPTION_EXECUTE_HANDLER) { entry = 0; }
    if (entry > 0x10000) {
        float s = score;
        __try { memcpy(reinterpret_cast<void*>(entry + kTempEntryScoreOff), &s, 4); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    return true;
}
float crimReadScore(uint32_t key) {
    if (!key || !crimResolve()) return 0.f;
    using GetScoreFn = float(__fastcall*)(uint32_t);
    float v = 0.f;
    __try { v = reinterpret_cast<GetScoreFn>(g_crimBase + kTempGetScoreRva)(key); }
    __except (EXCEPTION_EXECUTE_HANDLER) { v = 0.f; }
    return v;
}
int crimReadTier(uint32_t key) {
    // The engine's own tier for a key (0 = Psycho .. 3 = Hardened): used to read back what really
    // landed after a set, and to drive the live score readout.
    if (!key || !crimResolve()) return -1;
    using GetTierFn = int32_t(__fastcall*)(uint32_t);
    int32_t t = -1;
    __try { t = reinterpret_cast<GetTierFn>(g_crimBase + kTempGetTierRva)(key); }
    __except (EXCEPTION_EXECUTE_HANDLER) { t = -1; }
    return t;
}
bool crimWriteLock(uint32_t key, int32_t lock) {
    if (!key || !crimResolve()) return false;
    using SetLockFn = void(__fastcall*)(uint32_t, int32_t);
    __try { reinterpret_cast<SetLockFn>(g_crimBase + kTempSetLockRva)(key, lock); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    uint64_t entry = 0;
    using FindFn = uint64_t(__fastcall*)(uint32_t);
    __try { entry = reinterpret_cast<FindFn>(g_crimBase + kTempFindEntry)(key); }
    __except (EXCEPTION_EXECUTE_HANDLER) { entry = 0; }
    if (entry > 0x10000) {
        int32_t l = lock;
        __try { memcpy(reinterpret_cast<void*>(entry + kTempEntryLockOff), &l, 4); return true; }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    return true;
}
// Write an arbitrary i32 into the temperament entry (direct field write, like the score/lock fallbacks).
bool crimSetEntry(uint32_t key, uint32_t off, int32_t val) {
    if (!key || !crimResolve()) return false;
    uint64_t entry = 0;
    using FindFn = uint64_t(__fastcall*)(uint32_t);
    __try { entry = reinterpret_cast<FindFn>(g_crimBase + kTempFindEntry)(key); }
    __except (EXCEPTION_EXECUTE_HANDLER) { entry = 0; }
    if (entry <= 0x10000) return false;
    __try { memcpy(reinterpret_cast<void*>(entry + off), &val, 4); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
int crimHudTier(float score) {
    // i32 get_temp_tier_from_score(f32) -> i32 temp_tier_to_hud(i32): the engine's real score->HUD tier.
    if (!crimResolve()) return -1;
    using TierFn = int32_t(__fastcall*)(float);
    using HudFn  = int32_t(__fastcall*)(int32_t);
    int32_t tier = 0, hud = -1;
    __try { tier = reinterpret_cast<TierFn>(g_crimBase + kTempTierFromScore)(score); }
    __except (EXCEPTION_EXECUTE_HANDLER) { tier = 0; return -1; }
    __try { hud = reinterpret_cast<HudFn>(g_crimBase + kTempTierToHud)(tier); }
    __except (EXCEPTION_EXECUTE_HANDLER) { hud = -1; }
    return hud;
}
const char* crimName(int tier) {
    switch (tier) {
        case 0: return "Extreme / Psycho";
        case 1: return "Ruthless";
        case 2: return "Violent";
        case 3: return "Hardened";
        default: return "Professional / Neutral";
    }
}
// The single score that lands each target tier, sampled from menyoo's own candidate table so the
// engine's score->tier conversion actually yields the tier we advertise (my first guesses didn't).
float crimScoreForTier(int tier) {
    // Prefer probing: pick the candidate score whose HUD tier matches. Fall back to known-good constants.
    static const float kCand[] = {-2000, -1500, -1000, -750, -500, -400, -300, -250, -220, -200,
                                  -180, -160, -140, -120, -100, -80, -60, -40, -25, -15, -10,
                                  -5, -2, -0.5f, 0.f, 10, 25, 50, 100, 250, 500, 1000};
    for (float s : kCand) {
        if (crimHudTier(s) == tier) return s;
    }
    // Fallbacks (menyoo's hardcoded map) if the probe functions are missing.
    switch (tier) {
        case 0: return -250.f;
        case 1: return -180.f;
        case 2: return -120.f;
        case 3: return -35.f;
        default: return 25.f;
    }
}
void applyCriminal(int tier) {
    const uint32_t key = crimActiveKey();
    // Irredeemable (tier -1) is its own state below Psycho. It is NOT a lower score: the engine's temper
    // score floor is -100 (what the game itself writes for both Psycho and Irredeemable, measured live). We
    // reproduce the exact vanilla state: score -100, state field (0x158) = 8, lock held (3). A deeper invented
    // score (the old -5000) was non-vanilla and destabilised the game, so we use the -100 floor like the game.
    const float score = (tier == -1) ? -100.f : crimScoreForTier(tier);
    const int32_t lock = (tier == -1) ? 3 : 0;   // Irredeemable is held (lock 3); the rest are unlocked
    const char* label = (tier == -1) ? "Irredeemable" : crimName(tier);
    const float before = crimReadScore(key);
    bool ok = key && crimWriteScore(key, score) && crimWriteLock(key, lock);
    if (ok && key && (tier == -1 || tier == 0))   // state 8 = Irredeemable, 4 = Psycho (others left to the engine)
        crimSetEntry(key, kTempEntryIrrStateOff, (tier == -1) ? 8 : 4);
    const float after = crimReadScore(key);
    const int engTier = crimReadTier(key);   // what the engine reports the tier as now
    util::log("criminal: set tier=%d score=%f -> engine tier=%d score=%f (before=%f after=%f ok=%d)",
              tier, (double)score, engTier, (double)after, (double)before, (double)after, ok ? 1 : 0);
    if (ok)
        util::notify("Criminal profile: %s (active character)", label);
    else
        util::notify("Criminal profile: set failed");
}
void criminalProfileRows(ui::Menu& m) {
    // One slider: scroll to a tier, press Select to set it (scroll itself does nothing). The index matches
    // the engine's HUD tier (0 = Psycho .. 4 = Professional / Neutral), and it starts at the active character's
    // current tier.
    if (!g_crimSelInit) {
        g_crimSelInit = true;
        const uint32_t k = crimActiveKey();
        const int t = (k && crimReadTier(k) >= 0) ? crimReadTier(k) : -1;   // -1 = unreadable/failure
        // menu index = engine tier + 1 (Irredeemable=0, Psycho=1, ... Neutral=5); default to Neutral.
        g_crimSel = (t >= 0 && t <= 4) ? (t + 1) : 5;
    }
    // Written on the game's script thread (jobs::post) like menyoo's hook::enqueue: the profile screen only
    // refreshes when the change is performed there. Menu index ti maps to tier ti-1, so Irredeemable (ti=0)
    // is its own entry (-1) and Psycho is ti=1 (tier 0), etc.
    m.listSelect("Criminal Profile", &g_crimSel,
                  {"Irredeemable", "Extreme / Psycho", "Ruthless", "Violent", "Hardened", "Professional / Neutral"},
                  "Scroll to a criminal temperament tier and press Select to set it, for the active character. Irredeemable is its own tier, deeper than Psycho.",
                  [] { const int ti = g_crimSel; jobs::post("Setting criminal profile", [ti] { applyCriminal(ti - 1); }); });
}
}  // namespace

void reset() {
    State before = S;
    dropSixStar();  // stop the held 6-star and restore the 5-star cap
    S = State{};
    applyOffs(before);
}

int buildMenu() {
    int id = ui::create("Player", "player");
    // Each toggle remembers the state before the change so applyOffs() can undo exactly that.
    auto changed = [](bool State::*flag) {
        return [flag] { State b = S; b.*flag = !(S.*flag); applyOffs(b); };
    };
    ui::get(id)
        .toggle("God Mode", &S.god, "Invincible and immune to damage. Re-applied every half second, because the game's scripts reset it.",
                changed(&State::god))
        .toggle("Invisible", &S.invisible, "Hides your character.", changed(&State::invisible))
        .toggle("Freeze Player", &S.freeze, "Locks your character in place.", changed(&State::freeze));
    noclip::toggleRow(ui::get(id));
    firstperson::rows(ui::get(id));
    criminalProfileRows(ui::get(id));
    relationship::rows(ui::get(id));
    ui::get(id)
        .toggle("Police Ignore You", &S.policeIgnore, "Police won't react to you.", changed(&State::policeIgnore))
        .toggle("Everyone Ignores You", &S.everyoneIgnore, "No ped reacts to you.", changed(&State::everyoneIgnore))
        .toggle("Never Wanted", &S.neverWanted, "Keeps your wanted level at zero and the cap at 0 stars.", changed(&State::neverWanted))
        .action("Clear Wanted Level", "Clears your current wanted level (also drops any held 6-star).", [] {
            dropSixStar();
            PLAYER::CLEAR_PLAYER_WANTED_LEVEL(game::me());
            util::notify("Wanted level cleared");
        })
        .action("Clear Heat & Bounty", "Clears wanted and also tries to clear the persistent red heat / search area and bounty that Clear Wanted Level leaves behind. EXP: build some heat, press this, then check ViceHook.log for the clearHeat score readout.", [] { clearHeat(); }).exp()
        .integer("Wanted Level", &S.wanted, 0, 6, 1, "%d stars", "Pick a level, then use Set Wanted Level. 6 unlocks the hidden max-star state.")
        .action("Set Wanted Level", "Clears, then raises your wanted level to the value above. 6 is a forced max-star (held until you clear it).", [] {
            setWanted(S.wanted);
            util::notify("Wanted level %d", PLAYER::GET_PLAYER_WANTED_LEVEL(game::me()));
        })
        .info("Cash", "Your story character's wallet as the game's inventory reports it, refreshed twice a second. Add Cash and Set Cash "
              "below change it. n/a while it can't be read.", cashText).exp()
        .list("Cash Amount", &g_cashIdx, cashLabels(), "The amount Add Cash adds, or Set Cash sets your wallet to. GTA VI caps pocket cash at $20,000 per character: above that, shops reject your purchases.").exp();
    {
        std::string why;
        const bool ok = wallet::supported(&why);
        const char* tail = " The Cash row above shows the new amount at once, but the game's own cash display only catches up after your next "
                           "purchase or when you open a shop. The wallet holds at most $20,000 (the game's own limit; shops take cash for purchases up to $1,000 "
                           "and charge bigger ones to your BuckMe account). Needs at least $1 in your wallet first (the game removes an empty cash item). "
                           "Works through the game's inventory code on game build 1.0.2.1 only.";
        ui::get(id)
            .action("Add Cash", ok ? std::string("Adds the Cash Amount to your wallet.") + tail : "Not available: " + why + ".", [] { cashChange(false); });
        if (ok) ui::get(id).exp(); else ui::get(id).na();
        ui::get(id)
            .action("Set Cash", ok ? std::string("Sets your wallet to exactly the Cash Amount.") + tail : "Not available: " + why + ".", [] { cashChange(true); });
        if (ok) ui::get(id).exp(); else ui::get(id).na();
        const char* buckTail = " Your bank balance is BuckMe plus any savings account; Add raises BuckMe. The row above shows the new balance at once; the "
                               "game's bank screens catch up when you open them. At most $999,999,999. Works through the game's inventory code on game build 1.0.2.1 only.";
        ui::get(id)
            .info("BuckMe", "Your bank balance as the game counts it (BuckMe plus any savings account), refreshed once a second. n/a while it can't be read.", buckText).exp()
            .list("BuckMe Amount", &g_buckIdx, buckLabels(), "The amount Add BuckMe adds to your BuckMe balance.").exp()
            .action("Add BuckMe", ok ? std::string("Adds the BuckMe Amount to your BuckMe balance.") + buckTail : "Not available: " + why + ".", [] { buckChange(false); });
        if (ok) ui::get(id).exp(); else ui::get(id).na();
        ui::get(id)
            .action("Set BuckMe", "Not available yet: setting the BuckMe balance doesn't work reliably, so it's switched off. Use Add BuckMe.", [] {})
            .na();
    }
    ui::get(id)
        .action("Heal & Restore Vitals", "Full health and all six vitals.", [] { heal(); util::notify("Healed"); })
        .real("Run Speed", &S.runSpeed, 1.0f, 1.5f, 0.05f, "%.2fx", "Faster walking, running and sprinting on foot. GTA VI drives on-foot speed from animation and ignores move rates above 1.15, so the gain tops out around +15-20%.",
              [] { if (std::fabs(S.runSpeed - 1.f) <= 0.001f) PED::SET_PED_MOVE_RATE_OVERRIDE(game::me(), 1.0f); })
        .toggle("No Ragdoll", &S.noRagdoll, "You don't fall over when hit.", changed(&State::noRagdoll))
        .toggle("Unlimited Stamina", &S.stamina, "Sprint forever.")
        .toggle("Infinite Focus / Eagle Eye", &S.focus, "Keeps your Focus / Eagle Eye bar full. Re-applied every half second.")
        .action("Bring Other Protagonist", "Moves the other story character in front of you.", [] {
            Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
            if (!game::exists(o)) return util::notify("The other character is not available");
            game::teleport(o, game::offset(game::me(), 0, 2.5f, 0));
            util::notify("Brought the other character");
        });
    ui::get(id).toggle("No Recoil & Perfect Accuracy", &S.noRecoil,
                        "Sets your weapon accuracy to 100 so shots go where you aim and spread is gone. "
                        "Re-applied every half second; restores vanilla accuracy when switched off.", [] {
        const Ped p = game::me();
        if (!p.valid()) return;
        if (S.noRecoil) { g_savedAcc = PED::GET_PED_ACCURACY(p); PED::SET_PED_ACCURACY(p, 100); }
        else PED::SET_PED_ACCURACY(p, g_savedAcc >= 0 ? g_savedAcc : PED::GET_PED_ACCURACY(p));
    })
        .link("Cash & Bank", wallet::menu(),
              "Pocket cash, Bank / BuckMe and Safe. Reads live balances; add or set each account.");
    return id;
}

void tick(double now) {
    Ped p = game::me();
    if (!p.valid()) return;
    S.runSpeed = std::max(1.0f, std::min(1.5f, S.runSpeed));  // older settings allowed up to 3.0
    if (std::fabs(S.runSpeed - 1.f) > 0.001f) runBoost(p, S.runSpeed);
    if (S.neverWanted) {
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, TRUE);
    }
    if (S.sixStar) bounty::holdSixStar();  // CWanted::Update serves 0..5, so re-force 6 every frame
    if (now < g_nextSlow) return;
    g_nextSlow = now + 0.5;
    if (S.god) { ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, FALSE); }
    if (S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, FALSE);
    if (S.freeze) ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    if (S.policeIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(p, TRUE);
    if (S.everyoneIgnore) PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, TRUE);
    if (S.neverWanted) PLAYER::SET_MAX_WANTED_LEVEL(0);
    if (S.noRagdoll) PED::SET_PED_CAN_RAGDOLL(p, FALSE);
    if (S.stamina) PED::_RESTORE_PED_STAMINA(p, 100.f);
    if (S.focus) replenishFocus();
    if (S.noRecoil) PED::SET_PED_ACCURACY(p, 100);  // the game resets it, so hold 100 like stamina/focus
}

}  // namespace player
