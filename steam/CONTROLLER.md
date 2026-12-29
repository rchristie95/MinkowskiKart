# Controllers

The game reads controllers with SDL 2 (version 2.24.1) and does not know Steam. Steam Input shows every controller to it as an Xbox controller.

## Settings in Steamworks

Under **Application > Steam Input**:

- Default configuration: the template **Gamepad**.
- Opt in to Steam Input for all types of controllers **except Xbox**, because the game supports those by itself.
- "Any future devices": on.

## Normal keys of a controller

Read them off in **Options > Controls** in the release build, and put them on the store page if somebody asks. Two are special: the right stick switches the headlights when pressed, the left stick the true redshift and blueshift.

## What to try

Do this with an Xbox, a PlayStation and a Switch Pro controller, started from Steam. Write down what happens.

- [ ] The controller is there at the start, without any setting. It appears once in **Options > Controls**, not twice.
- [ ] Every menu can be used without mouse and keyboard, from the first start to a race and back: also the questions at the first start, the choice of kart and track, options, pause, results, quit.
- [ ] Text can be typed with the controller: the name of a player, an address in the local network.
- [ ] The letters or symbols for the buttons in the game fit the controller, or at least don't confuse.
- [ ] Gas and brake react to how far the triggers are pressed.
- [ ] Vibration works, and can be made weaker or switched off.
- [ ] Two players with two controllers in split screen. One with keyboard, one with controller.
- [ ] Pull out the cable or switch the controller off in a race: the game pauses or can be paused, and goes on after the controller is back.
- [ ] Plug a controller in while the game runs.
- [ ] The Steam button opens the overlay, and the game does not react to the sticks meanwhile.
- [ ] Steam Deck, if there is one: starts, texts can be read, all of the above.

## What to tick on the store page

- **Full controller support** only if every point about menus and texts works without mouse and keyboard.
- **Partial controller support** if racing works, but something else needs mouse or keyboard.
- Name PlayStation controllers in the extra question only after they were tried.
- Until the test is done, tick nothing.
