# -*- coding: utf-8 -*-
"""Draws floors 7 and 8 from gen.py, measures them against the first plan, and writes the design page.

Not what the game uses: the plan in the game is drawn by hand in Source/.../UnchangedMaze.cpp (a ring round the yard
with alleys out from it). Kept for its checks and as the earlier generated plans."""
import heapq
import io
import random
import sys

import floor78_gen as gen
from floor78_gen import N, D4, rect, Floor

S = 15
OX = 44
OY = 22
VIEW_W = OX + 41 * S + 8
VIEW_H = OY + 32 * S + 22


def px(x):
    return OX + x * S


def py(y):
    return OY + y * S


# ---------------------------------------------------------------- the floors

def new_floor(which, seed, target, depth2):
    rng = random.Random(seed)
    fl = gen.make8() if which == '8' else gen.make7()
    assert gen.fill(fl, rng, target, depth2=depth2)
    assert not gen.dead_ends(fl)
    fl.stairwell = gen.STAIRWELL
    fl.shafts = gen.SHAFTS
    fl.inner = gen.INNER
    fl.low = gen.LOW_END
    fl.high = gen.HIGH_END
    fl.old = False
    return fl


def old_floor(which):
    fl = Floor('old' + which)
    fl.old = True
    fl.stairwell = rect(14, 6, 17, 11)
    fl.shafts = set()
    fl.inner = {'NW': rect(1, 1, 2, 5), 'NE': rect(29, 1, 30, 5), 'SW': rect(1, 26, 2, 30), 'SE': rect(29, 26, 30, 30)}
    fl.low = {'NW': [(1, 6), (2, 6)], 'SW': [(1, 25), (2, 25)], 'NE': [(29, 6), (30, 6)], 'SE': [(29, 25), (30, 25)]}
    fl.high = {'NW': [(1, 0), (2, 0)], 'SW': [(1, 31), (2, 31)], 'NE': [(29, 0), (30, 0)], 'SE': [(29, 31), (30, 31)]}
    if which == '7':
        fl.pile = rect(15, 16, 16, 17)
        fl.add((rect(14, 12, 17, 14) | rect(13, 15, 18, 18)) - fl.pile, plaza=True)
        W = rect(0, 0, 0, 31) | rect(6, 25, 6, 31) | rect(6, 0, 6, 19) | rect(12, 0, 12, 31) | rect(19, 0, 19, 31)
        W |= rect(0, 31, 19, 31) | rect(0, 25, 19, 25) | rect(0, 19, 19, 19) | rect(0, 14, 19, 14) | rect(0, 6, 12, 6) | rect(0, 0, 19, 0)
        W |= rect(25, 0, 25, 31) | rect(31, 0, 31, 31)
        for y in (31, 25, 19, 14, 6, 0):
            W |= rect(25, y, 31, y)
        fl.add(W)
    else:
        W = rect(0, 0, 0, 31) | rect(4, 14, 4, 31) | rect(4, 0, 4, 9) | rect(12, 0, 12, 31) | rect(19, 0, 19, 31)
        W |= rect(27, 24, 27, 31) | rect(27, 0, 27, 19) | rect(31, 0, 31, 31)
        for y in (31, 24, 19, 14, 0):
            W |= rect(0, y, 31, y)
        W |= rect(0, 9, 12, 9) | rect(19, 9, 31, 9) | rect(16, 15, 16, 18)
        fl.void = rect(13, 15, 15, 18) | rect(17, 15, 18, 18)
        fl.add(W)
    return fl


# ---------------------------------------------------------------- measuring

def corners_and_forks(fl):
    corners = forks = 0
    for c in fl.W:
        if c in fl.plaza:
            continue
        nb = [d for d in D4 if (c[0] + d[0], c[1] + d[1]) in fl.W]
        if len(nb) >= 3:
            forks += 1
        elif len(nb) == 2 and nb[0][0] != -nb[1][0]:
            corners += 1
    return corners, forks


def mean_sight(fl):
    total = 0
    count = 0
    for c in fl.W:
        if c in fl.plaza:
            continue
        best = 0
        for d in D4:
            k = 0
            while (c[0] + d[0] * (k + 1), c[1] + d[1] * (k + 1)) in fl.W:
                k += 1
            best = max(best, k)
        total += best
        count += 1
    return total / count


def longest_any(fl):
    return max(len(r) for r in gen.runs(fl.W))


