# -*- coding: utf-8 -*-
"""Floors 7 and 8 as 1 m alleys on the building's real 32 x 32 m footprint.

Not what the game uses: the plan in the game is drawn by hand in Source/.../UnchangedMaze.cpp (a ring round the yard
with alleys out from it). Kept for its checks and as the earlier generated plans.

Cells are metres. x runs west to east, y north to south (the game's Y is 16 - y).
Fixed things come from UnchangedVilla.cpp: the stairwell, the elevator shafts, the nine doors.
Alleys are grown as loops: every new path leaves an existing alley and comes back to one,
so there is never a dead end, and no straight run outside the middle is longer than LIMIT.
"""
import random
import sys
from collections import deque

N = 32
LIMIT = 14
D4 = [(1, 0), (0, 1), (-1, 0), (0, -1)]


def rect(x0, y0, x1, y1):
    return {(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)}


def line(pts):
    cells = []
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        if x0 == x1:
            step = 1 if y1 >= y0 else -1
            cells += [(x0, y) for y in range(y0, y1 + step, step)]
        else:
            step = 1 if x1 >= x0 else -1
            cells += [(x, y0) for x in range(x0, x1 + step, step)]
    return cells


STAIRWELL = rect(14, 3, 19, 11)
SHAFTS = rect(13, 21, 14, 22) | rect(17, 21, 18, 22)
BETWEEN_SHAFTS = {(15, 21), (15, 22)}
DOORBACK = {(8, 0), (8, 1), (8, 30), (8, 31), (23, 0), (23, 1), (23, 30), (23, 31)}
INNER = {'NW': rect(3, 6, 4, 10), 'SW': rect(3, 21, 4, 25), 'NE': rect(27, 6, 28, 10), 'SE': rect(27, 21, 28, 25)}
# where each inner stair is entered: the lower floor at one end, the upper floor at the other
LOW_END = {'NW': [(3, 11), (4, 11)], 'SW': [(3, 20), (4, 20)], 'NE': [(27, 11), (28, 11)], 'SE': [(27, 20), (28, 20)]}
HIGH_END = {'NW': [(3, 5), (4, 5)], 'SW': [(3, 26), (4, 26)], 'NE': [(27, 5), (28, 5)], 'SE': [(27, 26), (28, 26)]}
# door number -> the cell you stand on, and where the door is drawn (metres)
DOORS = {
    1: ((0, 0), (1.0, 0.0)), 2: ((7, 0), (8.0, 1.0)), 3: ((0, 15), (0.0, 16.0)), 4: ((7, 31), (8.0, 31.0)),
    5: ((0, 31), (1.0, 32.0)), 6: ((31, 0), (31.0, 0.0)), 7: ((24, 0), (24.0, 1.0)), 8: ((24, 31), (24.0, 31.0)),
    9: ((31, 31), (31.0, 32.0)),
}


class Floor:
    def __init__(self, name):
        self.name = name
        self.W = set()       # walkable
        self.F = set()       # never walkable
        self.plaza = set()   # open ground, wider than an alley
        self.exempt = set()  # not counted against LIMIT
        self.void = set()
        self.pile = set()
        self.opens = []      # (cell, banned first directions)
        self.zone = None     # optional: cell -> bool, where new alleys may go

    def add(self, cells, exempt=False, plaza=False):
        for c in cells:
            self.W.add(c)
            if exempt or plaza:
                self.exempt.add(c)
            if plaza:
                self.plaza.add(c)

    def free(self, c):
        x, y = c
        return 0 <= x < N and 0 <= y < N and c not in self.W and c not in self.F


def near(fl, c):
    x, y = c
    return {(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1) if (dx or dy) and (x + dx, y + dy) in fl.W}


CLEAR = 2


def wnear(fl, c, r):
    x, y = c
    return {(x + dx, y + dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1)
            if (dx or dy) and (x + dx, y + dy) in fl.W}


