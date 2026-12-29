# Store page

Copy the texts from here into Steamworks. The rules behind them: only what the released build does, no links to other websites in the description, no emojis, no comparisons with other games, and no names of real persons as a selling point.

## Name and basics

| Field | Entry |
|---|---|
| Name | Minkowski Kart |
| Price | Free |
| Developer, publisher | the name that you want to show in public. It can differ from the legal name in the contract |
| Release state | Full release. The game is labelled "experimental" on our website, so think about "Early Access" if tests still find larger problems |
| Website | https://rchristie95.github.io/MinkowskiKart/ |
| Privacy policy | https://rchristie95.github.io/MinkowskiKart/privacy.html |
| Support | https://github.com/rchristie95/MinkowskiKart/issues, or the address that you choose |

## Short description

> Race where light is slow. Minkowski Kart is a free, open-source kart racer in which the road bends, colours shift and clocks disagree as you near the speed of light. Throw spinning black holes, open wormholes, and race friends in split screen or on your local network.

(268 characters. Steam cuts it after about 300.)

## Long description

```
[h2]Race where light is slow[/h2]
On these tracks, light is only a little faster than your kart. Step on the gas, and the road ahead bends and shrinks, others appear where they were a moment ago, and your clock no longer agrees with that of the track. You don't need to know any physics to win. After a few laps you will feel it.

[h2]Items that play with space and time[/h2]
[list]
[*][b]Black Hole[/b]: squeeze light in a ring until it collapses, choose the spin, and throw it. Whoever falls in is stuck until it evaporates.
[*][b]Wormhole[/b]: open two linked mouths on the track. Everybody can take the shortcut, and so can the items.
[*][b]Warp Bubble[/b]: outrun your own light for a moment, and shake off one hit.
[*][b]Photon[/b]: dazzle the kart ahead and let it pull you closer.
[*][b]Asteroid[/b]: a big rock falls out of the sky, right in front of the next kart.
[*][b]Variable Speed of Light[/b]: a wave behind which light and all clocks are slower.
[*][b]Anti-Karticle[/b]: your own antiparticle. It mirrors how you drive, but backwards.
[*][b]Superposition[/b]: for a few seconds, every box is a gift and an angry cat, until somebody opens it.
[*][b]Maxwell-Boltzmann[/b]: heat up the leader until the kart jitters.
[*]And a rocket boost, for when subtlety fails.
[/list]

[h2]Tracks and modes[/h2]
[list]
[*]23 race tracks, from the endless one-sided road of Möbius Trip to the spaceship Generation Ship, the Lorentz Ring, volcanoes, forests and snow
[*]Nine karts in three weight classes, each with its own driver
[*]Races, cups, time trials, ghost races, follow the leader, battles and soccer
[*]Four levels of difficulty, from Novice to Savant
[*]Cockpit, standard and drone camera, and a photo finish in slow motion
[/list]

[h2]Play together[/h2]
Share one screen, or connect several PCs in your local network. There are no public servers, so play against strangers on the internet isn't possible.

[h2]Free and open source[/h2]
No price, no purchases, no advertising, no account. Minkowski Kart is free software under the GNU General Public License. It is based on SuperTuxKart, and owes its engine, most of its tracks and much of its music to the people who made that game. They are named in the credits and in the licence files of the game.

[h2]Is this real physics?[/h2]
The bending of the view, the clocks, the shorter road and the colour shifts follow the equations of special relativity, for a speed of light that you choose in the options. Driving is arcade racing, and black holes and wormholes are inspired by real theories, but simplified for fun. It is a game, not a simulation.

[h2]Comfort[/h2]
The game bends and shifts the picture, and has bright flashes. You can reduce flashes, distortions and camera shake in the options.
```

## Legal line

> Minkowski Kart is a modified version of SuperTuxKart. Program: GNU GPL version 3 or later, without any warranty. Artwork, music and sounds have their own licences, which are in the folder of the game. Not affiliated with or endorsed by the SuperTuxKart team.

## Features to tick

| Feature | Tick? |
|---|---|
| Single-player | yes |
| Shared/Split Screen PvP | yes |
| LAN PvP | yes, after the test with two PCs |
| Steam Cloud | yes, after the test in [CLOUD.md](CLOUD.md) |
| Partial or full controller support | after the test in [CONTROLLER.md](CONTROLLER.md) |
| Remote Play Together | after a test |
| Online PvP, cross-platform multiplayer, MMO | **no** |
| Steam Achievements, Leaderboards, Workshop, Trading Cards | **no** |
| In-app purchases | **no** |

Valve checks each ticked feature in the build.

## Languages

English: interface. No spoken text, so "full audio" and "subtitles" stay empty.

The game also has translations from SuperTuxKart in 49 languages. An AI added the new texts (December 2026) in these eleven, so their interface is complete except for some settings of servers: French, German, Italian, Japanese, Korean, Polish, Portuguese (Brazil), Russian, Simplified Chinese, Spanish (Spain), Turkish. Tick "interface" for a language after somebody who speaks it has gone through the menus. In the other languages, new texts are still in English, so don't tick them. The package leaves out 19 languages that have less than about 40 % of the texts.

## Tags

Racing, Free to Play, Arcade, Physics, Local Multiplayer, Split Screen, Combat Racing, Science, Space, 3D, Family Friendly, Colorful, Controller, Singleplayer, Multiplayer

## Categories

Genres: Racing, Free To Play, Casual

## System requirements

**These are estimates.** Nobody has measured them yet. Correct them after part 4 of [TEST_PLAN.md](TEST_PLAN.md) and before the store page is reviewed for the release.

| | Minimum (estimate) | Recommended (estimate) |
|---|---|---|
| System | Windows 10, 64-bit | Windows 11, 64-bit |
| Processor | 2 cores, 2.5 GHz | 4 cores, 3 GHz |
| Memory | 4 GB | 8 GB |
| Graphics | Vulkan 1.1 or OpenGL 3.3, 1 GB memory | Vulkan 1.2, 4 GB memory |
| Disk | 2 GB | 2 GB |
| Network | only for races in the local network | |

Tick "64-bit only". The installed game is about 0.8 GB, the rest is for its caches and replays.

## Names in the game and here

The store uses the names of `data/powerup.xml`. The help in the game explains the same items:

| `data/powerup.xml` | Store | Help in the game |
|---|---|---|
| `warp-bubble` | Warp Bubble | Warp Bubble |
| `asteroid` | Asteroid | Asteroid |
| `black-hole` | Black Hole | Black Hole |
| `zipper` | rocket boost | Rocket Booster |
| `photon` | Photon | Photon |
| `super_position` | Superposition | Superposition |
| `anti-karticle` | Anti-Karticle | Anti-Karticle |
| `wormhole` | Wormhole | Wormhole |
| `time-dilation` | Time Dilation | Variable Speed of Light |
| `maxwell-boltzmann` | Maxwell-Boltzmann | Maxwell-Boltzmann |

Tracks: Möbius Trip (`mobius_track`), Lorentz Ring (`nurburgring_gp`), Generation Ship (`stk_enterprise`).

If a name, the number of tracks or a mode changes in the game, change it here too.
