# Pictures and trailer

Sizes from Valve's pages, read on 30 December 2026. Compare them once more when you upload, because Steamworks refuses wrong sizes.

## Pictures that a script makes

```powershell
python steam\make_assets.py --picture <game picture> --logo data\gui\icons\logo_mk.png
```

| File in `steam/assets` | Size | Where in Steamworks | What it shows |
|---|---|---|---|
| `store_header_capsule.png` | 920 x 430 | Header Capsule | game picture and name |
| `store_small_capsule.png` | 462 x 174 | Small Capsule | the name as large as possible, it is shown as small as 120 x 45 |
| `store_main_capsule.png` | 1232 x 706 | Main Capsule | game picture and name |
| `store_vertical_capsule.png` | 748 x 896 | Vertical Capsule | game picture and name |
| `store_page_background.png` | 1438 x 810 | Page Background (optional) | dark and calm, no text |
| `library_capsule.png` | 600 x 900 | Library Capsule | game picture and name |
| `library_header.png` | 920 x 430 | Library Header | game picture and name |
| `library_hero.png` | 3840 x 1240 | Library Hero | game picture without any text. The important part must be in the middle 860 x 380 |
| `library_logo.png` | 1280 x 720 | Library Logo | name and emblem, transparent |
| `shortcut_icon.ico`, `.png` | 256 x 256 | Shortcut Icon | emblem |
| `app_icon.jpg` | 184 x 184 | App Icon | emblem |

`python steam\make_assets.py --check` compares the sizes of finished files. `--help` explains the other options: a second picture for the wide banner, a finished wordmark, and which part of the picture must stay visible.

**The game picture:** from the release build, without speedometer, map and names, at least 1920 pixels wide, better 3840. A kart from behind on Möbius Trip works well, with free sky at the top for the name. Avoid faces of real persons and the names on the karts in the foreground.

**Rules of Steam for these pictures:** only artwork, the name of the game and its official subtitle. No quotes, stars, prices, "free", awards or calls to action. Suitable for all ages.

**You (the owner) decide** if the results are good enough. These pictures decide whether people click. An artist for one key picture is money well spent. The emblem is a portrait that looks like a photo, and nobody has recorded where it comes from. Find out before you use it ([ai_disclosure.md](ai_disclosure.md)), or give the script another picture with `--logo`. Don't use the pictures in `store/graphics`: their origin is unknown.

## Screenshots

At least 5, better 8 to 10. 16:9, at least 1920 x 1080, only real scenes of the game with its normal display, no added text. Mark at least 4 as suitable for all ages. Use the release build with the highest graphics settings, and `F12` in Steam or the screenshot key of the game.

Nine pictures are ready in `screenshots/`, taken from races of the computer drivers with the highest settings. They are enough for the store page. Look at them, and replace what you like less. More ideas:

- [ ] Möbius Trip near the speed of light, with the bent road
- [ ] True redshift and blueshift switched on (key **R**)
- [ ] Throwing a black hole, with the bar for its spin
- [ ] A wormhole with a kart going through it
- [ ] An asteroid that hits a kart ahead
- [ ] A warp bubble, seen from behind
- [ ] Split screen with two or more players
- [ ] Generation Ship
- [ ] A track from SuperTuxKart in the countryside, such as Around the Lighthouse
- [ ] View from the cockpit
- [ ] The photo finish, or the results

Old pictures in `marketing/itch/screenshots` are 1920 x 870 and can't be used.

## Trailer

A first one is ready: `trailer/trailer.mp4` (52 seconds, only on the computer where it was made, because it is too large for git). `make_trailer.py` cuts it from films of the game, and `trailer_cuts.json` says which parts. All scenes are from the game itself, driven by the computer. Its music "Xeon" (commissioned by Bart Kelsey, opengameart.org) is under CC BY-SA 3.0. So the trailer has to be offered under the same licence: write "Trailer: CC BY-SA 3.0" and the name of the music in its description. It has no sounds of the game.

For a new one: 45 to 60 seconds, 1920 x 1080, 30 or 60 pictures per second, H.264 with AAC sound, at least 5,000 kbit/s.

| Time | Picture | Text |
|---|---|---|
| 0–3 s | Racing at once, no logo first | |
| 3–10 s | Fast bends on Möbius Trip, the road bends with the speed | Race where light is slow |
| 10–16 s | Slow, then fast on the same road | Your clock runs differently |
| 16–28 s | Black hole, wormhole, asteroid, warp bubble, 3 s each | |
| 28–36 s | Three other tracks | 23 tracks |
| 36–44 s | Split screen, then two computers side by side | Split screen and local network |
| 44–50 s | Finish in slow motion | |
| 50–55 s | Name of the game | Free and open source |

- Show only what the released build does. No concept pictures.
- Music: only a piece from `stk-assets/music` with a named author and a licence that allows changes and redistribution. Name it in the description of the video. Don't use the four Suno songs until their plan is clear.
- No web address and no "download now" in the picture.
- The older list of scenes in `marketing/video/capture-checklist.md` has more details about recording.
