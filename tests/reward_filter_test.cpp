#include "races.h"
#include <cstdio>

int main() {
    using races::hasAvailablePart;
    for (int mine = 0; mine <= 1; ++mine)
        for (int unlocked = 0; unlocked <= 1; ++unlocked)
            for (int reward = 0; reward <= 3; ++reward)
                for (int completed = 0; completed <= 1; ++completed) {
                    const bool expected = mine && unlocked && reward != 0 && !completed;
                    if (hasAvailablePart(mine, unlocked, reward, completed) != expected) {
                        std::fprintf(stderr, "FAIL mine=%d unlocked=%d reward=%d completed=%d\n",
                                     mine, unlocked, reward, completed);
                        return 1;
                    }
                }
    if (hasAvailablePart(true, true, -1, false)) return 1;
    std::puts("PASS part-reward eligibility");
}
