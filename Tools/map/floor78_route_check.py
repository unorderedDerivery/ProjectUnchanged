# Floors 7 and 8: can each of days 11 to 13 be done without breaking a rule? (Docs/기획/7-8층_기획서.html)
# Reads the plans from Source/ProjectUnchanged/Unchanged/UnchangedMaze.cpp and the doors, cargo, senders, bells and the
# stair with prints on it from the C++ that sets them. Walks every order of the day's six doors and every choice of stair,
# keeping:
#   - floor 7's east houses are reached only by way of floor 8 (that is the plan; nothing is assumed about it here)
#   - the stair with prints on its first step is not climbed (floor 7 -> 8) that day
#   - the stair last come up by is not gone down by
#   - the bridge on floor 8 is crossed with cargo in hand (the six are carried from the counter: in hand until the last)
#   - a door whose bell rings (day 12 on) goes after every door whose bell does not
#   - on floor 8, a box is not set down right after one from the same sender
# Prints at a door, green lamps and the footsteps are not walls: they are got round by order or by waiting.
#   python -I Tools/map/floor78_route_check.py
import collections
import io
import itertools
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "Source", "ProjectUnchanged", "Unchanged")


def read(name):
    with io.open(os.path.join(SRC, name), encoding="utf-8") as f:
        return f.read()


maze = read("UnchangedMaze.cpp")
villa = read("UnchangedVilla.cpp")
content = read("UnchangedDemoContent.cpp")
teams = read("UnchangedTeams.cpp")


def grid(name):
    b = maze.index(name + "[UnchangedMaze::Size]")
    s = maze.index("{", b)
    e = maze.index("};", s)
    return re.findall(r'TEXT\("([^"]+)"\)', maze[s:e])


G = {7: grid("Floor7"), 8: grid("Floor8")}
STAIRS = [tuple(map(int, m)) for m in re.findall(r"\{ (\d+), (\d+), (\d+), (\d+), (\d+), (\d+) \}", maze[maze.index("Stairs[] ="):])][:4]


def walkable(f, x, r):
    if not (0 <= x < 32 and 0 <= r < 32):
        return False
    if f == 7 and 15 <= x <= 16 and 17 <= r <= 18:   # the heap in the yard stands on open ground
        return True
    return G[f][r][x] in ".o"


BRIDGE = {(16, r) for r in range(16, 21)}             # floor 8's bridge over the opening


def cell(p):
    return (int(p[0] // 100), 15 - int(p[1] // 100))


def place_door(f, spot, yaw):
    import math
    out = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)))
    along = (-out[1], out[0])
    best, place = 0, spot
    for side in (-50.0, 50.0):
        mid = (spot[0] + along[0] * side, spot[1] + along[1] * side)
        a = cell((mid[0] + out[0] * 50, mid[1] + out[1] * 50))
        b = cell((mid[0] + out[0] * 150, mid[1] + out[1] * 150))
        score = 0 if not walkable(f, *a) else 2 if walkable(f, *b) else 1
        if score > best:
            best, place = score, mid
    return cell((place[0] + out[0] * 50, place[1] + out[1] * 50))


SPOTS = {int(m[0]): ((float(m[1]), float(m[2])), float(m[3])) for m in
         re.findall(r"\{ (\d), FVector\((-?[\d.]+)f, (-?[\d.]+)f, 0\.0f\), (-?[\d.]+)f \}", villa)}

# components of each floor, the bridge left out of floor 8's
comp = {}
for f in (7, 8):
    n = 0
    for r in range(32):
        for x in range(32):
            if walkable(f, x, r) and (f, x, r) not in comp and not (f == 8 and (x, r) in BRIDGE):
                n += 1
                q = collections.deque([(x, r)])
                comp[(f, x, r)] = (f, n)
                while q:
                    cx, cr = q.popleft()
                    for dx, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        nx, nr = cx + dx, cr + dr
                        if walkable(f, nx, nr) and (f, nx, nr) not in comp and not (f == 8 and (nx, nr) in BRIDGE):
                            comp[(f, nx, nr)] = (f, n)
                            q.append((nx, nr))


def comp_of(f, c):
    return comp.get((f, c[0], c[1]))


