// Ordered EasyDrive pins. Only startup and menu actions touch the state file.
#include "races.h"
#include <windows.h>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace races {
namespace {
SRWLOCK pinLock = SRWLOCK_INIT;
int ids[kMaxPins], count;
char statePath[MAX_PATH];
bool saveFailed;

int indexOf(int id) { // caller holds pinLock
    for (int i = 0; i < count; ++i) if (ids[i] == id) return i;
    return -1;
}

// Only the menu thread writes after startup. Snapshot before disk I/O so the
// game thread never waits on a file write when it builds EasyDrive rows.
void savePins() {
    int snapshot[kMaxPins];
    const int n = pins(snapshot);
    char value[kMaxPins * 12 + 1] = {};
    size_t used = 0;
    for (int i = 0; i < n; ++i)
        used += std::snprintf(value + used, sizeof value - used, "%s%d", i ? "," : "", snapshot[i]);
    saveFailed = !statePath[0] || !WritePrivateProfileStringA("EasyDrive", "Pins", value, statePath);
}
} // namespace

void loadPins(const char* path) { // before installing hooks or starting the menu
    statePath[0] = '\0';
    if (path && std::strlen(path) < sizeof statePath) std::strcpy(statePath, path);
    char value[512] = {};
    if (statePath[0]) GetPrivateProfileStringA("EasyDrive", "Pins", "", value, sizeof value, statePath);
    AcquireSRWLockExclusive(&pinLock);
    count = 0;
    for (char* p = value; *p && count < kMaxPins;) {
        char* next = std::strchr(p, ',');
        if (next) *next = '\0';
        char* end;
        errno = 0;
        const long id = std::strtol(p, &end, 10);
        while (*end == ' ' || *end == '\t') ++end;
        if (!*end && errno != ERANGE && id > 0 && id <= INT_MAX && indexOf(static_cast<int>(id)) < 0)
            ids[count++] = static_cast<int>(id);
        if (!next) break;
        p = next + 1;
    }
    ReleaseSRWLockExclusive(&pinLock);
    saveFailed = false;
}

int pins(int* out) {
    AcquireSRWLockShared(&pinLock);
    const int n = count;
    std::memcpy(out, ids, n * sizeof(int));
    ReleaseSRWLockShared(&pinLock);
    return n;
}

bool pinned(int evId) {
    AcquireSRWLockShared(&pinLock);
    const bool found = indexOf(evId) >= 0;
    ReleaseSRWLockShared(&pinLock);
    return found;
}

void togglePin(int evId) {
    if (evId <= 0) return;
    AcquireSRWLockExclusive(&pinLock);
    const int i = indexOf(evId);
    bool changed = true;
    if (i >= 0) {
        for (int j = i + 1; j < count; ++j) ids[j - 1] = ids[j];
        --count;
    } else if (count < kMaxPins) {
        ids[count++] = evId;
    } else {
        changed = false;
    }
    ReleaseSRWLockExclusive(&pinLock);
    if (changed) savePins();
}

void movePin(int evId, int direction) {
    if (direction != -1 && direction != 1) return;
    AcquireSRWLockExclusive(&pinLock);
    const int from = indexOf(evId), to = from + direction;
    const bool changed = from >= 0 && to >= 0 && to < count;
    if (changed) {
        ids[from] = ids[to];
        ids[to] = evId;
    }
    ReleaseSRWLockExclusive(&pinLock);
    if (changed) savePins();
}

void clearPins() {
    AcquireSRWLockExclusive(&pinLock);
    const bool changed = count != 0;
    count = 0;
    ReleaseSRWLockExclusive(&pinLock);
    if (changed) savePins();
}

bool pinSaveFailed() { return saveFailed; } // menu thread only
} // namespace races
