// opponents.h - which cars race against you.
#pragma once

namespace opponents {

bool install();
void tick();                                    // worker thread: logs the race state if Log=1

enum Mode { SameClass = -1, RealWorld = -2 };   // or a class number 0..6
int  mode();
void setMode(int m);

}  // namespace opponents
