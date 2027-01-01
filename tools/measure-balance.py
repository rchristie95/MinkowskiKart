"""Measures the power-ups, the kart classes and the levels of difficulty with races of the computer.

  python tools/measure-balance.py --exe build/bin/MinkowskiKart.exe
  python tools/parallel-test.py exec NAME -- python tools/measure-balance.py --runs 3
  python tools/measure-balance.py --parse OUT      only reads the logs of an earlier measurement
  python tools/measure-balance.py --check-data     only compares data files, without any race

By default 5 tracks, 4 levels and 10 runs, i.e. 200 races without graphics, one after the other. The
game writes the lines "Balance: ..." only with MK_LOG_BALANCE=1, which this script sets.

The gain of an item is how many ranks a kart has won 10 s after it used it, less what karts at the
same rank win on average: the last kart can't get worse, so that alone is not the merit of its item.
Computer drivers use items differently from people, so only large differences mean something. The
items depend on the time, so two measurements are never the same.
"""
import argparse, collections, glob, os, re, statistics, subprocess, sys, time
import xml.etree.ElementTree as ET

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
# The order of PowerupManager::PowerupType
ITEMS = ["nothing", "warp-bubble", "asteroid", "black-hole", "zipper", "photon", "super_position",
         "anti-karticle", "wormhole", "time-dilation", "maxwell-boltzmann"]
LEVELS = ["novice", "intermediate", "expert", "hardest"]
TRACKS = ["mobius_track", "gedankenring", "double_slit", "penrose_descent", "karticle_kollider"]
AFTER = 10      # seconds after the use of an item
EARLY = 15.0    # no-explosive-items-timeout in data/stk_config.xml

NUMBER = r"-?[\d.]+(?:e[+-]?\d+)?"
ROW = re.compile(r"profile: (\S+) (\S+) (\d+) (\d+)((?: " + NUMBER + r"){13,}) *$")
COLUMNS = ["time", "average_speed", "top_speed", "skid_time", "rescue_time", "rescues", "brakes",
           "explosion_time", "explosions", "boxes", "bad_items", "small_nitro", "large_nitro",
           "bubbles", "off_track"]


class Race:
    """What the log of one race says."""
    def __init__(self, file):
        self.karts, self.ranks, self.speeds = {}, {}, {}
        self.uses, self.boxes, self.rescues, self.warnings = [], [], [], []
        self.start = None       # time of the first line with the ranks, one follows each second
        for line in open(file, encoding="utf8", errors="replace"):
            line = line.rstrip()
            if "[warn" in line or "[error" in line or "[fatal" in line:
                self.warnings.append(line)
            if "Balance: " in line:
                words = line.split("Balance: ", 1)[1].split()
                if words[0] == "ranks":
                    if self.start is None:
                        self.start = float(words[2])
                    t = self.second(float(words[2]))
                    pairs = [w.split(":") for w in words[3:]]
                    self.ranks[t] = [int(p[0]) for p in pairs]
                    self.speeds[t] = [float(p[1]) for p in pairs]
                elif words[0] == "use":
                    self.uses.append(dict(kart=int(words[2]), item=int(words[4]), rank=int(words[6]),
                                          time=float(words[8]), target=int(words[10])))
                elif words[0] == "box":
                    self.boxes.append(dict(kart=int(words[2]), item=int(words[4]), rank=int(words[6]),
                                           time=float(words[8]), count=int(words[10])))
                elif words[0] == "rescue":
                    self.rescues.append(dict(kart=int(words[2]), time=float(words[4]),
                                             at=tuple(map(float, words[6:9]))))
                continue
            row = ROW.search(line)
            if row:
                kart = dict(zip(COLUMNS, map(float, row[5].split())))
                kart.update(ident=row[1], rank=int(row[4]))
                self.karts[int(row[3]) - 1] = kart
        # A race that was stopped has no table
        self.finished = bool(self.karts)

    def second(self, time):
        return round(time - (self.start or 0.0))

    def gain(self, kart, second):
        """The ranks that a kart wins from this second on, or None if the log ends before."""
        a, b = self.ranks.get(second), self.ranks.get(second + AFTER)
        return a[kart] - b[kart] if a and b else None


def add_run_arguments(parser, folder):
    parser.add_argument("--exe", default=os.environ.get("MKT_EXE", REPO + "/build/bin/MinkowskiKart.exe"))
    parser.add_argument("--out", default=REPO + "/build/" + folder, help="folder for the logs")
    parser.add_argument("--numkarts", type=int, default=8)
    parser.add_argument("--timeout", type=int, default=300, help="seconds until a race is stopped")


