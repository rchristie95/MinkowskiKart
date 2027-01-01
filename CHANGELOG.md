# Changelog

This file tracks public-facing Minkowski Kart releases. Earlier SuperTuxKart history remains available in Git.

## Unreleased

- New track **Penrose Descent**: a staircase that goes down all the way round and ends where it began. The road then climbs a wall and crosses to the next one, so there are three directions of gravity, each with its own town and its own colour. The floors are Penrose tilings, an impossible triangle is only whole for those who wait at the start, and a sign counts how many storeys you have gone down. It can also be driven the other way round, always up.
- New track **Gedankenring**, in place of the Nürburgring. The road is the same, but now it starts in Bern in 1905, in front of the patent office, and leads through five of Einstein's thought experiments. Nothing in them is staged: they are computed with the light that reaches your kart. The clock tower shows the time of Bern and your own time, and the two drift apart. Light clocks bounce a pulse between two mirrors, and for a fast driver its way is a zigzag. A ladder of 26 m fits into a barn of 18 m, so that both doors are shut at once, or so says the barn. A red light turns green if you approach it fast enough. And lightning strikes both ends of a train at the same time: whether you agree depends on your motion.
- New track Karticle Kollider: one lap is the life of a proton, from a bottle of hydrogen through linac, Booster, PS and SPS into the LHC. The two large rings have the shape of the real tunnels. You drive through the middle of four detectors in which beams collide, get a push from radio cavities, squeeze through collimators, and should not miss the bend at the beam dump.
- New track Double Slit: tiny karts race over the optical table of a dark laboratory, along a green laser beam, through a lens and through one of two slits in a wall of brass. At the same moment your antikart comes out of the other slit: a message tells that you are in a superposition, waves run over the floor from both slits, and a shining wave connects you and the antikart. It drives forwards as your mirror image and knocks out the first kart that it hits, unless a warp bubble protects it. On the floor behind the slits is the interference pattern of the two: the bright stripes have boosters, the dark ones are slow.
- New track **Wormhole**: two worlds, connected by two wormholes. Each mouth is a much larger version of the power-up: a sphere 20 m wide that stands in the open and bends the landscape around its rim, with weaker coloured fringes because tides are weaker near something so large. The other world is seen through it from far away: the city at night from the mountains, and the mountains from the city. Driving through takes a few seconds: one world shrinks behind you while the other one opens ahead. One half of the lap is a mountain circuit in the morning, with a castle above a village, a banked hairpin of concrete, forest and spectators. The other half is a city at night in the rain: a canal street with a market below, and a skyway above it, at the edge of a sea of towers with holograms.
- The Calabi-Yau manifolds on the tracks are computed exactly from the equation of the quintic, the Calabi-Yau space of string theory. They no longer have holes and coloured cracks, and need seven times fewer polygons.
- Tracks can have another light, sky brightness, fog and rain in a part of them (`<light-region>` in `scene.xml`).
- New key **C** (Options > Controls: "Change Camera") that switches between three cameras while driving: cockpit, standard and drone chase. The camera is remembered, and can also be chosen in Options > Display.
- New view from the cockpit, through the eyes of the driver. It leans and skids with the kart.
- The standard camera is fixed to the kart like on a stick, 2 m behind and 1 m above it. It turns with the kart at once. Before, it followed the steering with a delay of about a tenth of a second.
- The drone chase and custom cameras use their own distance and angle. Before, all cameras looked the same while driving.
- The driver of the player always moves, also if animated characters are switched off.
- Asteroids come from nearly twice as high (22 m instead of 12 m) and take about three times as long to fall, so you can watch them. The impact throws dinosaurs into the air together with the rocks, and the icon shows the asteroid coming out of its wormhole. In the demo of the asteroid, the other kart no longer drives backwards.
- At high speed, the light around the warp bubbles of other karts, the lasers of black holes and sun rays have the right size, too. With OpenGL, smoke, fire and sparks are now seen in the same direction as the karts and the road they belong to.
- Small wormholes no longer seem to grow when you drive faster: the light around the mouth is now bent in a circle that gets smaller at high speed, like the mouth itself and everything else ahead.
- Asteroids nearly always hit the next kart ahead, or the next one behind if the driver looks back or is in first place, also near the speed of light. They only aim at karts that are close enough to see the hit. The wormhole opens within 0.3 seconds, well ahead of the target, and the asteroid flies towards it, so they meet head-on. Before, it only opened when light from the shot had caught up with the target. Fast karts were often out of reach, and then the asteroid fell down close to the kart that fired it. Without a target, the asteroid falls onto a random place on the road ahead, where you can see all of it, or close behind you if you look back. The wormhole is larger, a ring of light on the road shows where the asteroid will land, and the impact throws rocks and the target back and shakes the camera. The stars around a hit kart appear when the light of the hit arrives. Asteroids are still slower than light, and a warp bubble protects against them. Online, clients and servers with and without this change can't play together.
- Black holes are thrown again, and you choose their spin. The first press of the fire key makes one: two lasers in a ring, which floats in the magnet of a short boom, squeeze light until it becomes a black hole. A bar then swings from left to right, and the second press throws the black hole with the spin that the bar shows, and the ring falls into it. In the middle it has no spin and flies straight, a Schwarzschild black hole. To the left or right it is a Kerr black hole: its way curves to that side, it drags karts and light around itself, and its disk and shadow look accordingly. If you don't press again, it is thrown after three swings. Online, clients and servers with and without this change can't play together.
- A kart that is hit by a black hole falls into it, and is no longer thrown into the air. The black hole stays there and evaporates 4 seconds after its first catch. Each further kart that falls in adds 4 seconds, also for those that are already in it. Everybody outside sees the kart get slower, flat and red, until it is frozen at the horizon. Its driver notices nothing special there: the shadow grows until it is nearly half of the sky, the light from outside is squeezed into a bright band, and the clock of the track runs faster and faster. When the black hole evaporates, all karts in it are free at the same time, next to each other on the road and at rest. Then the clock shows the real time again. Online, clients and servers with and without this change can't play together.
- Einstein starts the race for everyone. There is one of him, floating above the road ahead of the first row, and he is larger on a long grid so that the last row sees him too. Before, each player had a small one next to their own kart. In arenas he is still next to the kart.
- The lights of Einstein are red, amber and green. Before, they were green, red and amber.
- On Möbius Trip, Hawking brings karts back to the place and the face of the road where they were. Before, a rescue early in the race went back to the start, and a kart that lay on its roof or drove backwards could be put on the other face, half a lap away. Checkpoints now also count at the edges of the road.
- Computer drivers that were stuck are no longer rescued again and again at the same place.
- The game now only has the seven race tracks and the battle arena that were made for it. The 36 tracks, arenas and soccer fields of SuperTuxKart are gone, with the textures, objects and music that only they used. This makes the game about 565 MB smaller. Soccer and the egg hunt are hidden, as no track is left for them, and come back when an add-on has one.
- The Minkowski Grand Prix runs through all seven tracks made for this game. The four cups and the challenges of SuperTuxKart are gone with its tracks.
- The default number of laps follows one rule on all tracks: a race is about 3.5 km long, and a race of a cup about 2 km. Gedankenring has one lap, Spontaneous Breakdown Sprint has twelve.
- Collisions of karts are simple and fair: if a kart of a heavier class hits you, you are thrown into the air like by a bowling ball of old, and can't be hit for some seconds afterwards. If it is only one class heavier than you, you are back on the road sooner. Karts of the same class push each other apart once. Before, karts could be pushed together again and again. Online, clients and servers with and without this change can't play together.
- Slipstream obeys relativity: the closer you are to the speed of light, the less it adds. Before, it shot you into the kart ahead.
- Birds, balloons and other animated scenery already move before the start. Birds no longer turn to random directions.
- New tips for this game, after a lost race and while the game loads. The old ones described items that no longer exist.
- The help pages are shorter and explain slow light and the keys for the camera, the headlights and the true redshift. The page about the story mode, which isn't part of this game, is gone.
- Some achievements have new names and clearer descriptions. Their progress is kept.
- The list of ghosts explains how to make the first one.
- In the track selection, a search for "mobius" also finds Möbius Trip.
- First start: the game asks for a name, chooses the graphics that fit the computer, fills the screen, and tells once that there are bright flashes and where to reduce them. It no longer asks about the internet.
- New graphics levels Low, Medium, High and Ultra, and a button that recommends one. After the first race, the game lowers the level once if it was too slow.
- Much faster at the same quality: what is out of view is no longer drawn, shadows and effects need less work, and the clock of the engine no longer slows down Windows. In tests, there were 1.8 to 2 times as many frames per second.
- New tab "Comfort" in the options: reduce flashes, camera shake, the distortion by black holes and waves, a calm camera, motion blur and vibration.
- Controllers: menus work with the D-pad, the triggers can be used for gas and brakes, the right stick looks around, names can be typed on a keyboard on the screen, and the race pauses if a controller loses its connection. "Restore Defaults" works for every device.
- Computer drivers use the items of this game better: they stop asteroids and black holes with a warp bubble, send waves of slow light when somebody is close, and don't shoot at karts that are already hit or protected.
- New sounds for the power-ups, and an own engine sound for every kart. The loudness of all sounds is matched.
- The laps of Spontaneous Breakdown Sprint are always counted.
- A kart that falls far below the lowest road is always brought back.
- New main menu picture and title, new icons for the power-ups, and real pictures of the tracks in the selection.
- Logos of other companies are gone from karts, tracks and pictures, and banners and signs show the name of this game.
- The game also starts in folders with letters such as ü or 한. Before, it crashed there on Windows.
- Two games in the local network with the same name are both shown.
- New texts are translated into German, French, Spanish, Brazilian Portuguese, Italian, Russian, Polish, Turkish, Japanese, Korean and Chinese. An AI made these translations; corrections are welcome.
- Settings, high scores and achievements are now in a folder of their own, MinkowskiKart. The old ones are copied there at the first start, and nothing is deleted.
- If the game crashes, it saves a report next to the settings and shows where.
- The screen for online play is now "Local Network". News, add-ons, online accounts and Discord are removed, because they belonged to SuperTuxKart.
- F12 is free for the screenshots of Steam. The display of the frame rate is now Ctrl+Shift+F12.
- All parts of the game have a record of their licence: see ATTRIBUTION.md, the credits, and the folder licenses.
- Fixes from SuperTuxKart 1.6: the game checks messages from other players more strictly, so four kinds of broken or forged messages can no longer crash a LAN or online game. Two memory errors are gone, and the certificates for secure connections are up to date.
- Input methods, for example for Korean, Japanese or Chinese, no longer take the keys while driving.
- With OpenGL, bloom and light scattering use a faster blur, and glow no longer appears at the opposite edge of the screen. The blur in the distance no longer draws a thin line of wrong colours along the top of the picture, in any renderer. Loading a track needs less memory for the sky.

