# Sources of the animated karts

Everything that the nine karts in `stk-assets/karts` were made from. It is not needed to build or play the game, and is not part of its releases.

- `<kart>/reference.png`: the picture that the kart follows
- `<kart>/meshy/`: kart and driver generated from it with [Meshy](https://www.meshy.ai) (AI-generated), the pictures given to it (`*_input.png`), and its textures and skeleton
- `<kart>/<kart>.blend`: the assembled and rigged kart
- `<kart>/export/`: the files for the game
- `<kart>/backup-original/`: the kart before this work; put it back with `python BlenderConversionScripts/install_kart.py --restore <kart>`
- `review/`: pictures from the game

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
- Minkowski: H. MINKOWSKI. Einstein: Daimler Benz at the back. Oppenheimer: DANGER on the right side.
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

## Photo-finish replay (25 December, 06:55): off by default

Option "Show the finish again in slow motion" on the interface options page
(`photo-finish` in config.xml). Code: `src/replay/photo_finish.*`,
`src/relativity/finish_frame.*`. Pictures: `review/photo_finish_vulkan.jpg`,
`review/photo_finish_opengl.jpg`.

**Open fault, the reason it is off:** in 2 OpenGL races the winner was not drawn
in either view. In both, a computer kart had won about 80 s (race clock) before
the player arrived. The gap alone is not the cause: races with a gap of about
120 s (OpenGL, twice) and 136 s (Vulkan) were fine. Cause unknown. Both faulty
races ran before the warp drive fix below; whether that fix also cured this is
not known.

Seen working: both views in Vulkan and OpenGL, skipping with a key, restart
after a skipped replay, pause menu in the race after it, going on to race 2 of a
Grand Prix. Clock, positions, speeds, times and places are the same before and
after each replay. Off: no replay, results as before. Unit and regression tests
pass.

Fixed on the way: the winner was hidden in its own frame if it used the warp
drive just after the line. The fix compiles, but that case was not seen again.

Not tested: giving up, sound by ear, a key held down at the finish, a joystick,
saved replays compared as files, a changed finishing order, the option page.

Not exact: each kart has one length along its own velocity, which is only right
if it drives parallel to the winner.

Heads after rescues (Einstein) and with body movement (Newton):
`review/heads_rescue_newton.jpg`. The kart selection was not filmed.

Drivers now look at a rival where it is seen, not where it is now
(`KartModel::findRivalAngle`). In OpenGL they do not turn their heads at all.

Burning rocket boosters, particles and lights are paused during the replay.