def grow(fl, s, d0, rng, minlen=6, maxlen=34, budget=2500, first_seg=0, dist=None, go_len=10):
    """A path of new cells from s (walkable) that ends head-on in another walkable cell."""
    first_ok = wnear(fl, s, 1) | {s}
    P = []
    inP = set()
    spent = [0]

    def behind_start(w):
        return (w[0] - s[0]) * d0[0] + (w[1] - s[1]) * d0[1] <= 0

    def place(c, d, seg):
        if not fl.free(c) or c in inP:
            return None
        for p in P[:-4]:
            if abs(p[0] - c[0]) <= CLEAR and abs(p[1] - c[1]) <= CLEAR:
                return None
        for p in P[:-2]:
            if abs(p[0] - c[0]) <= 1 and abs(p[1] - c[1]) <= 1:
                return None
        n1 = wnear(fl, c, 1)
        if not P:
            if not n1 <= first_ok:
                return None
            for dd in D4:
                n = (c[0] + dd[0], c[1] + dd[1])
                if n != s and n in fl.W:
                    return None
            if CLEAR > 1 and not all(behind_start(w) for w in wnear(fl, c, CLEAR)):
                return None
        elif n1:
            fwd = (c[0] + d[0], c[1] + d[1])
            side = {fwd, (fwd[0] - d[1], fwd[1] + d[0]), (fwd[0] + d[1], fwd[1] - d[0])}
            if fwd in fl.W and n1 <= side and len(P) + 1 >= minlen and fwd != s:
                return P + [c], fwd
            return None
        elif CLEAR > 1:
            n2 = wnear(fl, c, CLEAR)
            if n2:
                ahead = (c[0] + 2 * d[0], c[1] + 2 * d[1])
                if len(P) == 1 and all(behind_start(w) for w in n2):
                    pass
                elif ahead in fl.W and all((w[0] - c[0]) * d[0] + (w[1] - c[1]) * d[1] == 2 for w in n2):
                    pass
                else:
                    return None
        if len(P) + 1 >= maxlen:
            return None
        P.append(c)
        inP.add(c)
        got = step(c, d, seg)
        if got is None:
            P.pop()
            inP.discard(c)
        return got

    def step(cur, d, seg):
        spent[0] += 1
        if spent[0] > budget:
            return None
        opts = []
        if seg < LIMIT - 1:
            opts.append((d, seg + 1))
        if seg >= 2:
            opts.append(((-d[1], d[0]), 1))
            opts.append(((d[1], -d[0]), 1))
        rng.shuffle(opts)
        if dist is not None:
            sign = 1.0 if len(P) < go_len else -1.0

            def key(o):
                nd = o[0]
                look = (cur[0] + 2 * nd[0], cur[1] + 2 * nd[1])
                return sign * dist.get(look, 0) + rng.random() * 1.6
            opts.sort(key=key, reverse=True)
        for nd, nseg in opts:
            got = place((cur[0] + nd[0], cur[1] + nd[1]), nd, nseg)
            if got is not None:
                return got
        return None

    return place((s[0] + d0[0], s[1] + d0[1]), d0, first_seg + 1)


def runs(W):
    """Every maximal straight run of walkable cells, as a list of cells."""
    out = []
    for y in range(N):
        cur = []
        for x in range(N + 1):
            if (x, y) in W:
                cur.append((x, y))
            else:
                if len(cur) > 1:
                    out.append(cur)
                cur = []
    for x in range(N):
        cur = []
        for y in range(N + 1):
            if (x, y) in W:
                cur.append((x, y))
            else:
                if len(cur) > 1:
                    out.append(cur)
                cur = []
    return out


def longest_run(W, exempt):
    best = 0
    for r in runs(W):
        best = max(best, sum(1 for c in r if c not in exempt))
    return best


