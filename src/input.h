// input.h - lets the menu take the keyboard and gamepad away from the game while it is open.
#pragma once
#include <windows.h>
#include <xinput.h>

namespace input {

void install();                          // as early as possible (before the game looks up XInput)
void patchGame();                        // after the game code is unpacked: catch pointers it already looked up
void block(bool on);                     // true: the game sees no keys and a centred, idle gamepad
bool padCached(int index, WORD* buttons, BYTE* left, BYTE* right);   // last state the game read, no driver call
bool anyHeld();                          // any gamepad button or keyboard key still held?

}  // namespace input
