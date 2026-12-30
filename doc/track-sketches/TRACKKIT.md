# trackkit: shared tools for the four new tracks

`BlenderConversionScripts/trackkit.py` makes a complete track folder with Python and numpy. It was tried in December 2026 with two temporary tracks (one with a flyover, a fork and an 88° banked curve, one that goes straight up a wall) in Vulkan and OpenGL, with 8 computer karts in both directions.

## Smallest complete track

```python
import numpy as np, trackkit as tk

t = tk.Track("my_track", "My Track", laps=3, reverse="Y", music="highway_gravel.music")
road = tk.Path3.through([(0, 0, 0), (0, 0, 90), (40, 0, 130), (80, 0, 90), (80, 0, -30), (40, 0, -70), (0, 0, -30)],
                        smooth=6, width=12)
road.set(height=[(0, 0), (150, 0), (230, 5), (330, 0)], bank=[(80, 0), (130, 15), (190, 15), (240, 0)])

n = tk.noise(256, 8)
t.material("asphalt", tk.blend((.35, .35, .37), (.5, .5, .52), n), smooth=.3, normal=tk.normal_map(n, 4))
t.material("wall", (.7, .7, .75))
t.surface("road")                                # what karts drive on, invisible
t.road(road, material="asphalt", surface="road", wall=1.0, wall_material="wall", fence=1.0)
t.add(tk.ground(500, (0, -3, 0), "wall"))        # only seen: no collision

t.driveline(road)                                # road starts at the lap line
t.check_lines([road.length * k for k in (.2, .45, .7)])
t.start_grid()
t.item("item", 120, (-3, 0, 3))
t.zipper(60)
t.sky(lambda d: tk.blend((.8, .9, 1), (.2, .4, .8), np.clip(d[..., 1], 0, 1)), 256)
t.sun((80, 150, -60), diffuse=(255, 240, 220), ambient=(110, 115, 130))
t.license("*", "2026 Robson Christie", "CC-BY-SA 4.0", "Made with generate_my_track.py")
t.write()
tk.validate(t.dir)
```

`write()` writes everything (meshes, pictures, `scene.xml`, `materials.xml`, `quads.xml`, `graph.xml`, `track.xml`, `licenses.txt`) and deletes only files of its own earlier runs, which are listed in `generated.txt`. `screenshot.jpg` is a map until you put a real picture there; it is never overwritten.

The scripts of the two test tracks (all kinds of materials, a fork, signs, GLB models, a road up a wall) and pictures of them are in `C:/Users/robso/mk-tracks/references/trackkit/`, not in the repository.

## Work in this order

1. `python BlenderConversionScripts/trackkit.py validate stk-assets/tracks/NAME` after each change (1 to 4 s). It must end with `0 errors`.
2. `python BlenderConversionScripts/trackkit.py picture stk-assets/tracks/NAME out.jpg [--eye X Y Z --target X Y Z]` draws the track without the game, so without waiting in the queue: from above, or from any place. It leaves out faces that are seen from behind, as the game does. Its light is only rough.
3. Computer drivers without graphics, a few seconds per race. Use the script **in the copy**, since it only knows the tracks next to it:
   `python tools/parallel-test.py exec trk-NAME -- python C:/Users/robso/mk-test/trk-NAME/tools/measure-tracks.py --tracks NAME --out C:/Users/robso/mk-test/trk-NAME/measure/LABEL`
4. Pictures in the game, both renderers. **Light is slow by default, so karts creep at 5 m/s and a 60 s run shows 250 m.** To see a whole lap, copy a `config.xml` from an earlier run to `mk-test/trk-NAME/saves/LABEL/config-0.10/` before the run and set `c_light_normal="1000"` in it (default 20). Then look at it once more with the default, because slow light bends the scenery.
   `... run trk-NAME LABEL 45 MK_TEST_AI_PLAYER=1 MK_AUTO_SHOT=6,1.6 -- -N --track=NAME --numkarts=8 --laps=1 --render-driver=vulkan`
   - The pictures are in `saves/LABEL/config-0.10/screenshots`, warnings of the game in `saves/LABEL/config-0.10/stdout.log`.
   - `MK_GIVE_POWERUP=zipper` keeps most wormholes and black holes out of the pictures, but not those of item boxes. A kart that suddenly drives somewhere else is often no fault of the track.
   - `--track-debug` paints level quads yellow, and quads that count as 3D green.
   - `MK_TEST_END_CAMERA=1` always zooms in on the kart, so it is no use for pictures from above.

