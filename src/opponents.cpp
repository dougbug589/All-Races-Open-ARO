// opponents.cpp - gives race opponents other cars.
//
// The game asks SetSlotVehicle(slot, car, paint, flag) for every racer car it spawns: race grids,
// intro cutscenes, and also parked jack-spot cars in free roam. ARO only swaps real race opponents:
//   - never the player's slot or the car the player is driving (cutscenes use other slots),
//   - never Most Wanted boss racers (when KeepMostWantedBoss=1),
//   - never cars that aren't entered in a race (participant id -1: jack spots and parked cars).
// Opponent car models share memory with the map. While a race loads, the game preloads every
// opponent car of the event (Get To Callahan: 11 cars, 51 MB) and the map around the start is
// planned around that. Swapped cars that come on top, or that need more than the event's own cars,
// leave the map no room: endless loading (Round Trip) or the map stops streaming in mid-race.
// So ARO keeps a race inside the memory its own cars needed (or OpponentMemoryMB if that is more):
//   - when the grid's "spawn racer" messages arrive (they are all queued at once) ARO adds up the
//     memory of the race's own cars, then picks; a car that doesn't fit is replaced by one that
//     does, or by a car the race already has (new paint), which costs nothing;
//   - the preloader's list of the event's cars is then rewritten to the cars ARO picked, so the
//     event's own cars are never loaded.
// KeepOpponentsIn can still pin a race to its own cars.
#include "opponents.h"
#include "core.h"
#include "cars.h"
#include "races.h"
#include <string.h>
#include <stdio.h>
#include <vector>

using namespace game;
using core::log;

namespace opponents {

static volatile int g_mode = SameClass;
int mode() { return g_mode; }
void setMode(int m) { g_mode = m; log("[opponents] mode %d", m); }

static unsigned g_rng = 0x2545F491u;
static unsigned rnd() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }

// ---- paints: learned from the game. A paint the game puts on two different cars is a generic one.
struct PaintSeen { int paint; int car; bool generic; };
static std::vector<PaintSeen> g_paints;
static void learnPaint(int paint, int car) {
    if (!paint) return;
    for (PaintSeen& p : g_paints) if (p.paint == paint) { if (p.car != car && !p.generic) { p.generic = true; log("[paint] learned generic paint %d", paint); } return; }
    if (g_paints.size() < 256) g_paints.push_back({ paint, car, false });
}
static int randomPaint() {
    int n = 0; for (auto& p : g_paints) if (p.generic) n++;
    if (!n) return 0;
    int k = rnd() % n; for (auto& p : g_paints) if (p.generic && !k--) return p.paint;
    return 0;
}

// ---- picking
static int g_recent[16]; static int g_nRecent; static DWORD g_lastPick;
static int g_raceEvent; static bool g_keepRace;   // the race being loaded, and whether its opponents keep their cars

// the event the game is loading or running: [root+0x2F6F8] (390703 in free roam)
static int currentEvent() {
    u32 root = core::deref(kRootPtrAlt); if (!root || !core::readable(root + kRootCurrentEvent)) return 0;
    return *(int*)(root + kRootCurrentEvent);
}
static bool recent(int id) { for (int i = 0; i < g_nRecent; i++) if (g_recent[i] == id) return true; return false; }

static int pickByClass(int cls, int player) {
    int n; const cars::Car* all = cars::all(&n);
    for (int pass = 0; pass < 3; pass++) {
        std::vector<int> pool;
        for (int i = 0; i < n; i++) {
            if (all[i].cls != cls) continue;
            if (pass < 1 && core::cfg.uniqueOpponents && recent(all[i].id)) continue;
            if (pass < 2 && core::cfg.notMyCar && all[i].id == player) continue;
            pool.push_back(all[i].id);
        }
        if (!pool.empty()) return pool[rnd() % pool.size()];
    }
    return 0;
}

