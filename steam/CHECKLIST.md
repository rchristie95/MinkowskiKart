# Checklist for the release on Steam

Go from top to bottom. **You** means the owner of the project: these steps need your account, your money, your signature or your decision, and nobody else should do them. The facts about Steam were read on 30 December 2026. Look at Valve's pages again before you pay, because rules change.

**Time:** at least 21 days after the payment, with at least 2 weeks of "Coming soon" in it. Identity and tax checks can take 15 to 30 days. Plan about two months.

## 1. Before you pay

- [ ] **You:** Delete all old API keys in your Meshy account and create a new one. Keep it outside of the project folder.
- [ ] **You:** Read [ai_disclosure.md](ai_disclosure.md) and fill in its gaps: which tools made which pictures, sounds and models, and under which plan.
- [ ] **You:** Check in the licence files (`ATTRIBUTION.md`, `licenses/`, `data/gui/icons/licenses.txt`, `stk-assets/*/licenses.txt`) that nothing says "unknown" or "to be stated by the owner" any more. With the upload you promise Valve that you may distribute everything. `python tools/check-licences.py --unclear` lists the open files, and `steam/letters/` has a draft of a letter to the SuperTuxKart team about theirs.
- [ ] Get the licence texts that `licenses/README.md` names as still missing. The package script stops without them.
- [ ] **You:** Decide on a public e-mail address or page for support. Steam shows it to everybody. The address of the GitHub issues is possible: https://github.com/rchristie95/MinkowskiKart/issues
- [ ] **You:** Read [privacy.html](../docs/privacy.html) and say if it is right. Then publish the website, so that the address works.

## 2. Account

- [ ] **You:** Register at https://partner.steamgames.com and accept the contracts. The name of the account holder must be your legal name.
- [ ] **You:** Enter identity, bank and tax data yourself. Also a free game needs them. Never give them to anybody else, and don't write them into a file of the project.
- [ ] **You:** Pay the fee of 100 dollars for the app. It comes back only after 1,000 dollars of income, so for a free game it is gone.
- [ ] **You:** Create the app as a **free product**. This can't be changed easily later. The name is `Minkowski Kart`.
- [ ] Write down the AppID and the DepotID. They are not secret.

## 3. Store page

- [ ] Choose from the nine pictures in `screenshots/`, and look at the trailer in `trailer/` (see [ASSETS.md](ASSETS.md)). Steam wants at least 5 screenshots and 1 trailer.
- [ ] Look at the pictures in `assets/`, which `make_assets.py` has made, and upload them.
- [ ] Copy the texts, tags, features and requirements from [store_page.md](store_page.md).
- [ ] Privacy policy: `https://rchristie95.github.io/MinkowskiKart/privacy.html`
- [ ] Support contact from step 1.
- [ ] **You:** Fill in the content survey. AI: from [ai_disclosure.md](ai_disclosure.md). Age rating: the game has cartoon crashes, no blood, no real weapons, no gambling, no chat with strangers.
- [ ] **You:** Send the store page to review. It takes 3 to 5 working days, so send it at least 7 working days before you want it public.
- [ ] **You:** Make the page public as "Coming soon". It must stay so for at least 2 weeks.

## 4. Settings in Steamworks

- [ ] Installation > General: launch option `MinkowskiKart.exe`, no arguments, Windows, 64-bit.
- [ ] Installation > Redistributables: tick the **Visual C++ Redistributable** that includes 2015 to 2022 (x64). Without it, the game doesn't start on some computers.
- [ ] Depot: one depot, Windows, 64-bit, all languages.
- [ ] Steam Cloud as in [CLOUD.md](CLOUD.md), at first "for developers only".
- [ ] Steam Input as in [CONTROLLER.md](CONTROLLER.md).
- [ ] Create the branch `test` with a password under SteamPipe > Builds.
- [ ] **Don't tick:** DRM, Steam Achievements, Leaderboards, Workshop, online play.
- [ ] Publish the changes. In Steamworks, settings work only after that.

## 5. Build

- [ ] Everything is committed, merged into `main`, tagged and pushed. The tag has the same name as the version, such as `2.4.0`.
- [ ] Build and collect the files as in [README.md](README.md). The script must end with "Ready".
- [ ] Start `steam\content\MinkowskiKart.exe` once, also from a copy in a folder with spaces and letters like ü. The credits show the right version.
- [ ] Look at the properties of `MinkowskiKart.exe` > Details: name, version and copyright are there.
- [ ] Run `upload.ps1` without `-Publish` and look at the list of files in `steam\output`.
- [ ] **You:** Run it with `-Branch test -Publish`. Only you type the password and the code.
- [ ] Make a backup of the new folder in `steam\symbols` outside of this computer ([SYMBOLS.md](SYMBOLS.md)).

## 6. Test from Steam

- [ ] Do the tests of [TEST_PLAN.md](TEST_PLAN.md) with the branch `test`, also on a second PC that has no developer tools.
- [ ] Correct the system requirements in the store page. They are only estimates until then.
- [ ] Tick controller support and Remote Play Together only as far as the tests went well.
- [ ] Steam Cloud works on two PCs: switch off "for developers only".

## 7. Release

- [ ] **You:** Send the build to review. Plan 3 to 5 working days, and more if something must be corrected.
- [ ] Set the reviewed build live for the branch `default`.
- [ ] The store page was "Coming soon" for 2 weeks, and the 21 days are over.
- [ ] The tag of the build is on GitHub, and the address in `SOURCE.txt` works.
- [ ] **You:** Press the button for the release. It can't be undone.
- [ ] Install the game from the store with another account and start it.
- [ ] Read the discussions and bug reports in the first days.

## For each update

New version and tag, then steps 5 and 6, then set the build live for `default`. Updates need no review by Valve, but new content made with AI must be added to the survey.