## Parts

| | |
|---|---|
| `Path3.through(points, closed, spacing, smooth, width, bank, up)` | Centre line through points. `up`: a vector per point, or `"transport"` for loops |
| `Pen(position, h)` | Draws with exact radii: `forward`, `turn` (> 0 right), `pitch` (> 0 up, floor to wall), `roll`, then `path(closed=True)` |
| `path.set(width=, bank=, height=)` | From `[(metre, value), ...]`. Bank > 0 lowers the right edge, so it is right for right-hand bends |
| `path.at(s, lateral, lift)`, `path.matrix(s, lateral, lift, back)` | A point, or a matrix that places a mesh at metre s |
| `path.nearest(points)` | Metre, lateral distance and height of points, e.g. to find the metre of a bend |
| `path.part(s0, s1)`, `beside`, `rotated`, `reversed`, `resampled` | New lines made from a line |
| `path.slope()`, `curvature()`, `bend()` | For your own checks |
| `sweep(path, profile, material)` | Anything along a road. Profiles: `across`, `wall_profile`, `kerb_profile`, `verge_profile`, `tunnel_profile`, `circle_profile`, or your own |
| `tube`, `rail`, `box`, `panel`, `cylinder`, `sphere`, `torus`, `lathe`, `extrude`, `ground` | Shapes. `panel` and `extrude` face a driver who comes along +z |
| `copies(mesh, matrices, colors)` | Hundreds of the same thing as one mesh |
| `t.road(path, others, ...)` | Road, collision, kerbs and walls in one call. Use `sweep` for more freedom |
| `t.add`, `t.collide` | Scenery, and invisible collision. The scenery is cut into pieces of 100 m |
| `t.model`, `t.place`, `t.animate`, `t.moving_picture`, `t.library` | A mesh file, copies of it, moving objects, moving pictures, trees of `stk-assets/library` |
| `t.light`, `t.sun`, `t.sky`, `t.particles`, `t.weather`, `t.sound` | |
| `text_picture("光速 LIMIT", 512, 128, color, back, font="title", glow=1)` | Signs. Fonts `sans`, `title`, `cjk`; Latin and CJK can be mixed. `vertical=True` for Japanese columns |
| `noise`, `normal_map`, `blend`, `grid` | Pictures as numpy arrays, 0 to 1, row 0 is the top |

**Profiles** are points `(k, x, y)`: `k` times half the road width plus `x` metres to the right, `y` metres above the road. Each value can be an array with one value per sample. *A face is seen from the left hand of somebody who walks along the profile*, looking in driving direction: left to right is a floor, right to left a ceiling, upwards on the right side is the inner face of a right wall.

**Forks.** Branches are open paths which start and end on the middle of the main road, at the same height:
```python
t.road(main, [branch], material="asphalt")
t.road(branch, [main], material="asphalt", minor=True)   # 5 cm lower where they overlap, against flicker
t.driveline(main, [branch])
```
Walls and kerbs stop by themselves where the roads meet. To set the height: `s, _, _ = main.nearest(branch.p); branch.p[:, 1] = [main.at(x)[1] for x in s]; branch.update()`.

**Materials that are seen:** `t.material(name, picture, kind)`.

| kind | Effect |
|---|---|
| `solid` | `smooth`, `metal` and `glow` from 0 to 1, as numbers or pictures; `normal` for a normal map |
| `glow` | Shader `unlit`: bright in the dark. Pixels with alpha below 0.5 are cut out |
| `add` | Light, black is invisible: neon signs, beams, holograms |
| `blend` | Glass, needs a picture with alpha |
| `cut` | Leaves and grates, alpha above 0.5 is seen |