def route(floors, start, goal):
    """Shortest walk, fewest turns among the shortest. A node is (floor, cell, heading)."""
    links = {}
    f7, f8 = floors['7'], floors['8']
    for k in f7.inner:
        for a in f7.low[k]:
            links.setdefault(('7', a), []).append(('8', f8.high[k][f7.low[k].index(a)]))
        for a in f8.high[k]:
            links.setdefault(('8', a), []).append(('7', f7.low[k][f8.high[k].index(a)]))
    best = {}
    heap = [(0, 0, start[0], start[1], None, None)]
    prev = {}
    tick = 0
    while heap:
        cost, _, fname, cell, head, came = heapq.heappop(heap)
        key = (fname, cell, head)
        if key in best:
            continue
        best[key] = cost
        prev[key] = came
        if (fname, cell) == goal:
            path = []
            k = key
            while k is not None:
                path.append(k)
                k = prev[k]
            path.reverse()
            return cost // 1000, cost % 1000, path
        fl = floors[fname]
        for d in D4:
            n = (cell[0] + d[0], cell[1] + d[1])
            if n in fl.W:
                turn = 1 if head is not None and head != d else 0
                tick += 1
                heapq.heappush(heap, (cost + 1000 + turn, tick, fname, n, d, key))
        for (of, oc) in links.get((fname, cell), []):
            tick += 1
            heapq.heappush(heap, (cost + 6000, tick, of, oc, None, key))
    return None


# ---------------------------------------------------------------- drawing

def merged_rows(cells):
    out = []
    for y in range(N):
        x = 0
        while x < N:
            if (x, y) in cells:
                x0 = x
                while (x, y) in cells:
                    x += 1
                out.append((x0, y, x - x0, 1))
            else:
                x += 1
    return out


def bbox(cells):
    xs = [c[0] for c in cells]
    ys = [c[1] for c in cells]
    return min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1


def r(x, y, w, h, cls, extra=''):
    return '<rect class="%s" x="%.1f" y="%.1f" width="%.1f" height="%.1f"%s/>' % (cls, px(x), py(y), w * S, h * S, extra)


DOOR_DRAW = {
    1: ((0.5, 0, 1.5, 0), (1.0, -0.35, 'middle')), 2: ((8, 0.5, 8, 1.5), (8.4, 1.3, 'start')),
    3: ((0, 15.5, 0, 16.5), (-0.4, 16.3, 'end')), 4: ((8, 30.5, 8, 31.5), (8.4, 31.3, 'start')),
    5: ((0.5, 32, 1.5, 32), (1.0, 32.95, 'middle')), 6: ((30.5, 0, 31.5, 0), (31.0, -0.35, 'middle')),
    7: ((24, 0.5, 24, 1.5), (23.6, 1.3, 'end')), 8: ((24, 30.5, 24, 31.5), (23.6, 31.3, 'end')),
    9: ((30.5, 32, 31.5, 32), (31.0, 32.95, 'middle')),
}
OLD_DOORS = {
    '7': [(0.45, 4), (9, 0.45), (0.45, 12), (9, 25.45), (0.45, 23), (31.55, 4), (31.55, 11), (16, 25.45), (31.55, 23)],
    '8': [(0.45, 5), (8, 0.45), (0.45, 13), (8, 24.45), (0.45, 28), (31.55, 5), (23, 24.45), (23, 9.45), (31.55, 28)],
}


def fork_near(fl, target, zone=None):
    best = None
    for c in fl.W:
        if c in fl.plaza or c in fl.exempt:
            continue
        if zone and not zone(c):
            continue
        if gen.degree(fl.W, c) < 3:
            continue
        dist = abs(c[0] - target[0]) + abs(c[1] - target[1])
        if best is None or dist < best[0]:
            best = (dist, c)
    return best[1]


