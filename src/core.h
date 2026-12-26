// core.h - logging, settings, memory helpers and inline hooks.
#pragma once
#include <windows.h>
#include <stdint.h>
#include "game.h"

namespace core {

void logInit(const char* path, bool enabled);
void log(const char* fmt, ...);

struct Settings {
    bool openRaces = true;        // every race for every car
    bool randomOpponents = true;  // swap race opponents' cars
    bool randomPaint = true;
    bool keepMostWanted = true;   // Most Wanted races keep their boss car
    bool uniqueOpponents = true;
    int keepEvents[32] = {};      // KeepOpponentsIn: events whose opponents always keep their cars
    int nKeepEvents = 0;
    int debugKeepRacers[16] = {}; // DebugKeepRacers: participant ids that keep their car (testing only)
    int nDebugKeepRacers = 0;
    int debugPreload[8] = {};      // DebugPreloadExtra: car models always preloaded (testing only)
    int nDebugPreload = 0;
    int debugForceRacer[8] = {};   // DebugForceCar: "racer:car" pairs - one opponent gets a fixed car (testing only)
    int debugForceCar[8] = {};
    int nDebugForce = 0;
    bool debugSpawnWait = false;   // DebugSpawnWait: log what a racer the game won't spawn is waiting for
    int opponentMemMB = 32;       // OpponentMemoryMB: memory for the different opponent car models of one race
    bool notMyCar = true;         // opponents never get the car you drive
    bool fixNewBadge = true;
    bool menu = true;             // F5 overlay
    bool writeLog = false;        // Log: write scripts/ARO.log (diagnostics only, off by default)
    int menuKey = 0x74;           // virtual-key code that opens the menu (VK_F5); MenuKey= in ARO.ini
    char menuKeyName[16] = "F5";
    bool devProbe = false;        // developer memory probe on 127.0.0.1:47777
    bool logCallers = false;      // log who asks for a racer car (jack spot vs race)
};
extern Settings cfg;
void loadSettings(const char* iniPath);
bool keepsOriginalOpponents(int eventId);
const char* modDir();              // folder of ARO.asi, with trailing backslash
const char* gameDir();             // folder of NFS13.exe, with trailing backslash

// memory
bool readable(const void* p, size_t n = 4);
inline bool readable(uint32_t a, size_t n = 4) { return readable((const void*)a, n); }
template <class T> T at(uint32_t a) { return *(T*)a; }
uint32_t deref(uint32_t a);        // 0 if unreadable
bool sigMatches(uint32_t addr, const char* hexSig);

// Inline hook: overwrite `len` bytes at `addr` (whole, position-independent instructions)
// with a jump to `detour`. Returns a callable copy of the original start, or nullptr.
void* hook(const game::Fn& fn, int len, void* detour, const char* name);

}  // namespace core
