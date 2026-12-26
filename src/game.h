// game.h - what ARO knows about NFS13.exe (Steam build, 13,684,056 bytes). See NOTES.md for how each was found.
#pragma once
#include <stdint.h>

namespace game {

using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t;

// ---- globals ----
constexpr u32 kRootPtr      = 0x0117F0F0;  // main game-logic object
constexpr u32 kRootPtrAlt   = 0x01177868;  // second pointer to the event-table owner
constexpr u32 kNetPtr       = 0x010EDAD0;  // network/player registry
constexpr u32 kPosMgrPtr    = 0x010EDAF0;  // world-location manager

// ---- root object offsets ----
constexpr u32 kRootEventTable = 0x14C84;   // {attrib handle, offset} of the EasyDrive event table
constexpr u32 kRootEdTable    = 0x14C08;   // "this" for the EasyDrive classifier calls
constexpr u32 kRootEventDb    = 0x2F3FC;   // -> event database; [db+4] = lookup object
constexpr u32 kRootPlayerCar  = 0x2F3DC;   // -> player vehicle owner
constexpr u32 kRootPlayer     = 0x2F480;   // -> player object; position at +0x2CD50
constexpr u32 kPlayerPos      = 0x2CD50;
constexpr u32 kRootUnlocks    = 0x29200;   // event-unlock state
constexpr u32 kRootRaceProgress = 0x2F454; // profile used by the EasyDrive completion checks
constexpr u32 kRootCurrentEvent = 0x2F6F8;  // id of the event being loaded/run (390703 = free roam)
constexpr int kFreeRoamEvent = 390703;

// ---- event table (per EasyDrive entry) ----
// table: +0x10 record pointer array, +0x14 u16 count
// record: +0x0C key, +0x10 car array, +0x14 u16 car count
// car entry (0x2C bytes): +0x0C car id, +0x24 u16 part reward, +0x2A difficulty
constexpr u32 kCarEntrySize = 0x2C;

// ---- event records (lookup object +0x11C/+0x120 -> table of record pointers) ----
// +0x00 attrib collection, +0x08 class hash, +0x14 goal text id, +0x18 event id, +0x1C mode,
// +0x5C event-table key, +0x84 name text id, +0xA4 type text id, +0xEA listed flag, +0xEB "seen" flag
constexpr u32 kRaceRecordHash = 0x47CC3B90;
constexpr int kModeRace = 730000, kModeSpeedRun = 955569, kModeAmbush = 390185;
constexpr u32 kAttrEasyDriveEvent = 0x5F3F3;

// ---- racer slots (SetSlotVehicle "this") ----
constexpr u32 kSlotStride   = 0x1C40;
constexpr u32 kSlotPlayerId = 0x4AD0;      // this + slot*stride + ...: race participant id (-1 = not racing, 0 = you)
constexpr u32 kSlotDriver   = 0x3050 + 0x1A34;
constexpr u32 kSlotState    = 0x3050 + 0x1A74;  // 1 = fresh spawn, 3 = respawn (seen in logs)
constexpr int kBossDriver   = 1442225;     // Most Wanted boss racer driver profile

// ---- functions (address, expected first bytes) ----
struct Fn { u32 addr; const char* sig; };   // sig: hex bytes the function must start with
constexpr Fn SetSlotVehicle   { 0x00595B60, "83EC10535556 8B742420 8BEE 69ED401C" };
constexpr Fn SpawnRacer       { 0x00595EB0, "558BEC83E4F0B8C41C0000" };  // (racers; msg) queued "spawn racer" message
constexpr u32 kRacerMsgs = 0x010EDB2C;     // [this]: racer message queue, +0x10 count, +0x18 array of {msg*, ?} (8 bytes)
constexpr Fn LoadedModels     { 0x00574080, "81EC80000000" };          // (racers) -> different car models in the 16 slots
constexpr Fn ModelLoaded      { 0x00571B20, "83EC08535556" };          // (racers; pid, car) -> bool, that car's model is in a slot
constexpr Fn RacersWaiting    { 0x00573090, "33C056 81C1904A0000" };   // (racers) -> racers still waiting to spawn
constexpr Fn LoadFinished     { 0x00473570, "5356578BF1" };            // (session) called once the loading screen's world is ready
constexpr Fn FindFreeSlot     { 0x00573050, "33C081C1C44A0000" };      // (racers) -> slot not in use (state 1 or 5), else -1
constexpr Fn FindPendingSlot  { 0x00579C50, "53565733C08D99C44A0000" }; // (racers) -> slot in state 4 not yet taken, else -1
constexpr u32 kRacerModelTable = 0x428;    // racers +: 16 x {car id, kind}; 0 = free. SpawnRacer refuses a new
                                           // model when 12 are in it, and the message is retried every frame.
// spawn message: +0x08 participant id, +0x0C car, +0x10 paint, +0x14 driver, +0x50 flags (bit 2: other path)
// Racer cars load one at a time (queue at racers+0x0C, state 4 = loaded) into a fixed memory pool of
// about 54 MB for the opponents' VEH_<id>_LO.BNDL models. A car that doesn't fit waits forever
// (endless loading screen). SpawnRacer also wants fewer than 12 different models in the 16 slots.
// Vehicle preloader: during the loading screen the game loads every opponent car of the event
// (VEH_<id>_LO.BNDL) plus your car (HI). 0x75C1C0 (a vtable method, runs every frame) rebuilds the
// wanted LO list from the event's opponents when the event changes, then calls PreloadUpdate, which
// loads what is wanted and releases what is not. Cars swapped only at spawn come on top of these.
constexpr Fn PreloadUpdate    { 0x00757F10, "51568BF18B860C010000" };  // (preloader)
constexpr u32 kPreLoaded   = 0x98;         // preloader +: loaded LO cars [12], count at +0xC8
constexpr u32 kPreWanted   = 0xCC;         // wanted LO cars [12]
constexpr u32 kPreWantedN  = 0xFC;
constexpr u32 kPreHiCar    = 0x108;        // your car (HI model)
constexpr Fn EventLookup      { 0x006E5DC0, "53558B6C2410" };          // (lk; out[2], evId)
constexpr Fn EventLocation    { 0x006E56F0, nullptr };                 // (lk; out[2], evId)
constexpr Fn PositionOf       { 0x0053C020, nullptr };                 // (posMgr; handle) -> float*
constexpr Fn AwardParts       { 0x006E65E0, "5155568BF1" };            // post-event rewards
constexpr Fn CarEventList     { 0x006ECD70, "83EC0C558BE9" };          // (this; out, car)
constexpr Fn EventMember      { 0x006ECA10, "8B417C8B8980000000" };    // (this; key, car, flag)
constexpr Fn EventDifficulty  { 0x006F0980, "8B44240883EC08" };        // (lk; root, ev, car)
constexpr Fn EventMinDiff     { 0x006F0A20, "8B44240883EC08" };        // (lk; root, ev)
constexpr Fn EventRewardType  { 0x006F0B60, "8B44240883EC08" };        // (lk; root, ev, car)
constexpr Fn NewEventsFlag    { 0x00702710, "83EC2C5355" };            // (this) car-event state
constexpr Fn MarkersPlace     { 0x0074A600, "558BEC83E4F0" };          // (this)
constexpr Fn MarkersUpdate    { 0x00755220, "83EC0C5356" };            // (this)
constexpr Fn MarkersRemoveFar { 0x00755160, "83EC085556" };            // (this)
constexpr Fn EdRowsBuild      { 0x00806E70, "81EC9C000000" };          // EasyDrive rows (8 max)
constexpr Fn EdFilter         { 0x00806CB0, "83EC10" };                // (this; evId) -> bool
constexpr Fn HasAttr          { 0x00AC54C0, nullptr };                 // (coll; key) -> bool
constexpr Fn EventUnlocked    { 0x0068F190, nullptr };                 // (unlocks; evId) -> bool
constexpr Fn EventIsNew       { 0x006F9FA0, nullptr };                 // (this; evId) -> bool
constexpr Fn EdCompleted1     { 0x006F3510, nullptr };                 // (edTable; ev, car) -> bool
constexpr Fn EdCompleted2     { 0x006EC6A0, nullptr };                 // (edTable; ev, car) -> bool
constexpr Fn GetCarOwner      { 0x006BF330, nullptr };                 // (owner) -> obj
constexpr Fn GetCarId         { 0x006BA320, nullptr };                 // (obj; out[4])
constexpr Fn NetIsValid       { 0x006A11C0, nullptr };                 // (net; pid) -> bool
constexpr Fn NetIsRemote      { 0x0069FF70, nullptr };                 // (net; pid) -> int (0 = local)

// return addresses that identify callers
constexpr u32 kRetEasyDriveFilter = 0x00806E15;  // EventMember called by the EasyDrive filter
constexpr u32 kRetMarkersRefresh  = 0x00755362;  // MarkersPlace called during a refresh

}  // namespace game
