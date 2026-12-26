// races.h - opening races to every car, EasyDrive pins and the race list for the menu.
#pragma once
#include <stdint.h>

namespace races {

bool install();               // hooks; call once the game code is unpacked
void tick();                  // worker thread, ~4x a second: keeps the event table opened

struct Race {
    int evId, key, mode, nameId, typeId, goalId;
    float distKm;             // -1 if unknown
    bool mine;                // originally belongs to the car you are driving
    bool availablePart;       // unlocked original event with an unclaimed part
    int nCars; int cars[6];   // original cars
};
constexpr bool hasAvailablePart(bool mine, bool unlocked, int rewardCount, bool completed) {
    return mine && unlocked && rewardCount > 0 && !completed;
}
int  list(Race* out, int max);          // latest snapshot (copied)
int  playerCar();
bool originalFor(int key, int car);     // is `car` one of the race's original cars?
const char* name(int evId);             // the race's name as the game shows it ("" if unknown)

// pins: shown first in EasyDrive > Races (the game's list holds 8 rows)
constexpr int kMaxPins = 8;
void loadPins(const char* path);       // once, before hooks and menu start
int  pins(int* out);
bool pinned(int evId);
// Mutations and save status are menu-thread only.
void togglePin(int evId);
void movePin(int evId, int direction); // -1 toward the top, +1 toward the bottom
void clearPins();
bool pinSaveFailed();

}  // namespace races
