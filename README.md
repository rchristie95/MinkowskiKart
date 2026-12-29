# Minkowski Kart

Minkowski Kart is a free, open-source 3D **relativistic kart-racing game** with time-dilation gameplay, relativistic aberration, Doppler colour effects, and curved-spacetime-inspired power-ups.

![Minkowski Kart racers on the Möbius Trip track with velocity, beta, proper-time, and speed-of-light telemetry](docs/assets/minkowski-kart-relativistic-racing-game.webp)

<p align="center">
  <a href="https://rchristie95.github.io/MinkowskiKart/download.html"><strong>Download Minkowski Kart</strong></a>
  · <a href="https://rchristie95.github.io/MinkowskiKart/">Website</a>
  · <a href="https://github.com/rchristie95/MinkowskiKart/releases/latest">Latest release</a>
  · <a href="https://github.com/rchristie95/MinkowskiKart">Source code</a>
  · <a href="marketing/video/capture-checklist.md">Gameplay capture plan</a>
</p>

<p align="center">
  <img alt="Latest GitHub release" src="https://img.shields.io/github/v/release/rchristie95/MinkowskiKart?color=61d8e6">
  <img alt="Project status: experimental" src="https://img.shields.io/badge/status-experimental-f0b35a">
  <img alt="Licence: GNU GPL version 3 or later" src="https://img.shields.io/badge/licence-GPLv3%2B-8bd450">
  <a href="https://github.com/rchristie95/MinkowskiKart/actions/workflows/windows.yml"><img alt="Windows build workflow status" src="https://github.com/rchristie95/MinkowskiKart/actions/workflows/windows.yml/badge.svg"></a>
</p>

## Race through relativity

Minkowski Kart turns selected ideas from special relativity into readable racing mechanics and visual effects:

- **Adjustable speed of light** with live velocity, beta, Lorentz factor, and proper-time telemetry.
- **Length contraction you can drive**: offline races run on your kart's own clock, and the dashboard compares the contracted road with its length on the track.
- **Relativistic aberration and retarded apparent positions** applied to moving scene geometry.
- **True redshift and blueshift** at the press of a key: the road is blue ahead and red behind, and other karts are shifted by their speed relative to yours.
- **A photo finish** that shows you crossing the line in slow motion, first in track time and then in your own frame.
- **Warp bubbles that outrun their own light**, so that others see the kart twice, with the scenery bent around it.
- **Time Dilation** waves that leave behind a region in which light and all clocks are slower for a while.
- **Black-hole lensing and linked wormholes** as arcade power-ups, alongside photons, warp bubbles, and other physics-themed items.
- **Solo racing, local split-screen, and LAN play**, with keyboard and configurable gamepad or joystick controls.