`glow` in a `solid` material is the blue channel of the gloss map (red is smoothness, green metal). In OpenGL strong glow gets a halo and looks more yellow than in Vulkan, so look at both.

**Surfaces that karts touch:** `t.surface(name, gravity=False, ...)`, for example `t.surface("grass", max_speed=0.6, slowdown_time=1.5)`, `t.surface("abyss", reset="Y")` (rescue), `t.surface("tyres", collision_reaction="push")`. Materials and surfaces may have the same name.

## GLB models

```python
mesh = t.glb("dish", "C:/Users/robso/mk-tracks/meshy/NAME/dish.glb", size=4, axis="y", polygons=1500, turn=90)
model = t.model("dish", mesh)
t.place(model, road.at(50, 12), (0, 90, 0))
```
or `python trackkit.py glb FILE.glb FOLDER NAME --size 4 --axis y --polygons 1500`.

- The result is one mesh and one picture (`picture_size=512`), several materials are put into one picture. The front of a glTF model is +z, the driving direction. Roughness, metal and emission become the gloss map.
- Files with at most `polygons` triangles need no Blender. Others are reduced with a second Blender without a window, 5 to 10 s. The shared open Blender isn't touched, so no lock is needed.
- **Blender without a window:** it is from the Microsoft Store, so `blender.exe` can't be started directly ("Access is denied"). `%LOCALAPPDATA%/Microsoft/WindowsApps/blender-launcher.exe --background --factory-startup --python SCRIPT -- ARGS` works. It returns at once and prints nothing, so the script has to write a file at its end. `trackkit.run_blender` does that. Another Blender can be set with the variable `BLENDER`.
- Tested with `donkey_hazard.glb` (3,103 to 999 triangles) and `goldstone_boson_hazard.glb`.

## Pitfalls

**Coordinates**
- x right, y up, z forwards, metres, left-handed. A heading `h` turns from +z to +x. `hpr="0 h 0"`: the heading is the **second** value. `tk.hpr(forward, up)` calculates all three.
- A triangle a, b, c is seen from the side to which cross(b−a, c−a) points. `validate` notes meshes whose triangles look away from their normals.
- **Picture coordinates are stored with 11 bits.** Above about 16 repeats pictures get blurred and jump. `sweep` and `ground` start again every 4 repeats; do the same in your own meshes.
- At most 65,535 vertices per mesh; `write` cuts larger ones.
- The relativistic effects move vertices, so large faces near the road need subdivisions of about 3 m (`cuts`, `max_edge`).

**Collision**
- In the engine, `interaction="ghost"` does nothing for static objects. What counts is `ignore="Y"` in `materials.xml`: `t.material` always sets it, `t.surface` never.
- A picture without an entry in `materials.xml` is solid and has a collision.
- The box around the main model limits projectiles, and karts below it are lost. trackkit makes this box from the collision mesh and `t.space` (side, below, above). Make `t.space` larger where karts drive on walls.
- A kart that falls is rescued 25 m below the lowest quad, or when it is over nothing and 25 m from its quad. If there is a collision mesh below the road, it needs a surface with `reset="Y"`, or karts drive around down there.

**Gravity**
- With `gravity=True` a surface pulls karts towards its **interpolated vertex normals**, with full strength and up to any distance straight below the kart. Without it, karts slip from 25° and have no grip from 32°.
- So on such a road there is no uphill or downhill. A slope that should be felt needs a surface without gravity.
- `t.surface("stairs", gravity_tilt=4)` (`gravity-tilt` in `materials.xml`) tilts gravity by 4° along the road, in its usual driving direction: a level road then pushes karts forwards with 9.8·sin 4° = 0.68 m/s², and backwards if the race goes the other way round. The camera is tilted too, so what leans by 4° looks level. The mesh stays as it is. It needs a driveline, so it does nothing in arenas, and the start grid shouldn't be on it (Penrose Descent).
- **Karts touch a zipper instead of the road below it.** On walls and tilted roads its material needs the same `has-gravity` or `gravity-tilt`, or gravity changes for its 6 m. `generate_penrose_descent.py` shows how.
- 90° from floor to wall needs no engine change. Radii of 20 and 16 m had no rescue in 32 kart races each, 12 m neither, but it looks abrupt. Curves have to be concave: over an outer edge karts take off.
- A bank from 0 to 88° over 60 m worked at both ends, with a bend radius of about 30 m.
- The minimap looks from above, so a road on a wall is only a line there. `minimap_tilt="-0.7 0.7"` in `tk.Track` moves points on it by so many metres right and up for each metre of height: choose the signs so that the walls fold out of the map (Penrose Descent).
- Karts always **start upright**, so the grid has to be level.
- Don't put a zipper where the bank changes.

