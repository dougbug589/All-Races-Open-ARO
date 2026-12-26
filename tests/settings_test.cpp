#include "core.h"
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    char path[MAX_PATH];
    if (!GetFullPathNameA(argv[1], MAX_PATH, path, nullptr)) return 2;
    core::loadSettings(path);
    const bool empty = std::strstr(argv[1], "empty-") != nullptr;
    const bool custom = std::strstr(argv[1], "custom-") != nullptr;
    const bool ok = custom ? core::cfg.nKeepEvents == 1 && core::cfg.keepEvents[0] == 2191016
        : empty ? core::cfg.nKeepEvents == 0
        : core::cfg.nKeepEvents == 2 && core::cfg.keepEvents[0] == 2189981
          && core::cfg.keepEvents[1] == 2193106;
    if (!ok) {
        std::fprintf(stderr, "%s: expected %s, got %d protected events\n", argv[1],
                     custom ? "custom override" : empty ? "no overrides" : "both race safeguards", core::cfg.nKeepEvents);
        return 1;
    }
    const bool defaults = !empty && !custom;
    if (core::keepsOriginalOpponents(2189981) != defaults ||
        core::keepsOriginalOpponents(2193106) != defaults ||
        core::keepsOriginalOpponents(2191016) != custom) {
        std::fprintf(stderr, "%s: incorrect per-event original-opponent indicator\n", argv[1]);
        return 1;
    }
    std::printf("PASS %s\n", argv[1]);
}
