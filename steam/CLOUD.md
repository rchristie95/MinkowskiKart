# Steam Cloud

The game needs no code for this. Steam copies files itself ("Auto-Cloud"). Enter these settings in Steamworks under **Application > Steam Cloud**.

- Byte quota per user: `52428800` (50 MB)
- Number of files per user: `500`

| Root | Subdirectory | Pattern | OS | Recursive |
|---|---|---|---|---|
| `WinAppDataRoaming` | `MinkowskiKart/config-0.10` | `players.xml` | Windows | no |
| `WinAppDataRoaming` | `MinkowskiKart/config-0.10` | `highscore.xml` | Windows | no |
| `WinAppDataRoaming` | `MinkowskiKart/config-0.10/grandprix` | `*.grandprix` | Windows | no |
| `WinAppDataRoaming` | `MinkowskiKart/config-0.10/replay` | `*.replay` | Windows | no |

The paths are those of `FileManager::checkAndCreateConfigDir()`. If the folder ever changes, change it here and in Steamworks, or the players lose their files.

**Left out on purpose:**

| File | Why |
|---|---|
| `config.xml` | Resolution, graphics card and quality are different on each computer |
| `input.xml` | Other controllers on each computer |
| `*.log`, `*.dmp` | Reports about one computer |
| `screenshots`, `cached-textures`, `../MinkowskiKart` | Large, or made again by the game |

## Test before it is switched on for everybody

1. In Steamworks, leave "Enable cloud support for developers only" on, and publish the settings.
2. Open `steam://open/console`, type `testappcloudpaths <AppID>`, and start the game. The console names the files that it finds.
3. On PC 1: create a player with another name, win a race, make a cup, save a replay, and quit. Steam shows that it is synchronising.
4. On PC 2, where the game was never started: start it. Player, high score, cup and replay are there. The graphics settings are those of PC 2.
   - Look closely at this one. `players.xml` arrives here without a `config.xml`, and nobody has tried that yet.
5. Play on both PCs without internet, then go online: Steam asks which files to keep. The game starts with both answers.
6. Uninstall the game and delete `%APPDATA%\MinkowskiKart`, then install it again: the files come back.
7. Switch off "for developers only" and publish.

Two Steam users on the same Windows account share one folder, and so also their players. That is a limit of the game and can only be solved in its code.
