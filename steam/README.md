# Minkowski Kart on Steam

Everything that is needed to bring the free Windows version to Steam. Start with [CHECKLIST.md](CHECKLIST.md): it has all steps in the right order.

| File | What for |
|---|---|
| [CHECKLIST.md](CHECKLIST.md) | All steps for the owner, from the account to the release |
| [store_page.md](store_page.md) | Texts, tags, features and system requirements of the store page |
| [ai_disclosure.md](ai_disclosure.md) | Answers about content made with AI tools |
| [ASSETS.md](ASSETS.md), `make_assets.py`, `make_trailer.py` | Sizes of all pictures, and scripts that make them and the trailer |
| [CLOUD.md](CLOUD.md) | Settings for Steam Cloud |
| [CONTROLLER.md](CONTROLLER.md) | Settings for controllers, and what to try |
| [TEST_PLAN.md](TEST_PLAN.md) | What to test before the release |
| [SYMBOLS.md](SYMBOLS.md), `lookup-address.ps1` | How to read crash reports |
| `build-steam-package.ps1` | Collects the files in `steam/content` and checks them |
| `upload.ps1` | Sends them to Steam, or only makes a preview |
| `package-files.ps1` | The list of what is shipped, also for `package.ps1` and GitHub |
| `app_build/` | Templates for steamcmd |

`steam/content`, `steam/output`, `steam/symbols` and the filled-in `.vdf` files are not in git.

## Never use the Steamworks SDK in the game

Minkowski Kart is under the GNU GPL, and its code belongs to the many authors of SuperTuxKart. Valve says that the Steamworks SDK can't be combined with such code on Steam. So:

- never link `steam_api64.dll` or add it to the package,
- never use the Steam DRM wrapper.

The tool `steamcmd` from the SDK is fine, because it only uploads and is not part of the game.

| Works without the SDK | Doesn't work, so don't tick it on the store page |
|---|---|
| Installing, starting, updates, time played | Steam Achievements |
| Overlay and screenshots with F12 | Steam Leaderboards |
| Steam Cloud with Auto-Cloud | Steam Workshop |
| Controllers through Steam Input | Online play, invitations and friends in the game |
| Remote Play Together (try it before ticking it) | Rich presence |

The game has its own achievements. Call them "achievements in the game", never "Steam Achievements".

## Making a build

1. **Commit everything, choose a version and tag it.** Use three plain numbers such as `2.4.0` as the version and as the tag. Then the packages on GitHub have the same version as the one on Steam. (Pushing a tag starts the builds on GitHub, and they publish a release with that name.)

   ```powershell
   git tag 2.4.0
   git push origin main 2.4.0
   ```

2. **Build into a new folder.** The version must be given here, otherwise the game calls itself "git" and the package script stops.

   ```powershell
   # CMake wants "/" in these paths
   $root = "$PWD".Replace("\", "/")
   $llvm = "$root/.build-tools/llvm-mingw/llvm-mingw-20260407-msvcrt-x86_64"
   $cmake = "$root/.build-tools/cmake/cmake-4.3.1-windows-x86_64/bin/cmake.exe"
   $env:PATH = "$llvm/bin;$env:PATH"
   & $cmake -S . -B build-steam -G Ninja `
     "-DCMAKE_MAKE_PROGRAM=$root/.build-tools/ninja/ninja.exe" `
     -DLLVM_ARCH=x86_64 "-DLLVM_PREFIX=$llvm" `
     "-DCMAKE_TOOLCHAIN_FILE=$root/cmake/Toolchain-llvm-mingw.cmake" `
     -DCHECK_ASSETS=OFF -DUSE_WIIUSE=OFF -DMK_TEST_HOOKS=OFF `
     "-DSTK_RELEASE_VERSION=2.4.0"
   & $cmake --build build-steam --parallel 4
   ```

   `MK_TEST_HOOKS=OFF` makes the game ignore the `MK_...` variables that tests use to give items and steer cameras.

3. **Collect the files.**

   ```powershell
   .\steam\build-steam-package.ps1 -BuildFolder build-steam
   ```

   It takes only files that git knows and only the DLLs that the game really loads. It stops if a licence text is missing, if a file doesn't belong there, if the version is "git", or if the source is not exactly the tagged and pushed commit. `SOURCE.txt` in the package names the tag and the commit, because the GPL gives every player the right to the source of their version. **Keep the tags on GitHub, and never move or delete them.**

   For a try, `-TestBuild` turns these stops into warnings. Such a package can't be published.

4. **Preview, then upload.** steamcmd asks for the password and the Steam Guard code itself. No script saves them.

   ```powershell
   .\steam\upload.ps1 -AppId <AppID> -DepotId <DepotID> -Account <name> -SteamCmd <path of steamcmd.exe>
   .\steam\upload.ps1 -AppId <AppID> -DepotId <DepotID> -Account <name> -SteamCmd <path of steamcmd.exe> -Branch test -Publish
   ```

   Players get a build only when you set it live for the branch `default` on the website.

## The Visual C++ runtime

`shaderc.dll`, which the game needs to start, uses `MSVCP140.dll`, `VCRUNTIME140.dll` and `VCRUNTIME140_1.dll` from Microsoft. Many computers have them, but not all. On Steam, tick the Visual C++ redistributable under **Installation > Redistributables** (it is in the checklist). Don't copy the DLLs into the package. The ZIP for GitHub has a note with the download address.

## Settings in Steamworks

- Launch option: `MinkowskiKart.exe`, no arguments, Windows, 64-bit only. No `.bat` file is needed, because the game finds `data` and `stk-assets` next to the program.
- Install folder: `Minkowski Kart`
- `installscript.vdf` allows the game in the Windows firewall, so that races in the local network work at once. Steam runs it at the first start.