def svg(fl, which, uid, label, paths=(), notes=True):
    o = []
    o.append('<svg viewBox="0 0 %d %d" role="img" aria-label="%s">' % (VIEW_W, VIEW_H, label))
    o.append('<defs><pattern id="st%s" width="6" height="6" patternUnits="userSpaceOnUse"><path d="M0 3h6" class="hatch"/></pattern>'
             '<pattern id="pit%s" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 3.5h7" class="hatch2"/></pattern></defs>' % (uid, uid))
    o.append(r(0, 0, 32, 32, 'shell'))
    for (x, y, w, h) in merged_rows(fl.W):
        o.append(r(x, y, w, h, 'walk'))
    if fl.void:
        for (x, y, w, h) in merged_rows(fl.void):
            o.append(r(x, y, w, h, 'void', ' fill="url(#pit%s)"' % uid))
    if fl.pile:
        o.append(r(*bbox(fl.pile), 'pile'))
    x, y, w, h = bbox(fl.stairwell)
    o.append(r(x, y, w, h, 'well'))
    o.append('<text class="lbl" x="%.1f" y="%.1f" text-anchor="middle">중앙 계단</text>' % (px(x + w / 2), py(y + h / 2) + 4))
    if not fl.old:
        o.append(r(32, 13, 9, 6, 'well'))
        o.append('<text class="lbl" x="%.1f" y="%.1f" text-anchor="middle">동쪽 계단</text>' % (px(36.5), py(16) + 4))
        for sh in (rect(13, 21, 14, 22), rect(17, 21, 18, 22)):
            o.append(r(*bbox(sh), 'shaft'))
    else:
        o.append(r(32, 14, 6, 4, 'well'))
    for k, cells in fl.inner.items():
        x, y, w, h = bbox(cells)
        o.append(r(x, y, w, h, 'stair', ' fill="url(#st%s)"' % uid))
        if notes:
            o.append('<text class="lbl s" x="%.1f" y="%.1f" text-anchor="middle">%s</text>' % (px(x + w / 2), py(y + h / 2) + 4, k))
    for path in paths:
        pts = ' '.join('%.1f,%.1f' % (px(c[0] + 0.5), py(c[1] + 0.5)) for c in path)
        o.append('<polyline class="route" points="%s"/>' % pts)
    if fl.old:
        for (dx, dy) in OLD_DOORS[which]:
            o.append('<circle class="door" cx="%.1f" cy="%.1f" r="3.6"/>' % (px(dx), py(dy)))
    else:
        for num, (seg, lab) in DOOR_DRAW.items():
            o.append('<line class="doorline" x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f"/>' % (px(seg[0]), py(seg[1]), px(seg[2]), py(seg[3])))
            o.append('<text class="num" x="%.1f" y="%.1f" text-anchor="%s">%s0%d</text>' % (px(lab[0]), py(lab[1]), lab[2], which, num))
        # the three signs
        red = (16.0, 16.0) if which == '7' else (16.5, 18.5)
        blue = fork_near(fl, (7, 8), (lambda c: c[0] < 20) if which == '7' else None)
        yellow = fork_near(fl, (27, 17), (lambda c: c[0] > 23)) if which == '7' else fork_near(fl, (25, 24))
        for (cx, cy), col in ((red, '#e0457b'), ((blue[0] + .5, blue[1] + .5), '#35b7c9'), ((yellow[0] + .5, yellow[1] + .5), '#d9a441')):
            o.append('<circle cx="%.1f" cy="%.1f" r="5" fill="%s" opacity=".95"/><circle cx="%.1f" cy="%.1f" r="12" fill="%s" opacity=".2"/>'
                     % (px(cx), py(cy), col, px(cx), py(cy), col))
        if which == '7':
            o.append('<path class="block" d="M%.1f %.1f v%.1f"/>' % (px(32), py(15), 2 * S))
            o.append('<text class="note" x="%.1f" y="%.1f" text-anchor="middle">7층 문은 열면 벽</text>' % (px(36.5), py(12.4)))
            o.append('<text class="note" x="%.1f" y="%.1f" text-anchor="middle">여기로 들어온다</text>' % (px(16.5), py(9.2)))
            o.append('<text class="lbl" x="%.1f" y="%.1f" text-anchor="middle">홀</text>' % (px(13.5), py(19.5) + 4))
        else:
            o.append('<path class="block" d="M%.1f %.1f h%.1f"/>' % (px(15), py(12), 2 * S))
            o.append('<text class="note" x="%.1f" y="%.1f" text-anchor="middle">8층 문은 벽돌로 막힘</text>' % (px(16.5), py(9.2)))
            o.append('<text class="note" x="%.1f" y="%.1f" text-anchor="middle">여기로 들어온다</text>' % (px(36.5), py(12.4)))
    o.append('</svg>')
    return '\n'.join(o)


def split_path(path):
    """A route as one polyline per floor visit: {'7': [[cells]...], '8': [...]}."""
    out = {'7': [], '8': []}
    cur = None
    last = None
    for (fname, cell, head) in path:
        if fname != last:
            cur = []
            out[fname].append(cur)
            last = fname
        cur.append(cell)
    return out


def ascii_rows(fl):
    return gen.ascii_map(fl)


# ---------------------------------------------------------------- the page

