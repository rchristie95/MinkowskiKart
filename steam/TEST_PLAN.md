# Tests before the release on Steam

First with the folder `steam/content`, added to Steam as a non-Steam game. Later from the branch `test`. Write down the version, the PC and what went wrong. Everything in part 1 to 3 must work before the release.

## 1. Clean computer

A PC or virtual machine with Windows 10 or 11, 64-bit, that never had developer tools or the game.

- [ ] Installed through Steam, the game starts at the first try. (Steam must install the Visual C++ runtime before that.)
- [ ] The folder without Steam and without this runtime: Windows names `MSVCP140.dll` or `VCRUNTIME140.dll`. Then the entry in Steamworks is really needed. After installing the runtime, the game starts.
- [ ] No other DLL is missing.
- [ ] The question of the Windows firewall does not come, or can be answered, and a race in the local network works.
- [ ] Works on an account without administrator rights.
- [ ] Works from a Steam library on another drive, in a folder with spaces and letters like `ü` and `é`.
- [ ] Works without internet and in the offline mode of Steam.
- [ ] Windows shows "Minkowski Kart" and the version in the Task Manager and in the properties of the file.
- [ ] Windows Defender does not complain.

## 2. The game itself

- [ ] First start: window or full screen has the right size, the questions make sense, the name of the player is not the name of the Windows account.
- [ ] The tutorial, then one race on each of the tracks. Look into `stdout.log` for `[error` and missing files.
- [ ] Each item once: warp bubble, asteroid, black hole, rocket boost, photon, superposition, anti-karticle, wormhole, time dilation, Maxwell-Boltzmann.
- [ ] A cup from start to end, time trial, follow the leader, battle, soccer, lap trial, ghost race.
- [ ] Split screen with 2, 3 and 4 players.
- [ ] Two PCs in the local network: create, join, race to the end, one leaves in between.
- [ ] Vulkan and OpenGL. A computer without Vulkan switches to OpenGL by itself.
- [ ] Settings, players and high scores are there after a restart. A player of version 2.3 finds the old players again.
- [ ] Two hours without a crash and without growing memory.
- [ ] Force a crash (kill it with a debug build or ask the programmer): the message is readable, names our issue page, and there is a file `crash-*.dmp` in `%APPDATA%\MinkowskiKart\config-0.10`.

## 3. Steam around the game

Each with Vulkan and with OpenGL, in full screen and in a window.

- [ ] `Shift+Tab` opens and closes the overlay in the menu, in a race and in split screen. The keyboard types into the chat of Steam, not into the game.
- [ ] `F12` makes a picture in Steam, and does nothing else in the game. (In the code of today it also shows the counter of pictures per second. If that is still so, one of the two needs another key.)
- [ ] `Alt+Tab` ten times. Minimise and come back. Win key.
- [ ] Change the resolution, change from full screen to window, unplug the second monitor.
- [ ] Sleep and wake up in a race.
- [ ] After quitting, Steam shows no longer "Running".
- [ ] Quit from the menu, with `Alt+F4` and with "Stop" in Steam.
- [ ] Remote Play Together with one friend, before it is ticked on the store page.
- [ ] Controllers as in [CONTROLLER.md](CONTROLLER.md), cloud as in [CLOUD.md](CLOUD.md).

The game doesn't know when the overlay opens, so it can't pause by itself. That is normal without the SDK.

## 4. Speed, for the system requirements

The requirements in [store_page.md](store_page.md) are only estimates. Measure on at least two computers: an old one with graphics in the processor, and a normal one. On each: Möbius Trip and Black Forest, 1920 x 1080, alone and in split screen, with `--benchmark` and with each graphics preset.

| Computer (processor, graphics, memory, Windows) | Preset | Track | Pictures per second, average | Lowest 1 % |
|---|---|---|---|---|
| | | | | |

- Minimum: the weakest computer that keeps 30 pictures per second with the lowest preset.
- Recommended: one that keeps 60 with the preset that the game chooses itself.

Also write down the memory that the game uses, and the size of the installed folder.