def solid_blocks(W):
    seen = set()
    blocks = []
    for x in range(N):
        for y in range(N):
            if (x, y) in W or (x, y) in seen:
                continue
            comp = []
            q = deque([(x, y)])
            seen.add((x, y))
            while q:
                c = q.popleft()
                comp.append(c)
                for d in D4:
                    n = (c[0] + d[0], c[1] + d[1])
                    if 0 <= n[0] < N and 0 <= n[1] < N and n not in W and n not in seen:
                        seen.add(n)
                        q.append(n)
            blocks.append(comp)
    return blocks


def blocks_ok(W, ignore=frozenset(), minarea=8, minside=2):
    for comp in solid_blocks(W):
        if all(c in ignore for c in comp):
            continue
        xs = [c[0] for c in comp]
        ys = [c[1] for c in comp]
        if len(comp) < minarea or min(max(xs) - min(xs), max(ys) - min(ys)) + 1 < minside:
            return False
    return True


def has_square(W, plaza):
    for (x, y) in W:
        sq = [(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)]
        if all(c in W for c in sq) and not all(c in plaza for c in sq):
            return True
    return False


def degree(W, c):
    return sum(1 for d in D4 if (c[0] + d[0], c[1] + d[1]) in W)


def accept(fl, path):
    W2 = fl.W | set(path)
    if longest_run(W2, fl.exempt) > LIMIT:
        return False
    if has_square(W2, fl.exempt):
        return False
    return blocks_ok(W2, fl.pile)


def t_starts(fl):
    out = []
    pending = {o[0] for o in fl.opens}
    for c in fl.W:
        if c in pending:
            continue
        for d in D4:
            a = (c[0] - d[1], c[1] + d[0])
            b = (c[0] + d[1], c[1] - d[0])
            if a not in fl.W or b not in fl.W:
                continue
            if (c[0] - d[0], c[1] - d[1]) in fl.W and c not in fl.plaza:
                continue
            if c not in fl.plaza and (degree(fl.W, a) > 2 or degree(fl.W, b) > 2) and a not in fl.plaza and b not in fl.plaza:
                continue
            ahead = [(c[0] + d[0] * k, c[1] + d[1] * k) for k in (1, 2, 3)]
            if all(fl.free(n) for n in ahead):
                out.append((c, d))
    return out


def loops(fl):
    """Independent loops: the blocks you can walk all the way round (the pile in the yard is not one)."""
    seen = set()
    count = 0
    for x in range(N):
        for y in range(N):
            if (x, y) in fl.W or (x, y) in seen:
                continue
            comp = []
            edge = False
            q = deque([(x, y)])
            seen.add((x, y))
            while q:
                c = q.popleft()
                comp.append(c)
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        n = (c[0] + dx, c[1] + dy)
                        if not (0 <= n[0] < N and 0 <= n[1] < N):
                            edge = True
                            continue
                        if n not in fl.W and n not in seen:
                            seen.add(n)
                            q.append(n)
            if not edge and not all(c in fl.pile for c in comp):
                count += 1
    return count


def components(W):
    seen = set()
    out = []
    for c in W:
        if c in seen:
            continue
        comp = set()
        q = deque([c])
        seen.add(c)
        while q:
            p = q.popleft()
            comp.add(p)
            for d in D4:
                n = (p[0] + d[0], p[1] + d[1])
                if n in W and n not in seen:
                    seen.add(n)
                    q.append(n)
        out.append(comp)
    return out


def coverage(fl):
    """How far the deepest ordinary wall cell is from any alley."""
    dist = {c: 0 for c in fl.W}
    q = deque(fl.W)
    while q:
        c = q.popleft()
        for d in D4:
            n = (c[0] + d[0], c[1] + d[1])
            if 0 <= n[0] < N and 0 <= n[1] < N and n not in dist:
                dist[n] = dist[c] + 1
                q.append(n)
    vals = [v for c, v in dist.items() if c not in fl.W and c not in fl.F]
    return (max(vals), sum(vals) / len(vals)) if vals else (0, 0.0)