def run_race(args, name, arguments, seed):
    """Plays one race. Returns the log, and if it ended by itself."""
    os.makedirs(args.out, exist_ok=True)
    log = f"{args.out}/{name}.log"
    env = dict(os.environ, MK_LOG_BALANCE="1", SUPERTUXKART_SAVEDIR=os.path.abspath(args.out + "/profile"))
    for variable in ("MK_GIVE_POWERUP", "MK_AI_FIRE", "MK_TEST_AI_PLAYER", "MK_TEST_PLAYERS"):
        env.pop(variable, None)
    os.makedirs(env["SUPERTUXKART_SAVEDIR"], exist_ok=True)
    command = [args.exe, "--no-graphics", "--no-sound", "--log=1", f"--seed={seed}",
               f"--numkarts={args.numkarts}"] + arguments
    with open(log, "w") as out:
        try:
            code = subprocess.call(command, cwd=os.environ.get("MKT_COPY", REPO), env=env, stdout=out,
                                   stderr=subprocess.STDOUT, timeout=args.timeout)
        except subprocess.TimeoutExpired:   # call has already killed it
            return log, False
    if code:
        print(f"  {name}: exit code {code}, see {log}")
    return log, code == 0


def kart_classes():
    return {os.path.basename(os.path.dirname(f)): ET.parse(f).getroot().get("type")
            for f in glob.glob(REPO + "/stk-assets/karts/*/kart.xml")}


def report(races):
    """races: (track, level, Race)"""
    races = [r for r in races if r[2].finished]
    if not races:
        sys.exit("no finished race with a table was found")
    print(f"\n{len(races)} races\n")

    # What karts at each rank win without looking at their items
    usual = collections.defaultdict(list)
    for _, _, race in races:
        for t, ranks in race.ranks.items():
            for kart, rank in enumerate(ranks):
                gain = race.gain(kart, t)
                if gain is not None:
                    usual[len(ranks), rank].append(gain)
    usual = {k: statistics.fmean(v) for k, v in usual.items()}

    print(f"Items: ranks that were won within {AFTER} s (target: 0 to +1.5, none above twice the average)")
    print(f"{'item':20}{'uses':>6}{'rank':>7}{'gain':>7}{'net':>7}{'+-':>6}")
    averages = {}
    for item in range(1, len(ITEMS)):
        gains, net, ranks, uses = [], [], [], 0
        for _, _, race in races:
            for use in race.uses:
                if use["item"] != item:
                    continue
                uses += 1
                gain = race.gain(use["kart"], race.second(use["time"]))
                if gain is not None:
                    gains.append(gain); ranks.append(use["rank"])
                    net.append(gain - usual.get((len(race.karts), use["rank"]), 0.0))
        if not net:
            print(f"{ITEMS[item]:20}{uses:6}")
            continue
        averages[item] = statistics.fmean(net)
        error = statistics.stdev(net) / len(net) ** 0.5 if len(net) > 1 else 0.0
        print(f"{ITEMS[item]:20}{uses:6}{statistics.fmean(ranks):7.1f}{statistics.fmean(gains):7.2f}"
              f"{averages[item]:7.2f}{error:6.2f}")
    if averages:
        mean = statistics.fmean(averages.values())
        strong = [ITEMS[i] for i, v in averages.items() if mean > 0 and v > 2 * mean]
        print(f"average {mean:.2f}" + (", too strong: " + ", ".join(strong) if strong else ""))

    lost, before, after = [], [], []
    for _, _, race in races:
        for use in race.uses:
            if use["target"] < 0:
                continue
            t = race.second(use["time"])
            gain = race.gain(use["target"], t)
            if gain is None or t - AFTER not in race.speeds:
                continue
            lost.append(-gain)
            window = lambda first: [race.speeds[s][use["target"]] for s in range(first, first + AFTER) if s in race.speeds]
            before.append(statistics.fmean(window(t - AFTER))); after.append(statistics.fmean(window(t)))
    if lost:
        print(f"\nMaxwell-Boltzmann: its target loses {statistics.fmean(lost):.2f} ranks, and has "
              f"{statistics.fmean(after):.1f} m/s instead of {statistics.fmean(before):.1f} m/s")

    early = collections.Counter(b["item"] for _, _, r in races for b in r.boxes if b["time"] < EARLY)
    if early:
        total = sum(early.values())
        print(f"\nBoxes in the first {EARLY:.0f} s: " + ", ".join(
            f"{ITEMS[i]} {100 * n / total:.0f}%" for i, n in early.most_common()))

    classes, wins, starts = kart_classes(), collections.Counter(), collections.Counter()
    times = collections.defaultdict(list)
    for _, _, race in races:
        for kart in race.karts.values():
            c = classes.get(kart["ident"], "?")
            starts[c] += 1; wins[c] += kart["rank"] == 1
            times[c].append(kart["rank"])
    print("\nKart classes (target: 25-42% of the wins)")
    for c in sorted(starts):
        # Of 8 karts, not every class has the same number
        expected = starts[c] / sum(starts.values())
        print(f"  {c:8} {100 * wins[c] / len(races):4.0f}% of the wins, {100 * expected:3.0f}% of the karts, "
              f"average rank {statistics.fmean(times[c]):.2f}")

    print("\nLevels of difficulty: average finish time of the computer, and the best one to the last one")
    tracks = sorted({t for t, _, _ in races})
    ratios = collections.defaultdict(list)
    for track in tracks:
        row, last = [], None
        for level in range(4):
            r = [x for t, l, x in races if t == track and l == level]
            if not r:
                row.append(f"{'-':>24}"); last = None
                continue
            average = statistics.fmean(k["time"] for x in r for k in x.karts.values())
            spread = statistics.fmean(max(k["time"] for k in x.karts.values()) -
                                      min(k["time"] for k in x.karts.values()) for x in r)
            faster = f" -{100 * (1 - average / last):.0f}%" if last else ""
            if last:
                ratios[level].append(1 - average / last)
            row.append(f"{average:10.1f} s +{spread:.0f} s{faster}".rjust(24)); last = average
        print(f"  {track:26}" + "".join(row))
    for level, r in sorted(ratios.items()):
        print(f"  {LEVELS[level]} is {100 * statistics.fmean(r):.1f}% faster than {LEVELS[level - 1]} (target: 6-10%)")