// closest real-world power-to-weight; random among the 6 closest
static int pickRealWorld(int player) {
    int target = cars::powerToWeight(player); if (!target) return 0;
    int n; const cars::Car* all = cars::all(&n);
    struct C { int id, gap; }; std::vector<C> c;
    for (int i = 0; i < n; i++) {
        int pw = cars::powerToWeight(all[i].id); if (!pw) continue;
        if (core::cfg.notMyCar && all[i].id == player) continue;
        if (core::cfg.uniqueOpponents && recent(all[i].id)) continue;
        c.push_back({ all[i].id, pw > target ? pw * 100 / target : target * 100 / pw });
    }
    for (size_t i = 1; i < c.size(); i++) { C v = c[i]; size_t j = i; while (j && c[j - 1].gap > v.gap) { c[j] = c[j - 1]; j--; } c[j] = v; }
    size_t k = c.size() < 6 ? c.size() : 6;
    return k ? c[rnd() % k].id : 0;
}

// ---- callers
struct Caller { unsigned ret; int count; };
static Caller g_callers[32]; static int g_nCallers;
// Return addresses on the stack (values that point just after a call instruction in the game code).
static int stackTrace(const void* sp, unsigned* out, int max) {
    const unsigned* p = (const unsigned*)sp; int n = 0;
    for (int i = 0; i < 512 && n < max; i++) {
        if (!core::readable(p + i)) break;
        unsigned v = p[i];
        if (v < 0x401000 || v > 0xF82000 || !core::readable(v - 6, 6)) continue;
        const uint8_t* c = (const uint8_t*)v;
        if (c[-5] == 0xE8 || (c[-6] == 0xFF && (c[-5] == 0x15 || c[-5] == 0x90 || c[-5] == 0x92)) || (c[-2] == 0xFF && (c[-1] & 0xF8) == 0xD0) || (c[-3] == 0xFF && (c[-2] & 0xF8) == 0x50))
            out[n++] = v;
    }
    return n;
}
static void noteCaller(unsigned ret, int slot, int car, uint8_t* self, const void* sp) {
    if (!core::cfg.logCallers) return;
    unsigned st[8]; int n = stackTrace(sp, st, 8);
    unsigned key = 0; for (int i = 0; i < n; i++) key = key * 31 + st[i];
    for (int i = 0; i < g_nCallers; i++) if (g_callers[i].ret == key) { g_callers[i].count++; return; }
    if (g_nCallers < 32) g_callers[g_nCallers++] = { key, 1 };
    uint8_t* sl = self + 0x3050 + slot * kSlotStride;
    char b[256]; int k = 0; for (int i = 0; i < n; i++) k += snprintf(b + k, sizeof b - k, " %08X", st[i]);
    log("[callers] slot %d car %d (%s) state %d flags %08X pid %d driver %d | stack:%s", slot, car,
        cars::find(car) ? cars::find(car)->name : "?", *(int*)(sl + 0x1A74), *(unsigned*)(sl + 0x1A40),
        *(int*)(sl + 0x1A80), *(int*)(sl + 0x1A34), b);
}

// ---- choices per race participant: the game re-requests a racer's original car when it respawns
// (wreck, reset); that racer must get the same car back, never a new one mid-race.
struct Pick { int racer, original, chosen, paint; DWORD at; int event; };
static Pick g_picks[64]; static int g_nPicks;
static Pick* findPick(int racer, int original) {
    for (int i = 0; i < g_nPicks; i++)
        if (g_picks[i].racer == racer && (g_picks[i].original == original || g_picks[i].chosen == original)) return &g_picks[i];
    return nullptr;
}
static Pick* newPick(int racer) {
    for (int i = 0; i < g_nPicks; i++) if (g_picks[i].racer == racer) return &g_picks[i];   // same racer, new race
    if (g_nPicks < 64) return &g_picks[g_nPicks++];
    Pick* oldest = &g_picks[0]; for (int i = 1; i < g_nPicks; i++) if (g_picks[i].at < oldest->at) oldest = &g_picks[i];
    return oldest;
}

static bool isLocalPid(int pid) {   // the human player on this PC
    if (pid == -1) return false;
    u32 net = core::deref(kNetPtr); if (!net) return false;
    typedef bool (__thiscall* ValidFn)(void*, int); typedef int (__thiscall* RemoteFn)(void*, int);
    return ((ValidFn)NetIsValid.addr)((void*)net, pid) && ((RemoteFn)NetIsRemote.addr)((void*)net, pid) == 0;
}
static bool isPlayerSlot(uint8_t* self, int slot) {
    return slot == 0 || isLocalPid(*(int*)(self + slot * kSlotStride + kSlotPlayerId));
}