## 2.3 — 2026-12-28

- Zipper pads on the ground are moving belts, like a travelator. The boost is the same as before in their direction. Karts that drive against a belt are braked and carried back.
- All power-ups follow the same rules of relativity for all observers:
  - Photons fly along the road at exactly the speed of light, no matter how fast the kart is. They dazzle longer if they arrive blueshifted. The kart that fired is pulled only when light from the hit has come back.
  - Asteroids, black holes and anti-karticles are always slower than light.
  - Black holes slow down light and time around them.
  - Time dilation slows down light and time for everybody in the region behind the wave, for three seconds. The road ahead of the kart that uses it is left out. The effect no longer depends on the rank.
  - Asteroids, black holes, photons, anti-karticles and waves of time dilation go through wormholes, and so does the light of karts and projectiles.
  - When a warp bubble ends, the kart has the speed again that it had before the bubble.
- Asteroids no longer come from the kart. They fall out of a mini wormhole that opens for a moment about two and a half metres above the next kart, and move along with it while they fall. If the driver looks back, that is the next kart behind. The wormhole opens when light from the shot arrives there and not earlier, because nothing is faster than light. So it takes longer for a kart that is far away or fast. If light can't catch up within about five seconds of the simulation, the asteroid comes out just ahead of the kart that fired.
- Black holes are no longer thrown. A dish above the kart focuses its lasers until their light is a tiny black hole, a kugelblitz. The lasers push it with 99.5 % of the speed of light along the road to the next kart, or to the next one behind if the driver looks back. Meanwhile their light makes it larger, and its weak pull stronger, but it never pulls the kart that made it. It stops when it hits a kart, and at its end it evaporates with a blue flash.
- In the tutorial, crates are blown away with asteroids.
- Computer drivers take into account how long photons need to their target, and use the part of the road where light is less slow.
- All karts have about the same size. Those of Curie (by 22 %), Einstein and Noether (by 8 %) are smaller.
- A warp bubble really protects against a black hole. Before, the black hole broke it and hit the same kart at once.
- Only real hits with a black hole count for the achievement, not touching teammates.
- An asteroid that is still in its wormhole no longer destroys other projectiles or bumps into anything.
- Actions without a key are no longer saved with random numbers.
- The simulation of a race needs about half the processor time, because items that are far away and pads that don't exist are no longer checked in each step. Drawing also needs a bit less.
- Races against a ghost and replays no longer crash.
- A kart that lies on its roof is rescued to the road where it is, not to the other half of the track.
- The game no longer freezes when a race starts after the last kart was chosen in the tab of favorites.
- Items that were changed by Super Position change back after five seconds in all races. Before, online they stayed changed, and a second use offline changed them for good.
- The flash of a photon starts when it hits, also if it arrives blueshifted or redshifted.
- A wormhole puts karts back onto the road also in corners and where the road climbs a wall. Before, they could fall through the road or beside it, on Möbius Trip after one use in twenty. Under a bridge it no longer opens on the bridge.
- A wormhole no longer stops projectiles halfway between its mouths, where nothing is seen.
- Wheels no longer lose the road below a black hole or an asteroid.
- Water and reflections are right after the size of the window has changed, and a race can be loaded while the window is minimized.
- In split screen, smoke and other particles are no longer too fast.
- The sounds of rescues and Super Position of other karts are no longer as loud as those of the player, and the sounds of wormholes play only once online.
- Recording a race doesn't stop when a kart is made smaller, and steering is recorded for each kart.
- After a restart, old waves of time dilation and the timers of track effects are gone.
- Negative scores are shown in free-for-all and capture the flag.
- Power-up demos: time in the pause menu doesn't count, the power-up can't be used before its turn, and "Setup New Race" really leaves the demo.
- Follow the leader ends two seconds after the last elimination on all computers.
- Live join offers all karts, and add-on karts without a group are shown.
- Lap trial high scores are sorted by the right column.
- Resetting the settings no longer risks a crash.
- An asteroid is seen when it falls out of its wormhole. Before, it often stayed invisible until it exploded.
- Black holes are slower than light for all observers, also while the lasers swing them to another kart and in warp bubbles.
- The laser that makes a black hole is blue and ends in it. Near the horizon its light is redshifted until nothing is left. Before, it seemed to go around the black hole.
- Black holes slow down the front of a time dilation wave like all other light, so it arrives later behind them.
- OpenGL draws the same effects as Vulkan: glowing black holes with their lasers, the ripples of time dilation waves, and warp bubbles that bend light.
- Black holes are visible without advanced lighting, as black spheres.
- OpenGL with advanced lighting now looks almost like Vulkan: the same light from the sky, colors and contrast. Tracks that were too bright or too dark are fixed.
- OpenGL has shadows again. They fade out at high speed, as with Vulkan.
- OpenGL has the round map that turns with the kart, and its road is easier to see.
- The sun no longer has a huge white halo with OpenGL.
- The settings for exposure, saturation and vignette work with OpenGL too, and lens flare for black holes.
- Anti-karticles are always slower than light. Before, slopes and walls could push them away faster than that.
- For the kart that fired it, a photon moves away with the speed of light, also while the kart accelerates or brakes. Before, it was drawn where its light came from, with only half of this speed, and it almost stood still for a kart that braked. When it reaches the picture of its target, it waits there until the hit.
- Online, all players and the server need this version.

