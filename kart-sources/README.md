# Sources of the animated karts

Everything that the nine karts in `stk-assets/karts` were made from. It is not needed to build or play the game, and is not part of its releases.

- `<kart>/reference.png`: the picture that the kart follows. Made by AI: the data in each file name OpenAI (gpt-image)
- `<kart>/meshy/`: kart and driver generated from it with [Meshy](https://www.meshy.ai) (AI-generated), the pictures given to it (`*_input.png`), and its textures and skeleton
- `<kart>/<kart>.blend`: the assembled and rigged kart
- `<kart>/export/`: the files for the game
- `<kart>/backup-original/`: the kart before this work; put it back with `python BlenderConversionScripts/install_kart.py --restore <kart>`
- `review/`: pictures from the game

## Licence

The files of the game itself have their entries in `stk-assets/karts/<kart>/licenses.txt`.

- `meshy/`, `<kart>.blend`, `export/` and `backup-original/`: Robson Christie, created with Meshy (https://www.meshy.ai), CC BY 4.0 unless the owner's plan gives him the rights; plan to be stated by the owner
- `reference.png` and the pictures `*_input.png` made from it, `review/`: licence to be stated by the owner
- `build.sh`: part of the source code of the program (GPL 3.0 or later)

The drivers are cartoon tributes to historical persons. Neither they nor their families or estates have endorsed the game.

Some reference and input pictures still show the name of a car maker (Einstein) and the badges of another one (Feynman). They were removed from the textures and icons of the game in December 2026. Do not use these pictures for advertising.

## State

The notes below are from 25 December 2026, when the karts were made.

| Kart | Model and rig | In the game |
|---|---|---|
| Newton | done | races, bump, selection, full time trial on Scotland |
| Minkowski | done, skeleton fitted here | installed, raced |
| Planck | done, pushes and leans | installed, raced |
| Einstein | done | installed, raced |
| Curie | done | installed, raced |
| Maxwell | done, skeleton fitted here | installed, raced |
| Feynman | done | installed, raced |
| Oppenheimer | done | installed, raced; see the crash note |
| Noether | done | installed, raced |

## How to rebuild
1. `kart-sources/build.sh <kart>` (Blender without a window; log in `<kart>/build.log`, pictures in `<kart>/preview/`)
2. `python BlenderConversionScripts/kart_texture.py <kart>`
3. `python BlenderConversionScripts/install_kart.py <kart>`

Newton has its own script, `build_newton_kart.py`; run `python add_hair.py newton` after it.

## Lettering repaired from the source pictures
- Minkowski: H. MINKOWSKI. Einstein: the name plates; since the end of December 2026 they say "E = mc2" and "A. Einstein". Oppenheimer: DANGER on the right side.
- Noether: SYMMETRY ⇒ CONSERVATION / E. Noether, at the front and back.

## Left off because the source is unreadable
- Newton: the end of the side text after "GRAVITY / IT'S NOT JUST A …"
- Planck: the second line on the board (looks like "Die Energie ist quantisiert! M. Planck")
- Curie: the quote on the side. Noether: the text on the control panel.
- Feynman: the small line above CO QUARKS stays slightly garbled.

## Differences from the pictures
- Einstein has a steering wheel, not a tiller.
- Curie: the generated model wore trousers; she now has a skirt made here. Her wheels came without spokes (blurred in the input picture), so 12 were added.
- Noether wears trousers; hardly visible inside the saucer. Her screen is cut to under half its height so that her face can be seen.
- Newton's wood is now honey pine instead of cream.
- Noether's saucer is open, without the glass dome.
- Planck's deck is thinner and lower than the generated one, so that his foot reaches the ground.

## Bones, the same names in all nine karts
Hips, Spine02, Spine01, Spine, neck, Head, and with Left/Right in front: UpLeg, Leg, Foot, ToeBase, Shoulder, Arm, ForeArm, Hand.
Also Kart, SteeringWheel (LeverLeft and LeverRight for Noether, Trucks for Planck).

## Second part: drivers who react (in the game)
- Heads turn into bends and to a rival nearby, nod on braking; the driver ducks at a hit; hair blows and lags.
- New bone Hair on Newton (wig), Einstein, Feynman and Maxwell (beard), made by add_hair.py. The others have tight hair or a hat; coat hems are fused with the trousers, so coats do not move.
- Seen in the game: head turns. NOT seen in a picture: ducking at a hit, the braking nod, hair movement (only checked on the model).
- Code: updateReactions in kart_model.cpp, applyJointRotations in ge_vulkan_animated_mesh_scene_node.cpp. Vulkan only; in OpenGL the karts run but the drivers do not react.
- Other animated models: bones without a rotation are skipped before anything is written, and only the kart code sets rotations. Checked in the code, no before/after pictures.

## Tests in the game
- All nine raced, all nine seen in the selection screen. Pictures: kart-sources/review/.
- Finish: winner cheers (Newton, Noether), third place hangs the head (Planck).
- tools/test-gameplay-regressions.ps1: all five checks passed.
- OpenGL: one race with Einstein, Newton and Planck, no crash.

## Crash (not caused by the karts, fixed)
- With Vulkan the game often lost the graphics device (VkResult -4) while the Windows session was disconnected, with the new and the old karts. It now draws off-screen during that time.

## Checked
- Size and lowest point equal to the original to three decimals, all nine.
- Every model file read back and compared: no unread bytes, largest error 0.0004.
- Gloss on cloth is only in the Blender preview; in the game it is matt.
- Wheels of Einstein, Curie, Maxwell: at least 6 segments along each spoke, more than 48 points round the rim.

## Photo-finish replay (25 December): on by default

Option "Show the finish again in slow motion" on the interface options page
(`photo-finish` in config.xml). Code: `src/replay/photo_finish.*`,
`src/relativity/finish_frame.*`.

It shows the player crossing the line, whatever the place. Other karts are only
seen if they are near the line at that time. No winner is named.

1. A camera at rest next to the line, strictly in track time, with a running
   "Track time" clock, and when the player crossed the line and when that is seen.
2. The same moment in the frame of the player, with the clock of the kart. This
   view is left out if there is no such frame, e.g. in a warp bubble.

Each view takes at most 4.8 s, both together at most 9.6 s, and any key skips the rest.
Both clocks use the format of the race display and run at a constant rate, also at
4 frames per second. "Slow motion: 17%" compares with the race, whose clock runs 4
times as fast as a real one. The camera uses the normal speed of
light, even if an item changes it for the kart of the player.

No replay: split screen, network races, or if the player used the warp drive in
the last 2 s before the line. It is faster than its own light then, so the camera
would show an empty road.

**The missing kart:** in 2 OpenGL races the kart was not drawn in either view. A
cause was found and fixed: if it had come through a wormhole or been moved in some
other way shortly before the line, the light from before the jump was still used.
It is very likely, but not proven, that this happened in the two races.

Everything else that belongs to the moment when the world stopped is hidden during
the replay and continues afterwards: rocket boosters, also dropped ones, flames,
smoke, sparks, stars, slipstreams, flying projectiles and explosions. Particles do
not age while they are not drawn, so stopping the emitters was not enough. An open
wormhole stays visible, and photon waves and the light flashes of hits were not
looked at.

Tested on 25 December on Hacienda with a check of every frame: 30 OpenGL and 27
Vulkan finishes of this version and the last steps before it, the player was never
missing. Among them: the last place, a kart close beside, rocket boosters dropped
from 2 s before the line to 5 s after it, a rescue, a hit, an explosion and an
asteroid at the line, a jump and a real wormhole shortly before the line, and time
dilation. In the 16 finishes that were compared, the finish times are those the
game would have recorded without the replay. Pictures:
`review/photo_finish_clocks_opengl.jpg`, `review/photo_finish_clocks_vulkan.jpg`.

**Camera after the finish:** it stands 5 m ahead of the kart and is tilted with it
(`CameraEnd`, `EC_AHEAD_OF_KART`). If the kart dipped its nose by more than about 19
degrees, the camera was below the road, also without the photo finish. Now it stays
at least 0.8 m above the road, or above the kart if there is no road below it. At
the seam of the Moebius track the road points to its other side for a moment, which
is taken into account. Checked in every frame of 21 finishes in both renderers, about
half with a forced dip of 30 to 45 degrees: Hacienda, the Moebius track over the lap
line and at the edge, Mines and STK Enterprise with a roof above the finish, Fort
Magma and Ravenbridge Mansion. Not solved: if the kart stands close to a wall and
faces it, the camera is behind the wall.

Not tested: sound by ear, a real gamepad, a network race (only the check in the
code that switches the replay off), long translations.

Not exact: each kart has one length along its own velocity, which is only right
if it drives parallel to the player.

Heads after rescues (Einstein) and with body movement (Newton):
`review/heads_rescue_newton.jpg`. The kart selection was not filmed.

Drivers now look at a rival where it is seen, not where it is now
(`KartModel::findRivalAngle`). In OpenGL they do not turn their heads at all.
