# Content made with AI tools

Steam asks for this in the content survey, and shows the text on the store page. It must be complete. A wrong or missing answer can stop the review or lead to removal, and some answers can only be changed by Valve later. **You (the owner) enter it, and only you can confirm it.**

Valve asks about content that ships with the game and that players see or hear, also on the store page.

## Answers

- Pre-generated content (made with AI tools during development): **Yes**
- Live-generated content (made with AI while the game runs): **No**

## Text for the survey (draft)

> Some artwork and music was made with generative AI tools during development and then assembled and edited for the game: the 3D models and textures of the karts and their drivers and of several objects such as planets, obstacles, statues, lanterns, a cat and an asteroid; menu backgrounds, icons and some preview pictures of tracks; and four music tracks. Some sounds are computed by a script that was written with the help of AI. Most tracks, music and sounds come from the open-source game SuperTuxKart and were made by its contributors. The game does not create any content with AI while it runs.
> Some artwork and music was made with generative AI tools during development and then assembled and edited for the game: the 3D models and textures of the karts and their drivers and of several objects such as planets, obstacles, a cat, an asteroid and laboratory equipment; menu backgrounds, icons and some preview pictures of tracks; and four music tracks. Some sounds are computed by a script that was written with the help of AI. Most tracks, music and sounds come from the open-source game SuperTuxKart and were made by its contributors. The game does not create any content with AI while it runs.
> Some artwork and music was made with generative AI tools during development and then assembled and edited for the game: the 3D models and textures of the karts and their drivers and of several objects such as planets, obstacles, laboratory equipment, a cat and an asteroid; menu backgrounds, icons and some preview pictures of tracks; and four music tracks. Some sounds are computed by a script that was written with the help of AI. Most tracks, music and sounds come from the open-source game SuperTuxKart and were made by its contributors. The game does not create any content with AI while it runs.
> Some artwork and music was made with generative AI tools during development and then assembled and edited for the game: the 3D models and textures of the karts and their drivers and of several objects such as planets, obstacles, a cat and an asteroid, and buildings, people, animals and boats on the track Wormhole; menu backgrounds, icons and some preview pictures of tracks; and four music tracks. Some sounds are computed by a script that was written with the help of AI. Most tracks, music and sounds come from the open-source game SuperTuxKart and were made by its contributors. The game does not create any content with AI while it runs.

## What the text is based on

| Content | Source of the statement | Sure? |
|---|---|---|
| The nine karts with their drivers | `kart-sources/README.md`: generated with Meshy from a picture | yes |
| The pictures that Meshy got (`kart-sources/*/reference.png`), also used as icons of the drivers | the files say so themselves (content credentials): made with a picture generator of OpenAI | yes |
| Planets on Möbius Trip | `BlenderConversionScripts/generate_mobius_track.py` loads models named `Meshy_AI_...` | yes |
| Donkey, Goldstone boson and ramps on Spontaneous Breakdown | `generate_spontaneous_breakdown_track.py`: "Meshy AI" | yes |
| Statues of cats and owls, lanterns and the sphere of rings on Penrose Descent | `stk-assets/tracks/penrose_descent/licenses.txt`: shapes made with Meshy from texts. The script of the track with its buildings and pictures was written by Claude, an AI model | yes |
| Cow, physicist, control desk, tunnel vehicle, quadrupole magnet, helium tank, high voltage tower and antimatter trap on Karticle Kollider | `karticle_kollider/licenses.txt`: made with Meshy from text. The rest of the track is computed by scripts that Claude, an AI model, wrote | yes |
| Oscilloscope, microscope, lamp, duck, goggles, detector and mirror on Double Slit | `stk-assets/tracks/double_slit/licenses.txt`: generated with Meshy from text. The rest of the track is computed by `generate_double_slit.py`, which Claude, an AI model, wrote | yes |
| 18 models on Wormhole: castle, houses, church, sheep, spectators, tram-boat, stalls, walkers, robot, small boat, tower, flats, and three holograms | `BlenderConversionScripts/wormhole_models.py` and the `licenses.txt` of the track: made with Meshy in December 2026 | yes |
| Everything else on Wormhole: roads, city, signs, skies, plants, pictures | computed by `generate_wormhole_worlds.py`, `wormhole_city.py` and `wormhole_mountains.py`, which were written by Claude, an AI model | yes |
| Asteroid, cat, referee, rescue helicopter | `stk-assets/models/licenses.txt`: made with Meshy | yes |
| Asteroid, cat, referee, Stephen Hawking's rescue helicopter | `stk-assets/models/licenses.txt`: made with Meshy | yes |
| Calabi-Yau object | `stk-assets/models/licenses.txt`: replaced a model from Meshy, origin unknown | **owner** |
| Menu backgrounds, `karts.png`, Calabi-Yau icons | the files say so themselves (content credentials). In the edited files this mark is gone, but it is in their older versions in git | yes |
| Icons of the items, the logo, difficulty and menu icons | no record | **owner** |
| Picture of Möbius Trip | no screenshot, no record | **owner** |
| Music: Turbo Trophy Run (main menu), Grid Burn, Highway Gravel, Rennfieber | the `.music` files say "Made with Suno" | yes |
| New sounds | computed from sines and noise by `tools/generate_sfx.py`; the engines are changed copies of sounds of SuperTuxKart. The script itself was written by Claude, an AI model | yes |
| Texts and translations | no record | **owner** |
| Pictures and trailer of the store page | made from game pictures with `make_assets.py`, which only cuts them and adds the name. The emblem: see the logo | **owner** |

## What you have to do

- [ ] Go through the rows marked **owner**, and say who or what made these files.
- [ ] Take out of the draft what was replaced before the release, and add what is missing.
- [ ] Look up which plan you had when you made the files, and what its terms say:
  - Meshy: with a paid plan the models are yours. With the free plan they are under CC BY 4.0, and Meshy must be named.
  - Suno: songs made with the free plan are only for personal, non-commercial use and don't belong to you. A paid plan bought later doesn't change that for older songs. Songs that were not made with a paid plan must be replaced before the release.
- [ ] Keep `ATTRIBUTION.md` and the credits in the game in line with this list.
- [ ] Valve says that AI help with the work itself, such as programming, is not the point of the question. If you are not sure about something, name it.