bridge_ends = {comp_of(8, (16, 15)), comp_of(8, (16, 21))} - {None}
stair_ends = []
for i, (x0, r0, x1, r1, low, high) in enumerate(STAIRS):
    stair_ends.append((comp_of(7, (x0, low)), comp_of(8, (x0, high))))

start = comp_of(7, (17, 12))       # outside the central stair door on floor 7
exits = {start, comp_of(8, (31, 15))}  # the central door on 7, the east door on 8

leaders = re.findall(r'TEXT\("([^"]+)"\)', teams[teams.index("Leaders[] ="):teams.index("};", teams.index("Leaders[] ="))])
cargo = collections.defaultdict(list)
for m in re.finditer(r'Sent\(Delivery\(TEXT\("D-0\d\d"\), (\d+), TEXT\("F(\d)"\), TEXT\("F\d_(\d)(\d\d)"\).*?\), (\d+)\);', content):
    day, floor, room, team = int(m.group(1)), int(m.group(2)), int(m.group(4)), int(m.group(5))
    spot, yaw = SPOTS[room]
    door = place_door(floor, spot, yaw)
    cargo[day].append(("%d%02d" % (floor, room), floor, comp_of(floor, door), leaders[team - 1]))
bells = collections.defaultdict(set)
for m in re.finditer(r'BellDoors\.Add\(\{ (\d+), TEXT\("F8_(\d+)"\) \}\)', content):
    bells[int(m.group(1))].add(m.group(2))
printed = {11: 0, 12: 2, 13: 1}    # AUnchangedVilla::StartMazeDay


def moves(here, last_up, day, carrying):
    """Components reachable from here with one stair or the bridge, and the stair last come up by after it"""
    out = []
    for i, (low, high) in enumerate(stair_ends):
        if here == low and i != printed[day]:
            out.append((high, i, "up %d" % i))
        if here == high and i != last_up:
            out.append((low, last_up, "down %d" % i))
    if carrying and here in bridge_ends:
        for other in bridge_ends - {here}:
            out.append((other, last_up, "bridge"))
    return out


def solve(day):
    todo = cargo[day]
    best = None
    # breadth-first over (component, delivered, last stair up, last sender)
    first = (start, frozenset(), -1, "")
    seen = {first}
    q = collections.deque([(first, [])])
    while q:
        (here, done, last_up, last_sender), path = q.popleft()
        if len(done) == len(todo):
            if here in exits:
                return path
        for room, floor, at, sender in todo:
            if room in done or at != here:
                continue
            rung = bells[day]
            if room[1:] in rung or room in rung:
                pass
            if room.lstrip("8") in bells[day] or room in bells[day]:
                if any(r not in done and r != room and r not in bells[day] for r, _, _, _ in todo):
                    continue
            if floor == 8 and sender == last_sender:
                continue
            state = (here, done | {room}, last_up, sender)
            if state not in seen:
                seen.add(state)
                q.append((state, path + ["put %s" % room]))
        carrying = len(done) < len(todo)
        for there, up, how in moves(here, last_up, day, carrying):
            state = (there, done, up, last_sender)
            if state not in seen:
                seen.add(state)
                q.append((state, path + [how]))
    return best


def main():
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
    print("floor 7 parts:", len({c for c in comp.values() if c[0] == 7}), " floor 8 parts:", len({c for c in comp.values() if c[0] == 8}))
    for i, (low, high) in enumerate(stair_ends):
        print("stair %d: floor 7 part %s <-> floor 8 part %s" % (i, low, high))
    print("bridge joins", sorted(bridge_ends), " start", start, " exits", sorted(exits))
    ok = True
    for day in sorted(cargo):
        print("day %d cargo: %s" % (day, ", ".join("%s(%s, %s)" % (r, a, s) for r, f, a, s in cargo[day])),
              " bells:", sorted(bells[day]), " printed stair:", printed[day])
        path = solve(day)
        if path is None:
            ok = False
            print("   NO WAY through day %d" % day)
        else:
            print("   a way: " + " -> ".join(path))
    print("ALL DAYS CAN BE DONE" if ok else "SOME DAY CANNOT BE DONE")


main()