def main(out_path):
    new7 = new_floor('7', 88, 8, 2)
    new8 = new_floor('8', 97, 8, 3)
    old7 = old_floor('7')
    old8 = old_floor('8')
    newf = {'7': new7, '8': new8}
    oldf = {'7': old7, '8': old8}

    def facts(fl):
        corners, forks = corners_and_forks(fl)
        return {
            'area': len(fl.W), 'alley': len(fl.W) - len(fl.plaza), 'loops': gen.loops(fl),
            'straight': gen.longest_run(fl.W, fl.exempt), 'any': longest_any(fl),
            'corners': corners, 'forks': forks, 'sight': mean_sight(fl),
        }

    F = {k: facts(v) for k, v in (('n7', new7), ('n8', new8), ('o7', old7), ('o8', old8))}
    lobby = ('7', (15, 12))
    walks = {
        'a': (route(newf, lobby, ('7', (0, 15))), route(oldf, lobby, ('7', (0, 12)))),
        'b': (route(newf, lobby, ('7', (31, 0))), route(oldf, lobby, ('7', (31, 4)))),
        'c': (route(newf, ('8', (31, 15)), ('8', (0, 0))), route(oldf, ('8', (31, 15)), ('8', (0, 5)))),
    }
    for k, v in F.items():
        print(k, v)
    for k, (a, b) in walks.items():
        print(k, 'new', a[0], a[1], 'old', b[0], b[1])

    shown = split_path(walks['b'][0][2])
    svg7 = svg(new7, '7', 'a', '7층 평면, 둘째 판', shown['7'])
    svg8 = svg(new8, '8', 'b', '8층 평면, 둘째 판', shown['8'])
    svg7o = svg(old7, '7', 'c', '7층 평면, 첫 판', notes=False)
    svg8o = svg(old8, '8', 'd', '8층 평면, 첫 판', notes=False)

    def row(name, key, fmt='%d', unit=''):
        cells = ''.join('<td>%s%s</td>' % (fmt % F[k][key], unit) for k in ('o7', 'n7', 'o8', 'n8'))
        return '<tr><td class="k">%s</td>%s</tr>' % (name, cells)

    table = '\n'.join([
        row('걸을 수 있는 바닥', 'area', unit='㎡'),
        row('그 가운데 폭 1m 골목', 'alley', unit='m'),
        row('돌 수 있는 고리', 'loops', unit='개'),
        row('가장 긴 곧은 길 (가운데 빼고)', 'straight', unit='m'),
        row('가운데까지 넣으면', 'any', unit='m'),
        row('꺾이는 모퉁이', 'corners', unit='곳'),
        row('갈림목', 'forks', unit='곳'),
        row('한 자리에서 가장 멀리 보이는 거리 (평균)', 'sight', fmt='%.1f', unit='m'),
    ])

    def wrow(name, key):
        a, b = walks[key]
        return '<tr><td class="k">%s</td><td>%dm · %d번 꺾음</td><td>%dm · %d번 꺾음</td></tr>' % (name, b[0], b[1], a[0], a[1])

    wtable = '\n'.join([
        wrow('7층 중앙 계단 → 703호', 'a'),
        wrow('7층 중앙 계단 → 706호 (8층을 거쳐서)', 'b'),
        wrow('8층 동쪽 계단 → 801호', 'c'),
    ])

    page = io.open(sys.argv[2], encoding='utf-8').read()
    for key, val in (('SVG7', svg7), ('SVG8', svg8), ('SVG7OLD', svg7o), ('SVG8OLD', svg8o), ('TABLE', table), ('WALKS', wtable),
                     ('GRID7', ascii_rows(new7)), ('GRID8', ascii_rows(new8))):
        page = page.replace('{{%s}}' % key, val)
    nums = {
        'A7': F['n7']['alley'], 'A8': F['n8']['alley'], 'OA7': F['o7']['alley'], 'OA8': F['o8']['alley'],
        'AREA7': F['n7']['area'], 'AREA8': F['n8']['area'], 'OAREA7': F['o7']['area'], 'OAREA8': F['o8']['area'],
        'L7': F['n7']['loops'], 'L8': F['n8']['loops'], 'C7': F['n7']['corners'], 'C8': F['n8']['corners'],
        'OC7': F['o7']['corners'], 'OC8': F['o8']['corners'],
        'S7': '%.1f' % F['n7']['sight'], 'S8': '%.1f' % F['n8']['sight'], 'OS7': '%.1f' % F['o7']['sight'], 'OS8': '%.1f' % F['o8']['sight'],
        'ANY7': F['n7']['any'], 'ANY8': F['n8']['any'],
        'WB_NEW': '%dm' % walks['b'][0][0], 'WB_NEW_T': walks['b'][0][1], 'WB_OLD': '%dm' % walks['b'][1][0], 'WB_OLD_T': walks['b'][1][1],
    }
    for key, val in nums.items():
        page = page.replace('{{%s}}' % key, str(val))
    assert '{{' not in page, page[page.index('{{'):page.index('{{') + 40]
    io.open(out_path, 'w', encoding='utf-8', newline='\n').write(page)
    print('written', out_path)


if __name__ == '__main__':
    main(sys.argv[1])