def depth_field(fl):
    """Distance of every cell from the nearest alley or fixed thing."""
    dist = {c: 0 for c in fl.W | fl.F}
    q = deque(dist)
    while q:
        c = q.popleft()
        for d in D4:
            n = (c[0] + d[0], c[1] + d[1])
            if 0 <= n[0] < N and 0 <= n[1] < N and n not in dist:
                dist[n] = dist[c] + 1
                q.append(n)
    return dist


def fill(fl, rng, target_loops, tries=200, depth2=3):
    # the loose ends first
    order = list(fl.opens)
    rng.shuffle(order)
    for cell, banned in order:
        if degree(fl.W, cell) >= 2:
            continue
        for _ in range(80):
            dirs = [d for d in D4 if d not in banned and fl.free((cell[0] + d[0], cell[1] + d[1]))]
            if not dirs:
                break
            d = rng.choice(dirs)
            k = 0
            while (cell[0] - d[0] * (k + 1), cell[1] - d[1] * (k + 1)) in fl.W:
                k += 1
            got = grow(fl, cell, d, rng, minlen=4, first_seg=min(k, LIMIT - 2), dist=depth_field(fl), go_len=rng.randint(4, 12))
            if got and accept(fl, got[0]):
                fl.add(got[0])
                break
    fl.opens = [o for o in fl.opens if degree(fl.W, o[0]) < 2]
    if fl.opens:
        return False
    global CLEAR
    # first with two metres of wall between alleys, then one metre where a block is still deep
    for clear, floor_depth, limit in ((2, 0, tries), (1, depth2, tries)):
        CLEAR = clear
        fails = 0
        while loops(fl) < target_loops and fails < limit:
            dist = depth_field(fl)
            cands = []
            weights = []
            for c, d in t_starts(fl):
                v = max(dist.get((c[0] + d[0] * k, c[1] + d[1] * k), 0) for k in (2, 3, 4))
                if v >= floor_depth:
                    cands.append((c, d))
                    weights.append(v ** 3 + 0.05)
            if not cands:
                break
            c, d = rng.choices(cands, weights=weights)[0]
            got = grow(fl, c, d, rng, minlen=5, dist=dist, go_len=rng.randint(4, 12))
            if got and accept(fl, got[0]):
                fl.add(got[0])
            else:
                fails += 1
    CLEAR = 2
    return True


def dead_ends(fl):
    return [c for c in fl.W if c not in fl.plaza and degree(fl.W, c) < 2]


def base(name):
    fl = Floor(name)
    fl.F |= STAIRWELL | SHAFTS | BETWEEN_SHAFTS | DOORBACK
    for r in INNER.values():
        fl.F |= r
    # the four tips of the old H are still there, a metre wide now
    fl.add(line([(0, 0), (7, 0), (7, 2)]))
    fl.add(line([(31, 0), (24, 0), (24, 2)]))
    fl.add(line([(0, 31), (7, 31), (7, 29)]))
    fl.add(line([(31, 31), (24, 31), (24, 29)]))
    for c in [(7, 2), (24, 2), (7, 29), (24, 29)]:
        fl.opens.append((c, []))
    return fl


def make8():
    fl = base('8')
    void = rect(13, 16, 19, 20) - rect(16, 16, 16, 20)
    fl.void = void
    fl.F |= void | (rect(13, 21, 19, 22) - {(16, 21), (16, 22)})
    fl.add(rect(14, 12, 17, 14), plaza=True)
    for pts in ([(12, 15), (20, 15)], [(12, 15), (12, 23)], [(20, 15), (20, 23)], [(12, 23), (20, 23)], [(16, 15), (16, 27)]):
        fl.add(line(pts), exempt=True)
    fl.opens.append(((16, 27), [(0, 1)]))
    fl.add(line([(0, 0), (0, 5), (2, 5), (2, 12), (0, 12), (0, 19), (2, 19), (2, 26), (0, 26), (0, 31)]))
    fl.add(line([(31, 0), (31, 5), (29, 5), (29, 12), (31, 12), (31, 19), (29, 19), (29, 26), (31, 26), (31, 31)]))
    for pts, end in (([(2, 5), (5, 5)], (5, 5)), ([(2, 26), (5, 26)], (5, 26)), ([(29, 5), (26, 5)], (26, 5)), ([(29, 26), (26, 26)], (26, 26))):
        fl.add(line(pts))
        fl.opens.append((end, []))
    return fl


