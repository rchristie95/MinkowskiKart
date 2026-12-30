// Made by generate_penrose_descent.py: the sign over the lap line counts the
// storeys which the player has gone down.
int laps = 0;
bool was_on_stairs = false;

void onStart()
{
    laps = 0;
    was_on_stairs = false;
    showStoreys(-1);
    checkStoreys();
}

void showStoreys(int before)
{
    if (before >= 0)
        Track::getTrackObject("", "storey" + before).setEnabled(false);
    Track::getTrackObject("", "storey" + laps).setEnabled(true);
}

// With several players at one screen the sign counts for the first one
int getPlayer()
{
    for (int i = 0; i < Track::getNumberOfKarts(); i++)
    {
        if (Track::getKartType(i) == 0)
            return i;
    }
    return 0;
}

bool isNear(Vec3 kart, Vec3 place)
{
    float x = kart.getX() - place.getX();
    float y = kart.getY() - place.getY();
    float z = kart.getZ() - place.getZ();
    return x * x + y * y + z * z < 14.0f * 14.0f;
}

void checkStoreys()
{
    Vec3 kart = Kart::getLocation(getPlayer());
    if (isNear(kart, Vec3(113.584, 0.000, 63.582)))
        was_on_stairs = true;
    else if (was_on_stairs && isNear(kart,
             Track::isReverse() ? Vec3(-0.972, 0.000, 28.666) : Vec3(14.986, 0.000, 0.000)))
    {
        was_on_stairs = false;
        if (laps < 11)
        {
            laps++;
            showStoreys(laps - 1);
        }
    }
    Utils::setTimeout("checkStoreys", 0.1f);
}