Minkowski Kart is a physics-inspired arcade game built for fast, playful racing. Bullet-based kart dynamics meet a relativistic speed cap, while black holes, wormholes, and gravitational waves become power-ups and screen-space effects. See [Physics and approximations](#physics-and-approximations).

## Download and play

**Minkowski Kart 2.3** is available for Windows, Mac, Linux, and 64-bit Android devices running Android 7.0 or later. There are also downloads for iOS developers and Switch homebrew.

- [Choose your device and see how to start](https://rchristie95.github.io/MinkowskiKart/download.html).
- On Windows, the game needs the free [Visual C++ runtime (x64)](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist) from Microsoft. Most computers have it already.
- [Get the 2.3 release files and checksums](https://github.com/rchristie95/MinkowskiKart/releases/tag/version_2.3).
- [Try the latest development preview](https://github.com/rchristie95/MinkowskiKart/releases/tag/preview).

## Controls

Controls are configurable in **Options → Controls**. Keyboard and gamepad/joystick input are supported. **H** (or pressing the right stick of a gamepad) switches your headlights on and off. **R** (or pressing the left stick) switches the true redshift and blueshift on and off, see **Options → Relativity**. **C** switches between the cockpit, standard and drone cameras. Drag with the left mouse button to look around, and double-click to look ahead again. For local multiplayer, configure a separate input device or distinct keys for each player, choose **Splitscreen Multiplayer**, and press each device's fire control to join.

Gamepads by default: right trigger accelerates, left trigger brakes, **A** uses the power-up, **B** looks back, the left shoulder button is nitro, the right one skids, **Back** calls a rescue, **Start** pauses, up on the D-pad changes the camera, and the right stick looks around.

## Build from source

Minkowski Kart uses CMake. The automated workflows in [`.github/workflows`](.github/workflows) are the clearest record of the currently exercised toolchains. A fresh Windows checkout needs a compiler/toolchain plus the matching SuperTuxKart dependency bundle; these large build dependencies are not stored in this repository.

### Windows with llvm-mingw and Ninja

Install CMake and Ninja, then place an llvm-mingw toolchain under `.build-tools/llvm-mingw/` and the matching dependency bundle at the repository root. The helper scripts `setup_cmake.ps1` and `setup_dependencies.ps1` can prepare parts of this environment, but downloaded dependencies are not yet content-hash pinned.

```powershell
cmake -S . -B build -G Ninja `
  -DCMAKE_MAKE_PROGRAM="$PWD/.build-tools/ninja/ninja.exe" `
  -DLLVM_ARCH=x86_64 `
  -DLLVM_PREFIX="$PWD/.build-tools/llvm-mingw/<toolchain-directory>" `
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/Toolchain-llvm-mingw.cmake" `
  -DCHECK_ASSETS=OFF `
  -DUSE_WIIUSE=OFF `
  -DSTK_RELEASE_VERSION=version_2.3

cmake --build build --parallel
```

The executable is written to `build/bin/MinkowskiKart.exe`. Match the data marker to the compiled version, then run it with the repository data root:

```powershell
Copy-Item ./data/supertuxkart.git ./data/supertuxkart.version_2.3
$env:SUPERTUXKART_DATADIR = "$PWD"
./build/bin/MinkowskiKart.exe
```

Linux, Apple, Android, and Switch build recipes remain in their existing workflow and platform directories. See [CONTRIBUTING.md](CONTRIBUTING.md) before submitting changes.

## Physics and approximations

The game computes beta and the Lorentz factor from each kart's speed and the configured in-game speed of light. It accumulates per-kart proper time and Lorentz-contracted distance, plays offline races at a pace set by the kart's clock, derives a relativistic aberration transform, estimates retarded emission positions, and applies a directional Doppler/searchlight colour transform in the renderer.

The visual pipeline applies aberration and apparent-position transforms while keeping scene positions, normals, and tangents stable for responsive racing. The option "True redshift and blueshift" shifts every pixel by the net Doppler factor of what it shows, and selected items and status effects activate a colour shift for a moment. Bullet physics and a relativistic velocity limit shape the arcade handling.

All power-ups share one spacetime, ds² = −a²c²dt² + dx², with the track time t for everybody. Waves of time dilation and black holes lower the lapse a, which slows down light and clocks at that place by the same factor. Photons move at the local speed of light, and asteroids, black holes and anti-karticles are always slower. Wormholes are shortcuts between two places at the same track time, for karts, projectiles and light, so there are no time machines. Asteroids fall out of a small wormhole ahead of their target, and meet it head-on. Black holes are made of laser light and thrown with a spin that the driver chooses: it curves their way and drags karts along (without spin, nothing of this happens). A kart that falls in seems to freeze at the horizon, while its driver sees the inside, until the black hole evaporates four seconds after its first catch. Black holes use analytic screen-space lensing, which doesn't follow from this metric. Together they turn curved-spacetime inspiration into immediate arcade mechanics.

For implementation detail and equations, see:

- [`src/relativity/relativity_math.cpp`](src/relativity/relativity_math.cpp)
- [`data/shaders/utils/relativity_visual.vert`](data/shaders/utils/relativity_visual.vert)
- [`data/shaders/utils/relativity_color.frag`](data/shaders/utils/relativity_color.frag)
- [`paper/ajp-minkowski-kart/`](paper/ajp-minkowski-kart)
- [Website physics guide](https://rchristie95.github.io/MinkowskiKart/physics.html)

## Multiplayer status

Local split-screen and LAN play are implemented. The source also contains online services and server-authoritative relativity settings, but the public account, API, and relay infrastructure is not deployed as a turnkey service. See [`doc/ONLINE_INFRASTRUCTURE.md`](doc/ONLINE_INFRASTRUCTURE.md) for the operator setup and current limitations.

## Credits, licence, and acknowledgements

Minkowski Kart was created by **Robson Christie** and is based on [SuperTuxKart](https://github.com/supertuxkart/stk-code). It incorporates and adapts ideas and colour-shift code from the MIT Game Lab's [OpenRelativity](https://github.com/MITGameLab/OpenRelativity), under the MIT License.

The program is distributed under the **GNU General Public License version 3 or later**; see [COPYING](COPYING). Bundled artwork, audio, tracks, and other assets retain their own attribution and licence records throughout `data/` and `stk-assets/`. See [ATTRIBUTION.md](ATTRIBUTION.md) for the project-level overview.

Bug reports and build problems belong in [GitHub Issues](https://github.com/rchristie95/MinkowskiKart/issues). Please do not report security vulnerabilities publicly; use the process in [SECURITY.md](SECURITY.md).
