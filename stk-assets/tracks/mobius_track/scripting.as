// The messages of the tutorial, called by TutorialWorld. All other races on
// this track don't use them.

void tutorial_drive(int idKart)
{
    Utils::logInfo("tutorial_drive(Kart " + idKart + "): Triggered");
    switch (GUI::getRaceGUIType())
    {
        case GUI::KEYBOARD_GAMEPAD:
            GUI::displayStaticMessage(
                GUI::translate("Accelerate with <%s>, and steer with <%s> and <%s>.",
                    GUI::getKeyBinding(GUI::PlayerAction::ACCEL),
                    GUI::getKeyBinding(GUI::PlayerAction::STEER_LEFT),
                    GUI::getKeyBinding(GUI::PlayerAction::STEER_RIGHT)
                )
            );
            break;
        case GUI::STEERING_WHEEL:
            GUI::displayStaticMessage(
                GUI::translate("Accelerate by touching the upper part of the wheel, and steer by moving left or right.")
            );
            break;
        case GUI::ACCELEROMETER:
            GUI::displayStaticMessage(
                GUI::translate("Accelerate by moving the accelerator upwards, and steer by tilting your device.")
            );
            break;
        case GUI::GYROSCOPE:
            GUI::displayStaticMessage(
                GUI::translate("Accelerate by moving the accelerator upwards, and steer by rotating your device.")
            );
            break;
        }
}

void tutorial_bananas(int idKart)
{
    Utils::logInfo("tutorial_bananas(Kart " + idKart + "): Triggered");
    GUI::displayStaticMessage(
        GUI::translate("Avoid compactifications!"),
    GUI::ERROR);
}

void tutorial_giftboxes(int idKart)
{
    Utils::logInfo("tutorial_giftboxes(Kart " + idKart + "): Triggered");
    if (GUI::getRaceGUIType() == GUI::KEYBOARD_GAMEPAD)
    {
        GUI::displayStaticMessage(
            GUI::translate("Collect gift boxes, and fire the weapon with <%s> to blow away these boxes!",
                GUI::getKeyBinding(GUI::PlayerAction::FIRE)
            )
        );
    }
    else
    {
        GUI::displayStaticMessage(
            GUI::translate("Collect gift boxes, and fire by pressing the black hole icon to blow away these boxes!")
        );
    }
}

void tutorial_backgiftboxes(int idKart)
{
    Utils::logInfo("tutorial_backgiftboxes(Kart " + idKart + "): Triggered");
    if (GUI::getRaceGUIType() == GUI::KEYBOARD_GAMEPAD)
    {
        GUI::displayStaticMessage(
            GUI::translate("Press <%s> to look behind.\nFire the weapon with <%s> while pressing <%s> to fire behind!",
                GUI::getKeyBinding(GUI::PlayerAction::LOOK_BACK),
                GUI::getKeyBinding(GUI::PlayerAction::FIRE),
                GUI::getKeyBinding(GUI::PlayerAction::LOOK_BACK)
            )
        );
    }
    else
    {
        GUI::displayStaticMessage(
            GUI::translate("Press the mirror icon to look behind.\nFire the weapon behind by holding the mirror icon and then swiping to the black hole icon!")
        );
    }
}

void tutorial_nitro_use(int idKart)
{
    Utils::logInfo("tutorial_nitro_use(Kart " + idKart + "): Triggered");
    if (GUI::getRaceGUIType() == GUI::KEYBOARD_GAMEPAD)
        GUI::displayStaticMessage(
            GUI::translate("Use the nitro you collected by pressing <%s>!",
                GUI::getKeyBinding(GUI::PlayerAction::NITRO)
            )
        );
    else
        GUI::displayStaticMessage(
            GUI::translate("Use the nitro you collected by pressing the nitro icon")
        );
}

void tutorial_nitro_collect(int idKart)
{
    Utils::logInfo("tutorial_nitro_collect(Kart " + idKart + "): Triggered");
    GUI::displayStaticMessage(
        GUI::translate("Collect nitro bottles!")
    );
}

void tutorial_rescue(int idKart)
{
    Utils::logInfo("tutorial_rescue(Kart " + idKart + "): Triggered");
    if (GUI::getRaceGUIType() == GUI::KEYBOARD_GAMEPAD)
        GUI::displayStaticMessage(
            GUI::translate("Oops! When you're in trouble, press <%s> and Stephen Hawking rescues you.",
                GUI::getKeyBinding(GUI::PlayerAction::RESCUE)
            ),
        GUI::ERROR);
    else
        GUI::displayStaticMessage(
            GUI::translate("Oops! When you're in trouble, press the bird icon and Stephen Hawking rescues you."),
        GUI::ERROR);
}

void tutorial_skidding(int idKart)
{
    Utils::logInfo("tutorial_skidding(Kart " + idKart + "): Triggered");
    if (GUI::getRaceGUIType() == GUI::KEYBOARD_GAMEPAD)
    {
        GUI::displayStaticMessage(
            GUI::translate("Accelerate and press the <%s> key while turning to skid.\nSkidding for a short while can help you turn faster to take sharp turns.",
                GUI::getKeyBinding(GUI::PlayerAction::DRIFT)
            )
        );
    }
    else
    {
        GUI::displayStaticMessage(
            GUI::translate("Accelerate and press the skid icon while turning to skid.\nSkidding for a short while can help you turn faster to take sharp turns.",
                GUI::getKeyBinding(GUI::PlayerAction::DRIFT)
            )
        );
    }
}

void tutorial_skidding2(int idKart)
{
    Utils::logInfo("tutorial_skidding2(Kart " + idKart + "): Triggered");
    GUI::displayStaticMessage(
        GUI::translate("Note that if you manage to skid for several seconds, you will receive a bonus speedup as a reward!")
    );
}

void tutorial_endmessage(int idKart)
{
    Utils::logInfo("tutorial_endmessage(Kart " + idKart + "): Triggered");
    GUI::displayStaticMessage(
        GUI::translate("Well done! One last lesson: what happens when light is slow?")
    );
}

void tutorial_discard(int idKart)
{
    Utils::logInfo("tutorial_discard(Kart " + idKart + "): Discarded a Message");
    GUI::discardStaticMessage();
}
