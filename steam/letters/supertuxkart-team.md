# Letter to the SuperTuxKart team (draft, not sent)

To be sent by Robson Christie, for example as an issue at https://github.com/supertuxkart/stk-code/issues, with the file `supertuxkart-files.txt` attached. Before sending: run `python tools/check-licences.py --unclear` once more and see whether the list still fits, and put the number of files from the last line of the list into the text.

---

**Subject: Licence of some files in stk-assets**

Dear SuperTuxKart team,

I am working on Minkowski Kart (https://github.com/rchristie95/MinkowskiKart), a free game based on SuperTuxKart that shows effects of special and general relativity. Thank you for your work: without it, my game would not exist. The credits of the game keep all of your names, the source code is public under the GPL, and the game says that it is not an official version of SuperTuxKart.

I plan to offer it on Steam, at no cost and with no ads or purchases, and I would like the licence records to be complete before that. For most assets your licence files are very clear. For 604 files I found no entry, neither in my copy nor in the SVN. The attached list names them, by folder, with the person who committed them first where I looked it up. Most are textures committed by samuncle.

I would be grateful for answers to these questions:

1. The head of `stk-assets/licenses.txt` says "License: GPL2+ and CC-BY-SA". Does this apply to files that no licence file names? If so, which version of CC BY-SA is meant? One sentence would be enough, for example "CC BY-SA 4.0 unless noted otherwise".
2. Under which licence are the songs `cocoa_river.ogg`, `cocoa_river_fast.ogg` (0zone0ne), `theGreatFair.ogg` and `theGreatFair_fast.ogg` (Krobonil and 0zone0ne)? Other songs by the two are under CC BY-SA 3.0.
3. `music/licenses.txt` says "CC-SA v3.0" for `bay.ogg`, `egypt.ogg`, `Snowmountain.ogg` and `demonhill.ogg`, and "CC-SA" without a version for `Snowy.ogg`. Is CC BY-SA 3.0 meant?
4. The ship in Battle Island (`shipwreck.spm`) comes from https://opengameart.org/content/pirate-ship-0. Under which licence was it taken from there?

If you know that one of these files should not be used in another game, please tell me, and I will replace it.

If it helps you, I can send you the entries that I added, as a patch for your licence files.

Kind regards,
Robson Christie