def make7():
    fl = base('7')
    fl.F |= rect(22, 0, 23, 31) | rect(20, 3, 21, 11) | rect(15, 0, 21, 2) | rect(18, 12, 21, 14)
    fl.pile = rect(15, 17, 16, 18)
    fl.F |= fl.pile
    fl.add((rect(14, 12, 17, 14) | rect(12, 15, 19, 20)) - fl.pile, plaza=True)
    fl.add(line([(0, 16), (11, 16)]), exempt=True)
    fl.add(line([(0, 0), (0, 4), (2, 4), (2, 11), (0, 11), (0, 18), (2, 18), (2, 25), (0, 25), (0, 31)]))
    fl.add(line([(31, 0), (31, 4), (29, 4), (29, 11), (31, 11), (31, 18), (29, 18), (29, 25), (31, 25), (31, 31)]))
    for pts, end in (([(2, 11), (5, 11)], (5, 11)), ([(2, 20), (5, 20)], (5, 20)), ([(29, 11), (26, 11)], (26, 11)), ([(29, 20), (26, 20)], (26, 20))):
        fl.add(line(pts))
        fl.opens.append((end, []))
    return fl


def score(fl, target):
    mx, mean = coverage(fl)
    areas = [len(b) for b in solid_blocks(fl.W) if 8 <= len(b) <= 120]
    spread = 0.0
    if areas:
        m = sum(areas) / len(areas)
        spread = (sum((a - m) ** 2 for a in areas) / len(areas)) ** 0.5
    thin = 0
    for x in range(N):
        for y in range(N):
            if (x, y) in fl.W:
                continue
            if ((x - 1, y) in fl.W and (x + 1, y) in fl.W) or ((x, y - 1) in fl.W and (x, y + 1) in fl.W):
                thin += 1
    return -3.0 * abs(loops(fl) - target) - 2.0 * mx - 4.0 * mean - 0.05 * spread - 0.12 * thin


def build(make, target, seeds, want_components, depth2=3):
    best = None
    for seed in seeds:
        rng = random.Random(seed)
        fl = make()
        if not fill(fl, rng, target, depth2=depth2):
            continue
        if dead_ends(fl):
            continue
        if len(components(fl.W)) != want_components:
            continue
        sc = score(fl, target)
        if best is None or sc > best[0]:
            best = (sc, seed, fl)
    return best


def ascii_map(fl):
    rows = []
    for y in range(N):
        row = ''
        for x in range(N):
            c = (x, y)
            if c in fl.plaza:
                row += 'o'
            elif c in fl.W:
                row += '.'
            elif c in fl.void:
                row += '~'
            elif any(c in r for r in INNER.values()):
                row += 's'
            elif c in STAIRWELL:
                row += 'S'
            elif c in SHAFTS:
                row += 'E'
            else:
                row += '#'
        rows.append(row)
    return '\n'.join(rows)


if __name__ == '__main__':
    which = sys.argv[1]
    n = int(sys.argv[2])
    target = int(sys.argv[3])
    depth2 = int(sys.argv[4])
    make, comps = (make8, 1) if which == '8' else (make7, 2)
    got = build(make, target, range(n), comps, depth2)
    if not got:
        print('no valid floor')
    else:
        sc, seed, fl = got
        print(make.__name__, 'seed', seed, 'score', round(sc, 2), 'cells', len(fl.W), 'plaza', len(fl.plaza), 'loops', loops(fl),
              'longest', longest_run(fl.W, fl.exempt), 'coverage', coverage(fl))
        print(ascii_map(fl))