## 2.2.1 — 2026-12-26

- Driving is smoother: karts, the camera and the relativistic view now turn with every frame instead of with every physics step. The physics hasn't changed.
- Fixed the low frame rate with Vulkan and vertical sync over a remote desktop (about 11 instead of 60 frames per second), and uneven frames with a frame rate limit in Windows.
- Fixed single wrong frames on twisted roads, e.g. when looking back on Möbius Trip.
- Look around at any time while driving or watching a race: drag with the left mouse button. The view stays turned until a double click looks ahead again. In split screen, the mouse turns the view under the pointer.
- The player can look around while a power-up is demonstrated: by dragging with the left mouse button, or with the keys or the stick for driving. A double click looks ahead again.

## 2.2 — 2026-12-25

- Driving is taught on Möbius Trip, with the same handling and extreme relativity as in a normal race. Black holes are fired at crates on the road.
- The tutorial uses the difficulty chosen for normal races instead of always the easiest one, so its karts are as fast and its speed of light is displayed as in a race.
- The relativity lesson has two runs instead of three: one with fast light, and one with the rules of a normal race with extreme relativity.
- Speeds on the dashboard and in the relativity lesson are shown in m/s.
- Every power-up can be watched in action from the help screen (Help > Powerups), with an explanation. The demonstration of the warp bubble shows a kart that approaches slower than light, then switches on its bubble, passes by faster than light and is seen twice, moving apart. With time dilation two karts drive at half the speed of light, and the wave of the one ahead slows down the time, the light and the speed of the player. Both demonstrations use the real power-up, with its strength and duration, at the speed of light of your races. The tutorial ends by pointing there.
- After each demonstration the same scene starts again, and the player has full control: driving, steering and firing, for as long as wanted. A new power-up is given after each use.
- The photon is demonstrated by two karts that drive at the same highest speed. The one behind can only overtake because of the photon.
- The driving part of the tutorial takes one lap of Möbius Trip.
- Stephen Hawking carries karts back to the road in one continuous flight, instead of dropping them there after a jump. He flies in from above while the kart comes to a stop, instead of appearing at once. The help screen explains when he comes.
- During a rescue, the camera stays above the road. Before, it dropped below it, so that the road hid the kart.
- Looking back, the own kart no longer floats above the road or sinks into it on hills and banked curves.
- A warp bubble isn't seen before its light arrives.
- Power-ups are seen to come from the kart that uses them. The waves of time dilation, black holes, anti-karticles, asteroids and photons are drawn where they were when their light was emitted, and impacts, flashes and wormholes appear when their light arrives. Before, they started where the kart is now, ahead of where it is seen.
- Players who stand still also see other karts with the delay of their light, and shadows below them.
- Time dilation also affects karts that stand still or are very slow. Before, it ended at once.
- The wave of time dilation is as fast as light, so its effect is felt at the moment its start is seen. Before, it could arrive long before that.
- When time dilation slows down light, only light from then on gets slower for the affected player. Other karts no longer jump back to an earlier position.
- All nine karts are new models with jointed drivers, who steer with their hands. With Vulkan they also turn their heads into bends and towards rivals. Planck pushes his skateboard with one foot.
- Wheels turn, and look as rolling wheels do close to the speed of light: the spokes crowd together at the top.
- Karts lean, pitch and bounce on their suspension, and wheels raise a little dust that depends on the ground.
- Wet roads reflect karts and lights, and wheels throw up spray (Vulkan). Grass bends when karts pass.
- The zipper power-up fires two boosters like those of the Space Shuttle.
- Karts faster than light in a warp bubble are followed by a cone of Cherenkov light, and explosions send a shell of light over the landscape.
- Photons are twisting waves. A hit starts with a flash in the color in which the photon arrives, red- or blueshifted by the motion of both karts. A realistic Doppler effect for a continuous spectrum follows, through which the road and other karts can be seen.
- New option "True redshift and blueshift" (Options > Relativity, or **R** while driving): colors change with the speed of the kart as in reality. The road is blue ahead and red behind. Karts, projectiles and other moving objects are shifted by their speed relative to the player, so a kart at the same speed looks normal. The tutorial explains it. Without this option, karts are no longer tinted by their speed.
- After the race, a photo finish shows the player crossing the line again in slow motion: first as a camera at the line sees it, in track time, then in the frame of the player, in kart time. Any key skips it, and it can be switched off in Options > Interface. There is none in split screen and online.
- The camera after the finish no longer drops below the road when the kart leans forward.
- Tracks with a picture of the sky, such as Scotland, are no longer too bright with Vulkan.
- With OpenGL, Möbius Trip and the tutorial are no longer overexposed: the sun appeared several times as white discs, the ambient light was too strong, and the headlights of a fast kart shone at its own rear.
- The Vulkan renderer no longer crashes while the Windows session is disconnected, e.g. after closing a remote desktop.
- New guide for testing and improving the game in parallel, `PARALLEL_TESTING.md`. The sources of the kart models are in `kart-sources`.