def check_data():
    """Finds values that the game never reads, and old sizes of karts. Returns the number of problems."""
    problems = []
    source = open(REPO + "/src/karts/xml_characteristic.cpp", encoding="utf8").read()
    known, node, aliases = {}, None, {}
    for line in source.splitlines():
        m = re.search(r'getNode\("([\w-]+)"\)', line)
        if m and re.match(r"\s+\w+_node = node->getNode", line):
            aliases[m[1]] = node            # an old name of the same node
        elif m:
            node = m[1]; known[node] = set()
        m = re.search(r'sub_node->get\("([\w-]+)"', line)
        if m:
            known[node].add(m[1])
    for old, new in aliases.items():
        known[old] = known[new]
    root = ET.parse(REPO + "/data/kart_characteristics.xml").getroot()
    for characteristic in root.iter("characteristic"):
        for child in characteristic:
            if child.tag == "camera":       # read by nobody since the camera has its own file
                continue
            for name in child.attrib:
                if name not in known.get(child.tag, ()):
                    problems.append(f"kart_characteristics.xml, {characteristic.get('name')}: nobody reads "
                                    f"{name} of <{child.tag}>")
    official = {k.get("name"): k for k in ET.parse(REPO + "/data/official_karts.xml").getroot()}
    for file in sorted(glob.glob(REPO + "/stk-assets/karts/*/kart.xml")):
        name, kart = os.path.basename(os.path.dirname(file)), ET.parse(file).getroot()
        if name not in official:
            problems.append(f"official_karts.xml: {name} is missing")
            continue
        numbers = lambda k, shift: [float(k.get(a)) for a in ("width", "height", "length")] + \
            [float(x) for x in shift.split()]
        a = numbers(kart, kart.find("center").get("gravity-shift"))
        b = numbers(official[name], official[name].get("gravity-shift"))
        if kart.get("type") != official[name].get("type") or any(abs(x - y) > 0.001 for x, y in zip(a, b)):
            problems.append(f"official_karts.xml: {name} differs from its kart.xml")
    print("\n".join(problems) if problems else "The data files are consistent.")
    return len(problems)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    add_run_arguments(parser, "measure-balance")
    parser.add_argument("--tracks", default=",".join(TRACKS))
    parser.add_argument("--levels", default="0,1,2,3")
    parser.add_argument("--runs", type=int, default=10)
    parser.add_argument("--laps", type=int, default=3)
    parser.add_argument("--parse", metavar="OUT")
    parser.add_argument("--check-data", action="store_true")
    args = parser.parse_args()
    if args.check_data:
        sys.exit(1 if check_data() else 0)

    races = []
    if args.parse:
        for log in sorted(glob.glob(args.parse + "/*.log")):
            m = re.match(r"(.+)-d(\d)-r\d+\.log$", os.path.basename(log))
            if m:
                races.append((m[1], int(m[2]), Race(log)))
        report(races)
        return
    if not os.path.exists(args.exe):
        sys.exit(f"{args.exe} not found, use --exe")
    tracks, levels = args.tracks.split(","), [int(x) for x in args.levels.split(",")]
    count, start = 0, time.time()
    total = len(tracks) * len(levels) * args.runs
    for run in range(args.runs):            # all tracks first, so that it can be stopped early
        for track in tracks:
            for level in levels:
                count += 1
                name = f"{track}-d{level}-r{run}"
                log, ended = run_race(args, name, [f"--track={track}", f"--difficulty={level}",
                                                   f"--profile-laps={args.laps}"], 1000 * run + count)
                print(f"{count}/{total} {name}{'' if ended else ': did not end'}, "
                      f"{time.time() - start:.0f} s", flush=True)
                races.append((track, level, Race(log)))
    report(races)


if __name__ == "__main__":
    main()
