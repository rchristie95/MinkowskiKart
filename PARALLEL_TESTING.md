# Testing and improving the game in parallel

Several people, or several AI agents, can work on Minkowski Kart on one computer at the same time without waiting for each other or closing each other's games. This file describes how. It is what the animated karts, the wet roads and the photon effects were made with.

## The idea

- There is **one repository**. All changes are made there, and only there.
- Everybody tests in an **own copy** outside of it, with its own build, settings, logs and pictures. A half-finished change of somebody else can't break a test, and nobody has to wait for a build.
- A small tool, [`tools/parallel-test.py`](tools/parallel-test.py), makes the copies and limits how much runs at once, so that the computer isn't overloaded.

The copies are never committed. They are in the folder `mk-test` next to the repository (change it with `MKT_ROOT`), take about 5 GB each, and can be deleted at any time.

## Start

The tool is for Windows and needs Python 3. Build the game once in the repository, so that `build-dev` and `.build-tools` exist (see [README.md](README.md)). Then, for each helper:

```
python tools/parallel-test.py sync  alice
python tools/parallel-test.py build alice
python tools/parallel-test.py run   alice rain 25 MK_TEST_AI_PLAYER=1 MK_AUTO_SHOT=8,1 -- -N --track=mobius_track --numkarts=4 --laps=2 --render-driver=vulkan
```

- `sync` copies what has changed in the repository. With `--only src/items data/gfx` it takes only these paths, so that unfinished work of others stays out.
- `build` compiles the copy. For changes of textures, tracks, karts or shaders `sync` is enough.
- `run` plays for 25 seconds and closes the game. Pictures and settings are in `mk-test/alice/saves/rain`, the log in `mk-test/alice/logs/rain.log`. It prints the number of crashes, and adds a line to `mk-test/runs.txt`.
- `exec alice -- COMMAND` runs a script of your own. It finds the game in `MKT_EXE` and its folder in `MKT_COPY`.

Three games and two builds run at once, others wait by themselves. Change this with `MKT_GAMES` and `MKT_BUILDS`; everybody must use the same numbers.

## Switches for tests

Environment variables, given before the `--`:

| Switch | Effect |
|---|---|
| `MK_TEST_AI_PLAYER=1` | The computer drives the player's kart |
| `MK_AUTO_SHOT=8,0.5` | A picture every 0.5 s, from 8 s after the start |
| `MK_FILM=30` | Every frame of the race is 1/30 s long and saved as `film-00000.jpg`, ..., for smooth videos with ffmpeg |
| `MK_GIVE_POWERUP=photon` | Everybody always has this item (names in `data/powerup.xml`). Several names with commas are given in turn |
| `MK_AI_FIRE=3` | Computer karts use their item every 3 s |
| `MK_TEST_END_CAMERA=2` | Films from the side of the road, 2 kart lengths wide |
| `MK_TEST_LOOK_BACK=1` | Looks back |
| `MK_TEST_SPIN=-0.9` | The spin that computer drivers choose for black holes, from -1 (left) to 1 |
| `MK_LOG_BALANCE=1` | Logs items, ranks and rescues for `tools/measure-balance.py` and `tools/measure-tracks.py` |
| `MK_GPU_TIMES=1` | Logs the time of each pass on the graphics card every 5 s (Vulkan) |
| `MK_TEST_SCREENS=main_menu,options_video` | Opens these menu screens one after the other, takes a picture of each and ends (names in `src/states_screens/test_screens.cpp`) |
| `MKT_FPS=120` | Frame rate limit, 60 by default |
| `MKT_ALONE=1` | Waits until no other game or build runs, to measure frame rates |

Useful arguments of the game: `-N` (start a race at once), `-R` (also without the countdown), `--track=`, `--ai=einstein,curie`, `--laps=`, `--tutorial`, `--render-driver=vulkan` or `opengl`.

## Dividing the work

1. **One topic per helper, one owner per file.** Name the files in the task. When two topics need the same file, one after the other changes it, or each changes only its own lines.
2. **Say what "done" means:** which picture, which number or which test shows it.
3. **Compare before and after.** Keep one copy with the last commit (e.g. `base`) and film the same scene in both.
4. **Try causes one at a time.** When something looks wrong, switch off one suspect in each copy and film them at the same time. This is safer than guessing, and as fast as a single test.
5. **One person puts it together:** syncs everything, runs the checks below, commits and pushes. Helpers don't commit.

## Before a commit

- Film the change in **both** renderers, Vulkan and OpenGL. They have separate shaders: `data/shaders/ge_shaders` and `data/shaders/*.frag|vert`. The Metal shaders in `ge_metal` are ported by hand, so change them too, and say that they are untested if you have no Mac.
- Build a copy that was synced completely, and run the regression tests with it:

```
powershell -ExecutionPolicy Bypass -File tools/test-gameplay-regressions.ps1 -Executable ../mk-test/alice/build-dev/bin/MK-alice.exe
```

- Remove test code. Switches that help others can stay if they do nothing when they aren't set.
- Say what you did not test.

## Pitfalls

- **Pictures of an earlier run stay in the folder.** Use a new label for each run, or you may judge old pictures.
- **`--kart=` is overridden by the kart in the settings** (`<kart value="..."/>` in `saves/LABEL/config-0.10/config.xml`).
- **A plain `sync` doesn't notice changes made inside of a copy**, such as test code. `sync NAME --all` compares every file and undoes them. Use it before a final check.
- **Split screen for tests** is `MK_TEST_PLAYERS=2` with `--numkarts=5`. Together with `--ai=` it crashes, because that counts only one player.
- **Only `opengl` is OpenGL.** With `--render-driver=gl` the game silently uses Vulkan.
- **Stop only your own games.** Each copy has its own program name, `MK-NAME.exe`.
- **Frame rates mean nothing while others play.** Use `MKT_ALONE=1`, and alternate at least three runs with and without the change.
- **Brightness is easy to get wrong in one renderer.** Compare a dark track (Möbius Trip), a bright one (Gedankenring) and a wet one (Wormhole).
- **Never add everything blindly** (`git add -A`) while others work. Look at `git status` first.

## Karts

The models, reference images and Blender files of the karts are in `kart-sources`, the scripts that build them in `BlenderConversionScripts`. They are not part of the released game. `kart-sources/build.sh einstein curie` builds several karts at the same time; [`kart-sources/README.md`](kart-sources/README.md) has notes on each of them.
