#include "races.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static bool expect(std::initializer_list<int> ids) {
    int actual[races::kMaxPins];
    if (races::pins(actual) != static_cast<int>(ids.size())) return false;
    int i = 0;
    for (int id : ids) if (actual[i++] != id || !races::pinned(id)) return false;
    return true;
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    char path[MAX_PATH];
    DWORD n = GetFullPathNameA(argv[2], MAX_PATH, path, nullptr);
    if (!n || n >= MAX_PATH) return 2;
    races::loadPins(path);
    bool ok = false;
    if (!std::strcmp(argv[1], "write")) {
        ok = expect({}) && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES;
        races::togglePin(-1);
        races::clearPins();
        ok = ok && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES;
        for (int i = 1; i <= 9; ++i) races::togglePin(i);
        ok = ok && expect({1,2,3,4,5,6,7,8}) && !races::pinned(9);
        races::togglePin(3);
        races::togglePin(9);
        ok = ok && expect({1,2,4,5,6,7,8,9}) && !races::pinSaveFailed();
        races::movePin(1, -1);
        races::movePin(9, 1);
        races::movePin(3, 1);
        races::movePin(2, 2);
        ok = ok && expect({1,2,4,5,6,7,8,9});
        races::movePin(2, -1);
        races::movePin(8, 1);
        ok = ok && expect({2,1,4,5,6,7,9,8}) && !races::pinSaveFailed();
    } else if (!std::strcmp(argv[1], "reload-clear")) {
        ok = expect({2,1,4,5,6,7,9,8});
        races::clearPins();
        ok = ok && expect({}) && !races::pinSaveFailed();
    } else if (!std::strcmp(argv[1], "cleared")) {
        ok = expect({});
    } else if (!std::strcmp(argv[1], "malformed")) {
        ok = expect({8,4,2,2147483647});
    } else if (!std::strcmp(argv[1], "write-error")) {
        races::togglePin(4);
        ok = expect({4}) && races::pinSaveFailed();
    }
    std::printf("%s pins %s\n", ok ? "PASS" : "FAIL", argv[1]);
    return ok ? 0 : 1;
}
