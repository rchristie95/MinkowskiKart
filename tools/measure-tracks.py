"""Measures where the computer drivers get stuck: how often they are rescued on each track.

  python tools/measure-tracks.py --exe build/bin/MinkowskiKart.exe
  python tools/parallel-test.py exec NAME -- python tools/measure-tracks.py --tracks mobius_track,double_slit
  python tools/measure-tracks.py --parse OUT       only reads the logs of an earlier measurement

By default all race tracks, forwards and, where that is allowed, backwards, with 8 karts, 2 laps and
the levels 1 and 3, one race after the other without graphics. A track is marked if a kart is rescued
more than 0.5 times per lap, or if a race doesn't end. The places with the most rescues are printed,
as X Y Z like in quads.xml. Arenas and soccer fields are left out: the game measures only races.
"""
import argparse, collections, glob, importlib.util, os, re, statistics, sys, time
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("measure_balance", HERE + "/measure-balance.py")
balance = importlib.util.module_from_spec(spec); spec.loader.exec_module(balance)

MAX_RESCUES = 0.5   # per kart and lap
PLACE = 15.0        # rescues that are closer together than this (in metres) are one place


def race_tracks():
    """All race tracks, and if they can be driven backwards."""
    tracks = {}
    for file in sorted(glob.glob(balance.REPO + "/stk-assets/tracks/*/track.xml")):
        track = ET.parse(file).getroot()
        if any(track.get(a, "N").upper() == "Y" for a in ("arena", "soccer", "internal", "cutscene")):
            continue
        tracks[os.path.basename(os.path.dirname(file))] = track.get("reverse", "N").upper() == "Y"
    return tracks


def places(rescues):
    """Groups the rescues by place. Returns (number, place), most rescues first."""
    groups = []
    for rescue in rescues:
        for group in groups:
            if sum((a - b) ** 2 for a, b in zip(group[0], rescue["at"])) < PLACE ** 2:
                group.append(rescue["at"])
                break
        else:
            groups.append([rescue["at"]])
    return sorted(((len(g), tuple(statistics.fmean(c) for c in zip(*g))) for g in groups), reverse=True)


def report(races, laps, show_warnings):
    """races: (track, backwards, level, Race, if it ended)"""
    print(f"\n{'track':30}{'level':>6}{'rescues':>9}{'hits':>6}{'off road':>10}{'lap':>8}")
    print(f"{'':30}{'':>6}{'per kart and lap':>25}{'':>8}")
    marked, stuck = [], collections.defaultdict(list)
    for track, backwards, level, race, ended in races:
        name = track + (" backwards" if backwards else "")
        stuck[name] += race.rescues
        if not race.finished:
            print(f"{name:30}{level:6}  did not end, {len(race.rescues)} rescues  <--")
            marked.append(name)
            continue
        karts = list(race.karts.values())
        each = lambda key: sum(k[key] for k in karts) / (len(karts) * laps)
        rescues = each("rescues")
        too_many = rescues > MAX_RESCUES or not ended
        # off_track counts steps of the simulation
        print(f"{name:30}{level:6}{rescues:9.2f}{each('explosions'):6.2f}{each('off_track'):10.0f}"
              f"{statistics.fmean(k['time'] for k in karts) / laps:7.1f}s{'  <--' if too_many else ''}")
        if too_many:
            marked.append(name)
    print("\nPlaces with several rescues")
    for name, rescues in stuck.items():
        worst = [p for p in places(rescues) if p[0] > 2][:4]
        if worst:
            print(f"  {name}: " + ", ".join(f"{n}x at {x:.0f} {y:.0f} {z:.0f}" for n, (x, y, z) in worst))
    if show_warnings:
        print("\nWarnings")
        seen = collections.defaultdict(set)
        for track, _, _, race, _ in races:
            for w in race.warnings:
                seen[re.sub(r"^.*?\[(\w+) *\]", r"[\1]", w)].add(track)
        for w, tracks in sorted(seen.items(), key=lambda x: -len(x[1])):
            print(f"  {w[:150]} ({'all' if len(tracks) > 5 else ', '.join(sorted(tracks))})")
    print("\nMarked: " + (", ".join(dict.fromkeys(marked)) or "none"))
    return len(marked)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    balance.add_run_arguments(parser, "measure-tracks")
    parser.add_argument("--tracks", help="default: all race tracks")
    parser.add_argument("--levels", default="1,3")
    parser.add_argument("--laps", type=int, default=2)
    parser.add_argument("--forwards", action="store_true", help="never backwards")
    parser.add_argument("--warnings", action="store_true", help="also list the warnings of the game")
    parser.add_argument("--parse", metavar="OUT")
    args = parser.parse_args()

    races = []
    if args.parse:
        for log in sorted(glob.glob(args.parse + "/*.log")):
            m = re.match(r"(.+)-([fb])-d(\d)\.log$", os.path.basename(log))
            if m:
                race = balance.Race(log)
                races.append((m[1], m[2] == "b", int(m[3]), race, race.finished))
        if not races:
            sys.exit("no logs found")
        sys.exit(1 if report(races, args.laps, args.warnings) else 0)
    if not os.path.exists(args.exe):
        sys.exit(f"{args.exe} not found, use --exe")
    tracks = race_tracks()
    if args.tracks:
        names = args.tracks.split(",")
        unknown = [n for n in names if n not in tracks]
        if unknown:
            sys.exit("not a race track: " + ", ".join(unknown))
        tracks = {n: tracks[n] for n in names}
    todo = [(t, b, int(l)) for t, reverse in tracks.items()
            for b in ([False, True] if reverse and not args.forwards else [False])
            for l in args.levels.split(",")]
    start = time.time()
    for i, (track, backwards, level) in enumerate(todo):
        name = f"{track}-{'b' if backwards else 'f'}-d{level}"
        arguments = [f"--track={track}", f"--difficulty={level}", f"--profile-laps={args.laps}"]
        log, ended = balance.run_race(args, name, arguments + (["--reverse"] if backwards else []), i + 1)
        print(f"{i + 1}/{len(todo)} {name}{'' if ended else ': did not end'}, {time.time() - start:.0f} s", flush=True)
        races.append((track, backwards, level, balance.Race(log), ended))
    sys.exit(1 if report(races, args.laps, args.warnings) else 0)


if __name__ == "__main__":
    main()