**Driveline and laps**
- The order of a quad is left, right, right ahead, left ahead. trackkit does this.
- Quads of 6 m are a good length: computer drivers take less than 0.1 rad of turn per quad as straight, and don't brake. With 2 m a 17 m corner is only just seen as a corner.
- Quads that lean more than 28.6° are "3D": karts belong to them from 1 m below to 5 m above. Level quads use `heights` of `t.driveline`; the default of −1.5 to 4.5 m needs 5.5 m to the road above.
- A check line reaches from 1 m below to 4 m above its ends, so it works below a bridge and on walls. All ways have to cross all lines in the same order: put none beside a branch. `validate` drives every way three laps, in the middle and at both edges, also backwards. Karts also drive beside the road up to the walls, and a kart that misses one line loses the lap without a message: with a verge, give `check_lines` a `margin` that reaches the wall. `validate` reports lines that karts can pass.
- `reverse="Y"` only works with `<default-start>`, which `t.start_grid()` writes. With `<start>` elements the karts stand the wrong way round, and each needs a rescue.
- Computer drivers choose a way at random at each fork, again in each lap. With the main road blocked, 3 of 8 karts (1 of 8 in a second race) got through the first lap on the branch.
- The longer way decides the lap length.

**Light and sky**
- **Vulkan shows no fog.** OpenGL does, and only `fog_start` decides how thick it is (density 1/(40·start)); `fog_end` and `fog_max` only change transparent things. Don't rely on fog for the look.
- The sun is one direction for the whole track. Only the 32 nearest lights are drawn, and they make no shadows. `energy` 0.4 with `distance` 12 is a lamp in a tunnel, 1.5 is glaring.
- **Other light in a part of the track:** `t.scene.append('<light-region from="60 -100 -500" to="600 500 500" fade="110" sun-diffuse="0 0 0" ambient="104 100 140" sky="0.25" rain="0" fog-color="60 30 80" fog-start="20"/>')`. All attributes after `fade` are optional. What a camera sees has the light of its own place, so only a tunnel or the like can connect such parts. This fog is also seen in Vulkan, but much thinner than in OpenGL. See `src/tracks/light_region.hpp` and the track `wormhole_worlds`.
- `sky` of a light region can be more than 1. In Vulkan `ambient` alone hardly lights anything, the light of the sky box does: the street of `wormhole_worlds` has 4.4.
- Unlit scenery also throws shadows, so a sky dome shades the land behind it as seen from the sun.
- A model of several parts with the same material must be one mesh: OpenGL only draws the last part. `t.model` joins them.
- `<weather>` has `area` (150) and `ahead` (100): the side of the square in which rain falls, and how far its middle is in front of the kart. Smaller values bring the rain closer, but fast karts leave it behind.
- `sh-texture` of a sky box is ignored. trackkit turns the top and bottom pictures as the engine needs them (checked in both renderers).
- With rain, keep the track below y = 100: the game looks for the ground from there.
- Static objects are always there; only `t.animate` objects can move. Their time is that of the race, so all players see the same.

**Limits of the tool**
- `sweep` warns if a profile reaches further to the inside than the radius of a bend, where it folds.
- `validate` can't see whether a wall is missing. It reports scenery that lies up to 3 m above the road or the verge, but not leaves, glass or moving things. It samples the road about every 0.8 m, so smaller holes are not found.
- Not tried in the game: `sound` (tests run without it), `clamp`, `rail` in a curve, surfaces other than a road with gravity and a wall.
