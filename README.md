# All Races Open [ARO]

![All Races Open [ARO]](assets/banner.jpg)

By freemanHL

A mod for Need for Speed Most Wanted (2012) on PC

Normally each car only gets its own few races. ARO opens every race to every car and adds an F5 menu to find and pick races

## What it does

- Opens the race list to every car; see Known issues for event and opponent limitations
- The map shows the 20 races closest to you
- Parts still only come from winning a race in the car it was made for
- F5 menu lists races by name, type, and distance
- The “Unlocks a part” filter shows available upgrade races for your current car without changing what the game awards.
- Search and filter races or pin up to 8 to the top of EasyDrive > Races. Pick a pin in the dropdown and use “Move up” or “Move down” to reorder it. Pin order is saved between launches in `scripts/ARO-state.ini`; “Clear all” clears the saved pins too.
- Mouse, keyboard, and supported XInput controllers
- Choose your opponents from your class or any class or a real world match with similar power to weight
- Most Wanted races and jack spots and parked cars are left alone

## Screenshots

| | |
|---|---|
| ![F5 menu with every race](assets/menu.png) | ![Choosing opponents](assets/opponents.png) |
| ![Only your car's races](assets/my-car-races.png) | ![Filter by race type](assets/filter-sprint.png) |
| ![Sort by name](assets/sort-by-name.png) | ![Search and pin a race](assets/search-pin.png) |
| ![Eight races pinned](assets/pinning.png) | ![Pinned races in EasyDrive](assets/easydrive-pins.png) |

## Download

Get the install ZIP from the [latest GitHub release](https://github.com/dougbug589/All-Races-Open-ARO/releases/latest), not the GitHub-generated source archives. Older builds are also available on [NFSMods](https://nfsmods.xyz/mod/8182).
The ZIP includes `scripts/ARO.asi`, `scripts/ARO.ini`, and ThirteenAG's [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (`dinput8.dll`).

## Install

1. Extract the `scripts` folder beside `NFS13.exe`. If there is no ASI loader in your setup, also copy the bundled `dinput8.dll` beside the executable. Don't overwrite an existing proxy DLL without backing it up and checking what installed it.
2. On Linux or Steam Deck set the launch options to `WINEDLLOVERRIDES="dinput8=n,b" %command%`

When upgrading, back up your old INI, replace both `scripts/ARO.asi` and `scripts/ARO.ini`, then reapply your custom settings.

Press F5 in free roam to open the menu or L3+R3 on a supported XInput controller.

If F5 doesn't work on your keyboard pick another key with `MenuKey` in `scripts/ARO.ini` like `MenuKey=Insert`  
Use the arrows and Enter or the D-pad and A to move and pick and Esc or B to close  
The game ignores your keys and buttons while the menu is open  
Settings live in `scripts/ARO.ini`  
Play offline with mods

ARO saves pin changes when you make them. There is no race or performance log; only if you add `Log=1` to `scripts/ARO.ini` does ARO write `scripts/ARO.log` for a bug report.

Made and tested on CachyOS with an NVIDIA GPU using the proton-cachyos-slr runner

## Known issues

- The AI doesn't get faster in a faster car so opponents can fall behind
- Swapping their cars or giving them the Most Wanted boss driver didn't help
- The speed limit seems to sit somewhere in each race's settings and hasn't been found yet
- EasyDrive only shows 8 races so you can pin 8 at most
- Get To Callahan and Round Trip keep their original opponents rather than risk an endless load. The default `KeepOpponentsIn=2189981,2193106` preserves that safeguard.
- v1.3.1 reverted the opponent-loading change from v1.3. Separate reports about crashes in individual races and the Windows FPS improvement still need testing.

## Troubleshooting

- **Menu doesn't open:** In free roam, try the keyboard first. On a laptop, try Fn+F5 or set `MenuKey=Insert` under `[ARO]`. Check the file paths above. If you use NFS13Fix, one player reported the keyboard/menu started working with `StandInCar=0` in `NFS13Fix.ini`; this is a compatibility workaround, not a controller fix.
- **Keyboard works, controller doesn't:** Keep using the keyboard and report the controller model, whether the game itself sees it, Steam Input status, and any controller wrappers. Include whether L3+R3 fails to open the menu or navigation also fails when opened with F5.
- **Race hangs or crashes:** Retry the same event in the same car with `RandomOpponents=0` under `[ARO]` and restart the game after editing. Report the event, car, checkpoint or loading stage, opponent setting, and whether a modded `GAMEPLAY.BNDL` is installed. This setting keeps original opponents; it isn't a confirmed fix for every crash.
- **Reporting a bug:** Add `Log=1` under `[ARO]`, restart, reproduce once, and attach `scripts/ARO.log` to a [GitHub issue](https://github.com/dougbug589/All-Races-Open-ARO/issues/new). Include your ARO version and whether you're on Windows or Proton. Turn logging off afterwards.

## Plans

- AI that keeps up with your car
- Custom number of laps and opponents

## Building

You need `mingw-w64-gcc`  
Run `./build.sh` and the files end up in `dist/scripts/`  
`tools/gen_cars.py` rebuilds the car list from the game files  
Notes on the game internals are in `NOTES.md`

## AI use

This mod was made with a lot of help from AI (Claude by Anthropic)

- Claude wrote most of the code and figured out how the game handles races and opponents and wrote these docs
- I came up with the idea and the features and decided what goes in and tested every build in game and found the bugs and checked every fix

Everything here was played and tested by me but most of it was written by AI

## Credits

Inspired by [OpenRaces](https://github.com/HungryManticore/MW2012-Open-Races) by HungryManticore. ARO is written from scratch and shares no code with it  
MIT licence  
Uses [Dear ImGui](https://github.com/ocornut/imgui) and [miniz](https://github.com/richgel999/miniz) which are both MIT