## 2.1 — 2026-12-24

- The tutorial ends with a relativity lesson: a straight road driven at three different speeds of light.
- A digital dashboard shows speed, β, the speed of light, track time, kart time, position and nitro.
- The minimap turns with the kart and is Lorentz contracted. This can be switched off in the interface options.
- Time trials can be decided by the time on the kart's own clock.
- Offline races are played at the pace of the clock on the kart, so that players experience the contracted length of the track. Karts and light are slowed down by the same factor in this mode, so that it stays controllable. Split-screen players share the average pace.
- Karts are Lorentz contracted, so that they no longer look stretched at high speed, and other karts are drawn where they were when their light was emitted, instead of beside or inside of the road.
- If motion blur is enabled, there is always mild blur towards the edges of the screen, not only during a boost. The own kart stays sharp.
- Nitro, boost and skid effects, lights, stars, slipstreams and skid marks are drawn where their kart is seen. Before, they were drawn where the kart is now, which is far ahead of it when light is slow.
- The relativity options show the speed of light as it is displayed in a race.
- Extreme relativity is the new default for offline races. Settings that still had the previous default are changed once.
- In offline races, engines are stronger at low speed, so that a start from rest does not take several times as long as intended.
- In offline races, the engine alone reaches at most 84% of the speed of light. A boost (zipper, slipstream or skidding bonus) or nitro gets a kart halfway from there to the maximum speed (in rapidity), and only both together reach it. The default maximum is now 99% instead of 98% of the speed of light.
- In offline races, power-ups, boosts and slowdowns last as long as intended on the clock of the affected kart. Before, a warp bubble could last four times too long for its driver.
- The speed of light of a warp bubble ends together with its shield, also if the shield is hit or was extended.
- A kart in a warp bubble can overtake its own light. Others then see it at several places at once: driving away in both directions after it passed, with the backwards one mirrored and stretched as its light arrives in reverse order.
- Warp bubbles of other karts bend the light of the scenery around them.
- Other karts are tinted by the Doppler effect: bluer and brighter if they approach, redder and darker if they move away.
- The karts of local players have headlights on night tracks. They illuminate the road more brightly at high speed, and in split screen the beam of a kart that moves faster than the observer is narrower. The H key (or pressing the right stick of a gamepad) switches them on and off on any track, and can be changed in the controls options.
- High scores on kart time are kept separately from older ones on track time.
- The dashboard and the relativity lesson show the driven distance on the track and for the driver.
- Fixed secure connections in Windows builds, an abort if the window was minimised while a track was loading, sun glare shining through the road of Möbius Trip, and positional stereo sounds.
- Fixed gameplay, clock, rendering and rollback bugs found in a review.

## 1.91 to 2.0 — 2026-11-28

- The Goldstone boson comes towards the player on Spontaneous Breakdown Sprint.
- The Online menu shows which modes are available.
- Added Nintendo Switch homebrew and Linux downloads, and Android builds for API level 36.
- Reworked the project presentation around verified player-facing information.
- Added a GitHub Pages website, accessibility and search metadata, marketing material, and clearer platform-status guidance.
- Added publication validation and improved release-package verification.

## version_1.9 — 2026-07-18

- Published Windows, Linux x86-64, macOS, iOS, Android APK, and Android app-bundle artifacts.
- Updated Android JPEG dependency integration and release runtime packaging.
- Current verification: Windows x64 CI starts a Möbius Trip race; macOS runs headless initialization/unit tests; Android packages pass structural checks.

The original release record and commit comparison are available on the [version_1.9 release page](https://github.com/rchristie95/MinkowskiKart/releases/tag/version_1.9).

> Note: releases are tagged `version_` followed by their number, for example `version_2.1`. Tags named `2.0` through `2.0.3` exist in repository history but do not have corresponding GitHub Releases.
