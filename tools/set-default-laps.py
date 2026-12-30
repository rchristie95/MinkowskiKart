"""Sets the default laps of all race tracks and cups from the length of a lap, with one rule.

  python tools/set-default-laps.py            shows the lengths and the laps
  python tools/set-default-laps.py --write    writes them into track.xml and data/grandprix
  python tools/set-default-laps.py --check    fails if a file has other laps

A single race should be about RACE metres long, and a race of a cup about CUP metres: the laps are
this distance divided by the length of a lap, rounded, but at least one. The length is that of the
driveline, computed like in DriveGraph::load(). Challenges keep their own laps, because their time
limits belong to them.
"""
import argparse, glob, math, os, re, sys
import xml.etree.ElementTree as ET

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
RACE = 3500.0   # about 3 minutes
CUP = 2000.0


def lap_length(folder):
    """The longest way around the track in metres, or None if it has no driveline."""
    if not os.path.exists(folder + "/quads.xml"):
        return None
    quads = []
    for node in ET.parse(folder + "/quads.xml").getroot().iter("quad"):
        points = []
        for name in ("p0", "p1", "p2", "p3"):
            text = node.get(name)
            if ":" in text:             # the point of an earlier quad
                quad, point = text.split(":")
                points.append(quads[int(quad)][int(point)])
            else:
                points.append(tuple(map(float, text.split())))
        quads.append(points)
    # A lap is measured between the middles of the lower edges of the quads
    middle = [tuple((a + b) / 2 for a, b in zip(q[0], q[1])) for q in quads]

    next_quads = [[] for _ in quads]
    graph = folder + "/graph.xml"
    for edge in ET.parse(graph).getroot() if os.path.exists(graph) else []:
        if edge.tag not in ("edge", "edge-loop", "edge-line"):
            continue
        first, last = int(edge.get("from")), int(edge.get("to"))
        if edge.tag == "edge":
            next_quads[first].append(last)
        else:
            for i in range(first, last):
                next_quads[i].append(i + 1)
            if edge.tag == "edge-loop":
                next_quads[last].append(first)
    for i, following in enumerate(next_quads):
        if not following:
            following.append((i + 1) % len(quads))

    # rest[i]: the longest way from quad i to the finish, which is quad 0. Without recursion,
    # because a track can have thousands of quads.
    rest, waiting, active = {0: 0.0}, list(next_quads[0]), set()
    while waiting:
        i = waiting[-1]
        missing = [j for j in next_quads[i] if j not in rest]
        if i not in rest and missing:
            if i in active:
                raise ValueError(f"{folder}: the driveline has a loop without the start")
            active.add(i)
            waiting += missing
            continue
        rest[i] = max(math.dist(middle[i], middle[j]) + rest[j] for j in next_quads[i])
        waiting.pop()
    return max(math.dist(middle[0], middle[j]) + rest[j] for j in next_quads[0])


def laps_for(length, race):
    return max(1, math.floor(race / length + 0.5))


def race_tracks():
    """(name, file, length, present laps) of all tracks for normal races."""
    for file in sorted(glob.glob(REPO + "/stk-assets/tracks/*/track.xml")):
        track = ET.parse(file).getroot()
        if any(track.get(a, "N").upper() == "Y" for a in ("arena", "soccer", "internal", "cutscene")):
            continue
        folder = os.path.dirname(file).replace("\\", "/")
        length = lap_length(folder)
        if length:
            yield os.path.basename(folder), file, length, int(track.get("default-number-of-laps", 3))


def replace(file, pattern, laps):
    """Changes only this one number, and keeps the rest of the file as it is."""
    with open(file, "rb") as f:
        data = f.read()
    new, count = re.subn(pattern, rb"\g<1>%d\g<2>" % laps, data)
    if count != 1:
        sys.exit(f"{file}: can't set the laps")
    with open(file, "wb") as f:
        f.write(new)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    wrong, lengths = 0, {}

    print(f"{'track':30}{'lap':>8}{'laps now':>10}{'by rule':>9}{'race':>9}")
    for name, file, length, now in sorted(race_tracks(), key=lambda t: t[2]):
        lengths[name] = length
        laps = laps_for(length, RACE)
        wrong += laps != now
        print(f"{name:30}{length:6.0f} m{now:10}{laps:9}{laps * length:7.0f} m{'  <--' if laps != now else ''}")
        if args.write and laps != now:
            replace(file, rb'(<track\b[^>]*?default-number-of-laps\s*=\s*")\d+(")', laps)

    for file in sorted(glob.glob(REPO + "/data/grandprix/*.grandprix")):
        print(f"\n{os.path.basename(file)}")
        for track in ET.parse(file).getroot().iter("track"):
            name, now = track.get("id"), int(track.get("laps"))
            laps = laps_for(lengths[name], CUP)
            wrong += laps != now
            print(f"{name:30}{lengths[name]:6.0f} m{now:10}{laps:9}{laps * lengths[name]:7.0f} m"
                  f"{'  <--' if laps != now else ''}")
            if args.write and laps != now:
                replace(file, rb'(<track\s+id="%s"\s+laps=")\d+(")' % name.encode(), laps)
    if args.check and wrong:
        sys.exit(f"{wrong} laps are not by the rule, run: python tools/set-default-laps.py --write")


if __name__ == "__main__":
    main()