// ---- memory each car's AI model needs: section sizes of VEHICLES\VEH_<id>_LO.BNDL (bundle v5)
static int readModelKB(int car) {
    char path[600]; snprintf(path, sizeof path, "%sVEHICLES\\VEH_%d_LO.BNDL", core::gameDir(), car);
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    long long total = 0; uint8_t h[0x30]; DWORD got = 0;
    if (ReadFile(f, h, sizeof h, &got, nullptr) && got == sizeof h && !memcmp(h, "bnd2", 4)) {
        u32 count = *(u32*)(h + 0x0C), at = *(u32*)(h + 0x10);
        if (count && count < 4096 && SetFilePointer(f, at, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER) {
            std::vector<uint8_t> e(count * 0x48);
            if (ReadFile(f, e.data(), (DWORD)e.size(), &got, nullptr) && got == e.size())
                for (u32 i = 0; i < count; i++) {                  // entry +8: 4 uncompressed sizes (top 4 bits = alignment)
                    const u32* sz = (const u32*)(e.data() + i * 0x48 + 8);
                    total += (sz[0] & 0x0FFFFFFF) + (sz[1] & 0x0FFFFFFF);
                }
        }
    }
    CloseHandle(f);
    return (int)(total / 1024);
}
static int modelKB(int car) {
    static struct { int car, kb; } cache[128]; static int n;
    for (int i = 0; i < n; i++) if (cache[i].car == car) return cache[i].kb;
    int kb = readModelKB(car); if (!kb) kb = 5 * 1024;              // unknown: assume a normal car
    if (n < 128) cache[n++] = { car, kb };
    return kb;
}

// ---- the race being loaded: the different cars it uses and their memory
static int g_raceCars[32], g_nRaceCars, g_raceKB, g_budgetKB;
static bool inRace(int car) { for (int i = 0; i < g_nRaceCars; i++) if (g_raceCars[i] == car) return true; return false; }
static void addToRace(int car) {
    if (inRace(car) || g_nRaceCars >= 32) return;
    g_raceCars[g_nRaceCars++] = car; g_raceKB += modelKB(car);
}
// cars the preloader loads for the race instead of the event's own opponent cars
struct Mapped { int original, chosen; bool used; };
static Mapped g_map[12]; static int g_nMap;
static bool g_raceOn;                               // a race is set up (cleared when the preloader empties)
static int g_written[12], g_nWritten;               // the wanted list as ARO last wrote it

typedef int (__thiscall* SetSlotFn)(void*, int, int, int, int);
static SetSlotFn oSet;
static int g_player;

static void startRace(int ev, int budgetKB, const char* how) {
    g_nRecent = 0; g_nRaceCars = 0; g_raceKB = 0; g_nMap = 0;
    g_raceEvent = ev; g_raceOn = true; g_budgetKB = budgetKB; g_keepRace = false;
    for (int i = 0; i < core::cfg.nKeepEvents; i++) if (core::cfg.keepEvents[i] == ev) g_keepRace = true;
    log("[opponents] race %d%s, %s, memory for opponent cars %.1f MB", ev,
        g_keepRace ? " - in KeepOpponentsIn, opponents keep their cars" : "", how, budgetKB / 1024.0);
}

// A new car for an opponent whose car is `car`, inside the race's memory: a car new to the race must
// fit, otherwise the opponent reuses a car the race already has (or keeps its own).
static int pickCar(int car, const char** why) {
    *why = "";
    int m = g_mode, pick = 0;
    const cars::Car* me = cars::find(g_player);
    if (m == RealWorld) pick = pickRealWorld(g_player);
    if (!pick) pick = pickByClass(m >= 0 && m < cars::ClassCount ? m : (me ? me->cls : 0), g_player);
    for (int tries = 0; tries < 8 && pick && !inRace(pick) && g_raceKB + modelKB(pick) > g_budgetKB; tries++) {
        int again = pickByClass(m >= 0 && m < cars::ClassCount ? m : (me ? me->cls : 0), g_player);   // one that fits
        if (again && (inRace(again) || g_raceKB + modelKB(again) <= g_budgetKB)) pick = again;
    }
    if (!pick) pick = car;
    if (!inRace(pick) && g_raceKB + modelKB(pick) > g_budgetKB) {
        int reuse = 0, start = g_nRecent ? (int)(rnd() % g_nRecent) : 0;
        for (int i = 0; i < g_nRecent && !reuse; i++) { int c = g_recent[(start + i) % g_nRecent]; if (inRace(c)) reuse = c; }
        if (!reuse && g_nRaceCars) reuse = g_raceCars[rnd() % g_nRaceCars];
        if (reuse) { pick = reuse; *why = " - reused, race is at its memory limit"; }
        else { pick = car; *why = " - kept, race is at its memory limit"; }
    }
    if (g_nRecent < 16 && !recent(pick)) g_recent[g_nRecent++] = pick;
    addToRace(pick);
    return pick;
}
static const char* nameOf(int car) { const cars::Car* c = cars::find(car); return c ? c->name : "?"; }

// Preloader update (every frame). When the game has just rebuilt the wanted list from the event's
// opponents, swap those cars for ARO's picks so only the picks are loaded, inside the memory the
// event's own cars needed (or OpponentMemoryMB if that is more).
typedef void (__thiscall* PreloadFn)(uint8_t*);
static PreloadFn oPreload;
static void remapPreload(uint8_t* pre) {
    int n = *(int*)(pre + kPreWantedN); int* want = (int*)(pre + kPreWanted);
    if (n <= 0 || n > 12) { if (g_nWritten || g_raceOn) { g_nWritten = 0; g_raceOn = false; } return; }
    if (n == g_nWritten && !memcmp(want, g_written, n * 4)) return;     // still ARO's list
    int ev = currentEvent(), hi = *(int*)(pre + kPreHiCar);
    if (cars::find(hi)) g_player = hi;
    if (!core::cfg.randomOpponents || !ev || ev == kFreeRoamEvent) { g_nWritten = n; memcpy(g_written, want, n * 4); return; }

    int origKB = 0;
    for (int i = 0; i < n; i++) origKB += modelKB(want[i]);
    if (!g_raceOn || ev != g_raceEvent) {
        int budget = core::cfg.opponentMemMB * 1024; if (origKB > budget) budget = origKB;
        startRace(ev, budget, "cars swapped while loading");
    }
    int out[12], k = 0;
    for (int i = 0; i < n; i++) {
        int car = want[i], chosen = car; const char* why = "";
        Mapped* m = nullptr; for (int j = 0; j < g_nMap; j++) if (g_map[j].original == car) m = &g_map[j];
        Pick* spawned = nullptr;                                             // racers usually spawn first
        for (int j = 0; j < g_nPicks; j++) if (g_picks[j].event == ev && g_picks[j].original == car) spawned = &g_picks[j];
        if (m) chosen = m->chosen;
        else if (spawned) {
            chosen = spawned->chosen;
            if (g_nMap < 12) g_map[g_nMap++] = { car, chosen, true };
        }
        else if (g_keepRace || car == hi || !cars::find(car)) { addToRace(car); chosen = car; }
        else {
            chosen = pickCar(car, &why);
            if (g_nMap < 12) g_map[g_nMap++] = { car, chosen, false };
            log("[opponents] preload %s -> %s (%.1f MB, race %.1f of %.1f MB)%s", nameOf(car), nameOf(chosen),
                modelKB(chosen) / 1024.0, g_raceKB / 1024.0, g_budgetKB / 1024.0, why);
        }
        bool dup = false; for (int j = 0; j < k; j++) if (out[j] == chosen) dup = true;
        if (!dup) out[k++] = chosen;
    }
    for (int i = 0; i < core::cfg.nDebugPreload && k < 12; i++) {           // testing: keep these models loaded too
        bool have = false; for (int j = 0; j < k; j++) if (out[j] == core::cfg.debugPreload[i]) have = true;
        if (!have) { out[k++] = core::cfg.debugPreload[i]; addToRace(core::cfg.debugPreload[i]); log("[opponents] debug: also preloading %s", nameOf(core::cfg.debugPreload[i])); }
    }
    memcpy(want, out, k * 4); *(int*)(pre + kPreWantedN) = k;
    g_nWritten = k; memcpy(g_written, out, k * 4);
    log("[opponents] race %d loads %d opponent cars (%.1f MB, its own cars needed %.1f MB)", ev, k, g_raceKB / 1024.0, origKB / 1024.0);
}
// DebugSpawnWait: the preloader's lists - the LO car models it still wants and the ones it has
// loaded. The loading screen ends when the wanted list is loaded, so a wanted car that never shows
// up in the loaded list is what an endless loading screen is.
static void logPreload(uint8_t* pre) {
    static DWORD last;
    DWORD now = GetTickCount(); if (now - last < 2000) return; last = now;
    int wn = *(int*)(pre + kPreWantedN), hn = *(int*)(pre + 0xC8);
    const int* want = (const int*)(pre + kPreWanted), * have = (const int*)(pre + kPreLoaded);
    char w[200] = "", h[200] = ""; int k = 0;
    for (int i = 0; i < 12 && i < wn; i++) k += snprintf(w + k, sizeof w - k, " %d", want[i]);
    k = 0;
    for (int i = 0; i < 12 && i < hn; i++) k += snprintf(h + k, sizeof h - k, " %d", have[i]);
    log("[opponents] preloader: wants %d [%s ], has %d [%s ], HI %d", wn, w, hn, h, *(int*)(pre + kPreHiCar));
}

// DebugSpawnWait: the race's own state (race object +0xE8, 0xb = race running) and the loading
// screen's "world is ready" flag, logged whenever they change. An endless loading screen is a race
// state that never gets there. `slow` also logs every 2 s while the preloader runs, so a stuck load
// shows up as a line that never changes.
static int g_lastRaceState = -1;
static uint8_t* g_racers;                                          // racers object the game handed us
static uint8_t* g_pre;                                             // preloader object
static void watchRaceState(bool slow) {
    if (!core::cfg.writeLog) return;                               // no file, no sampling
    static DWORD last;
    DWORD now = GetTickCount();
    u32 root = core::deref(kRootPtr); if (!root || !core::readable(root + 0x271128)) return;
    int st = *(int*)(root + 0x271128);
    u32 ctx = core::deref(0x010EC5F0);
    int ready = -1;
    if (ctx && core::readable((const void*)ctx, 1)) ready = *(uint8_t*)ctx;
    bool changed = st != g_lastRaceState, due = slow && now - last >= 2000;
    if (!changed && !due) return;
    if (changed) g_lastRaceState = st;
    if (due) last = now;
    {
        int rac = -1, qn = -1, inuse = -1, spawn3 = -1, want = -1, have = -1;
        if (core::readable(root + 0x270A40 + 0xE8)) rac = *(int*)(root + 0x270A40 + 0xE8);
        u32 q = core::deref(kRacerMsgs);
        if (q && core::readable(q + 0x10)) qn = *(int*)(q + 0x10);
        if (g_racers && core::readable(g_racers + 0x3040)) {
            inuse = *(int*)(g_racers + 0x3040); spawn3 = 0;
            for (int i = 0; i < 16; i++) {
                const uint8_t* sl = g_racers + 0x3050 + i * kSlotStride;
                if (core::readable(sl + 0x1A74) && *(const int*)(sl + 0x1A74) == 3) spawn3++;
            }
        }
        if (g_pre && core::readable(g_pre + kPreWantedN)) { want = *(int*)(g_pre + kPreWantedN); have = *(int*)(g_pre + 0xC8); }
        log("[load] race state %d, world ready %d, event %d, racer array %d, queued %d, slots st3 %d, in use %d, preload %d/%d",
            st, ready, *(int*)(root + kRootCurrentEvent), rac, qn, spawn3, inuse, have, want);
    }
}

static void __thiscall hkPreload(uint8_t* pre) {
    g_pre = pre;
    remapPreload(pre);
    oPreload(pre);
    if (core::cfg.debugSpawnWait && core::cfg.writeLog) logPreload(pre);
    watchRaceState(true);
}

void tick() { watchRaceState(false); }

// New car for one opponent of the race being loaded (racer = participant id).
static Pick* choose(int racer, int car, int paint, const cars::Car* orig, const cars::Car* me, int ownKB = 0) {
    (void)me;
    DWORD now = GetTickCount();
    int ev = currentEvent();
    if (!g_raceOn || ev != g_raceEvent) {
        int budget = core::cfg.opponentMemMB * 1024; if (ownKB > budget) budget = ownKB;
        char how[96]; snprintf(how, sizeof how, "its own opponent cars need %.1f MB", ownKB / 1024.0);
        startRace(ev, budget, how);
    }
    else if (now - g_lastPick > 8000) for (int i = 0; i < g_nMap; i++) g_map[i].used = false;   // same race again
    g_lastPick = now;
    Pick* p = newPick(racer);
    bool debugKeep = false;
    for (int i = 0; i < core::cfg.nDebugKeepRacers; i++) if (core::cfg.debugKeepRacers[i] == racer) debugKeep = true;
    if (g_keepRace || debugKeep) {
        *p = { racer, car, car, paint, now, g_raceEvent };
        addToRace(car);
        log("[opponents] racer %d keeps %s - race %d is in KeepOpponentsIn", racer, orig->name, g_raceEvent);
        return p;
    }
    int pick = 0; const char* why = "";
    for (int i = 0; i < core::cfg.nDebugForce; i++)                            // testing: fixed car per racer
        if (core::cfg.debugForceRacer[i] == racer) { pick = core::cfg.debugForceCar[i]; why = " - forced"; }
    for (int i = 0; i < g_nMap && !pick; i++)
        if (g_map[i].original == car && !g_map[i].used) { g_map[i].used = true; pick = g_map[i].chosen; why = " - preloaded"; }
    if (!pick) pick = pickCar(car, &why);
    int newPaint = core::cfg.randomPaint ? randomPaint() : 0;
    if (pick == car && !newPaint) newPaint = paint;
    *p = { racer, car, pick, newPaint, now, g_raceEvent };
    log("[opponents] racer %d: %s -> %s (%.1f MB, race %.1f of %.1f MB)%s", racer, orig->name, nameOf(pick),
        modelKB(pick) / 1024.0, g_raceKB / 1024.0, g_budgetKB / 1024.0, why);
    return p;
}

static bool swappable(int pid, int car, int driver, const cars::Car*& orig, const cars::Car*& me) {
    orig = cars::find(car); me = cars::find(g_player);
    return core::cfg.randomOpponents && orig && me && car != g_player && pid > 0
        && !(core::cfg.keepMostWanted && driver == kBossDriver) && !isLocalPid(pid);
}

// Memory the race's own opponent cars need: every "spawn racer" message waiting in the queue
// (the whole grid is queued at once), each different car counted once.
static int queuedOwnKB(const uint8_t* msg) {
    u32 q = core::deref(kRacerMsgs); if (!q || !core::readable(q + 0x10, 12)) return 0;
    int n = *(int*)(q + 0x10); u32 arr = *(u32*)(q + 0x18);
    if (n <= 0 || n > 1024 || !core::readable(arr, n * 8)) return 0;
    int seen[32], ns = 0, kb = 0;
    for (int i = 0; i < n; i++) {
        const uint8_t* m = *(const uint8_t**)(arr + i * 8);
        if (!core::readable(m, 0x54) || *(const u32*)m != *(const u32*)msg || (*(const u32*)(m + 0x50) & 4)) continue;
        int pid = *(const int*)(m + 0x08), car = *(const int*)(m + 0x0C);
        if (pid <= 0 || isLocalPid(pid) || car <= 0) continue;
        bool dup = false; for (int j = 0; j < ns; j++) if (seen[j] == car) dup = true;
        if (dup || ns >= 32) continue;
        seen[ns++] = car; kb += modelKB(car);
    }
    return kb;
}

// Queued "spawn racer" message: swap the car here, before the game turns it into a vehicle (and
// before it checks the race's car model limit). The decision is remembered per racer.
typedef void (__thiscall* SpawnFn)(void*, uint8_t*);
static SpawnFn oSpawn;

// What SpawnRacer (0x595EB0) is about to do with this message, checked here first. It postpones the
// spawn - and the message is dropped, not retried (0x596880 empties the queue after one pass) - while
// more than 11 racers are waiting to spawn, or while the race already has more than 11 car models and
// this car's model is not one of them. That is what an endless loading screen is. Models come in one
// per frame, so the second case is usually just timing; when it is not, the racer gets a car the race
// already has (new paint), which is the only way the race can start at all.
struct SpawnWait { int pid, car; DWORD last; int logged; };
static SpawnWait g_wait[16]; static int g_nWait; static int g_waitEvent;

// DebugSpawnWait: what the game's own slot pickers see - which slot a spawn would get, and the
// state of every racer slot and of the car-model table. Slot: +0x19 active byte, +0x1A40 flags,
// +0x1A74 state (1/5 free, 4 pending, ...), +0x1A80 participant id, +0x1A34 driver.
static void dumpRacers(uint8_t* racers) {
    typedef int (__fastcall* SlotFn)(void*);
    int freeSlot = ((SlotFn)FindFreeSlot.addr)(racers);
    int pendSlot = ((SlotFn)FindPendingSlot.addr)(racers);
    char s[400] = "", m[200] = "";
    int k = 0;
    for (int i = 0; i < 16 && k < (int)sizeof s - 60; i++) {
        const uint8_t* sl = racers + 0x3050 + i * kSlotStride;
        int st = *(const int*)(sl + 0x1A74), pid = *(const int*)(sl + 0x1A80);
        unsigned fl = *(const unsigned*)(sl + 0x1A40);
        if (!sl[0x19] && !pid && !st && !fl) continue;
        k += snprintf(s + k, sizeof s - k, " %d:st%d/on%d/pid%d/f%X", i, st, sl[0x19], pid, fl);
    }
    k = 0;
    for (int i = 0; i < 16 && k < (int)sizeof m - 40; i++) {
        int car = *(const int*)(racers + kRacerModelTable + i * 8);
        if (car <= 0) continue;
        k += snprintf(m + k, sizeof m - k, " %d/k%X", car, *(const int*)(racers + kRacerModelTable + i * 8 + 4));
    }
    log("[opponents] racers %08X: free slot %d, pending slot %d, %d in use list | slots:%s | models:%s",
        (unsigned)(size_t)racers, freeSlot, pendSlot, *(const int*)(racers + 0x3040), s, m);
}

static int loadedCar(uint8_t* racers) {          // a car model the race already has in its slots
    const int* t = (const int*)(racers + kRacerModelTable);
    int other = 0, any = 0;
    for (int i = 0; i < 16; i++) {
        int c = t[i * 2]; if (c <= 0) continue;
        if (core::cfg.notMyCar && c == g_player) { if (!any) any = c; continue; }
        if (inRace(c)) return c;                 // one ARO picked for this race
        if (!other) other = c;
        if (!any) any = c;
    }
    return other ? other : any;                  // last resort: your car - it is always loaded
}

static void theGameWouldWait(uint8_t* racers, int pid, Pick* p) {
    typedef int (__fastcall* NumFn)(void*);
    typedef char (__thiscall* HasFn)(void*, int, int);
    int models = ((NumFn)LoadedModels.addr)(racers);
    int waiting = ((NumFn)RacersWaiting.addr)(racers);
    bool has = ((HasFn)ModelLoaded.addr)(racers, pid, p->chosen) != 0;
    DWORD now = GetTickCount();

    if (g_waitEvent != g_raceEvent) { g_waitEvent = g_raceEvent; g_nWait = 0; }
    SpawnWait* w = nullptr;
    for (int i = 0; i < g_nWait; i++) if (g_wait[i].pid == pid) { w = &g_wait[i]; break; }
    if (!w) { if (g_nWait >= 16) return; w = &g_wait[g_nWait++]; *w = { pid, 0, 0, 0 }; }
    if (w->car != p->chosen) { w->car = p->chosen; w->logged = 0; }
    if (core::cfg.debugSpawnWait && now - w->last > 1000) {
        w->last = now;
        log("[opponents] spawn racer %d %s: %d car models in the race, %d racers waiting, its model loaded: %s",
            pid, nameOf(p->chosen), models, waiting, has ? "yes" : "no");
        dumpRacers(racers);
    }
    if (models > 11 && !has) {
        int have = loadedCar(racers);
        if (have && have != p->chosen) {
            log("[opponents] racer %d: %d car models in the race already - %s instead of %s",
                pid, models, nameOf(have), nameOf(p->chosen));
            p->chosen = have; w->car = have; w->logged = 0;
        }
    }
    else if (waiting > 11 && now - w->logged > 5000) {
        w->logged = now;
        log("[opponents] %d racers are waiting to spawn - the game allows 12, so this race cannot start", waiting);
    }
}

static void __thiscall hkSpawn(uint8_t* racers, uint8_t* msg) {
    g_racers = racers;
    if (msg && core::readable(msg, 0x54) && !(*(u32*)(msg + 0x50) & 4)) {
        int pid = *(int*)(msg + 0x08), car = *(int*)(msg + 0x0C), paint = *(int*)(msg + 0x10), driver = *(int*)(msg + 0x14);
        const cars::Car* orig; const cars::Car* me;
        if (swappable(pid, car, driver, orig, me)) {
            learnPaint(paint, car);
            DWORD now = GetTickCount();
            Pick* p = findPick(pid, car);
            if (p && now - p->at < 60 * 1000) p->at = now;            // retry of the same message, or cutscene -> race
            else p = choose(pid, car, paint, orig, me, (!g_raceOn || currentEvent() != g_raceEvent) ? queuedOwnKB(msg) : 0);
            theGameWouldWait(racers, pid, p);
            *(int*)(msg + 0x0C) = p->chosen;
            *(int*)(msg + 0x10) = p->paint;
        }
    }
    oSpawn(racers, msg);
}

static int __thiscall hkSet(uint8_t* self, int slot, int car, int paint, int flag) {
    unsigned ret = (unsigned)__builtin_return_address(0);
    if (slot < 0 || slot >= 32) return oSet(self, slot, car, paint, flag);
    noteCaller(ret, slot, car, self, __builtin_frame_address(0));
    if (isPlayerSlot(self, slot)) {
        if (car != g_player) { const cars::Car* c = cars::find(car); log("[player] %s (%s)", c ? c->name : "?", c ? cars::className(c->cls) : "?"); }
        g_player = car;
        return oSet(self, slot, car, paint, flag);
    }
    int racer = *(int*)(self + slot * kSlotStride + kSlotPlayerId);
    const cars::Car* orig; const cars::Car* me;
    if (!swappable(racer, car, *(int*)(self + slot * kSlotStride + kSlotDriver), orig, me)) {
        if (core::cfg.logCallers && racer != -1) log("[opponents] slot %d keeps %d (%s)", slot, car, orig ? orig->name : "?");
        return oSet(self, slot, car, paint, flag);
    }
    DWORD now = GetTickCount();
    int state = *(int*)(self + slot * kSlotStride + kSlotState);              // 1 = fresh spawn, 3 = respawn
    Pick* p = findPick(racer, car);
    // respawns always get the same car; a fresh spawn reuses it only right after (spawn message, cutscene -> race)
    if (p && (state != 1 || now - p->at < 60 * 1000)) p->at = now;
    else { learnPaint(paint, car); p = choose(racer, car, paint, orig, me); }
    return oSet(self, slot, p->chosen, p->paint, flag);
}

bool install() {
    g_rng ^= GetTickCount() * 2654435761u;
    oSet = (SetSlotFn)core::hook(SetSlotVehicle, 5, (void*)hkSet, "opponent cars");
    if (oSet) oSpawn = (SpawnFn)core::hook(SpawnRacer, 6, (void*)hkSpawn, "opponent spawn messages");
    if (oSet) oPreload = (PreloadFn)core::hook(PreloadUpdate, 10, (void*)hkPreload, "opponent car preload");
    int n; const cars::Car* all = cars::all(&n);                      // read every racer car's model size once
    int big = 0; for (int i = 0; i < n; i++) if (modelKB(all[i].id) > 12 * 1024) big++;
    log("[opponents] car memory read for %d cars (%d big modded models), OpponentMemoryMB %d", n, big, core::cfg.opponentMemMB);
    return oSet != nullptr;
}

}  // namespace opponents
