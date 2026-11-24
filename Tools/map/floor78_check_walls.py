# Replays BuildMazeFloor's wall rules on the two plans and lists every edge left open
import floor78_render as render, floor78_gen as gen
grids = {7: gen.ascii_map(render.new_floor('7', 25, 21, 2)).split('\n'), 8: gen.ascii_map(render.new_floor('8', 57, 20, 3)).split('\n')}
STAIRS = [(3, 6, 4, 10, 11, 5), (3, 21, 4, 25, 20, 26), (27, 6, 28, 10, 11, 5), (27, 21, 28, 25, 20, 26)]
def at(floor, x, row):
    if not (0 <= x < 32 and 0 <= row < 32):
        return '#'
    if floor == 7 and 15 <= x <= 16 and 17 <= row <= 18:
        return 'o'
    return grids[floor][row][x]
def kind(floor, x, y):
    if 32 <= x < 41 and -3 <= y < 3:
        return 'Well'
    if floor == 7 and 14 <= x < 20 and 4 <= y < 13:
        return 'Well'
    c = at(floor, x, 15 - y)
    return {'.': 'Walk', 'o': 'Walk', 's': 'Shaft', '~': 'Opening'}.get(c, 'None')
def way_in(floor, x, row, sx, srow):
    for (x0, r0, x1, r1, low, high) in STAIRS:
        if x0 <= sx <= x1 and r0 <= srow <= r1:
            return x0 <= x <= x1 and row == (low if floor == 7 else high)
    return False
for floor in (7, 8):
    barriers = set()
    openings = []
    lower = floor == 7
    for y in range(-16, 16):
        for x in range(0, 41):
            mine = kind(floor, x, y)
            if mine == 'None':
                continue
            for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
                edge = frozenset([(x, y), (x + dx, y + dy)])
                east_well = 32 <= x < 41 and -3 <= y < 3
                if mine == 'Well' and ((dx == -1) if east_well else (dy == -1)):
                    if kind(floor, x + dx, y + dy) != 'Well':
                        barriers.add((edge, 'doorway'))
                    continue
                theirs = kind(floor, x + dx, y + dy)
                if theirs == 'None':
                    barriers.add((edge, 'wall'))
                elif mine == 'Walk' and theirs == 'Shaft':
                    if not way_in(floor, x, 15 - y, x + dx, 15 - (y + dy)):
                        barriers.add((edge, 'wall'))
                    else:
                        openings.append(('way in', x, 15 - y))
                elif mine == 'Walk' and theirs == 'Well':
                    ew = 32 <= x + dx < 41 and -3 <= y + dy < 3
                    door = (dx == 1) if ew else (dy == 1)
                    barriers.add((edge, 'doorway' if door else 'wall'))
                elif mine == 'Walk' and theirs == 'Opening':
                    barriers.add((edge, 'rail'))
    closed = {b[0] for b in barriers}
    loose = []
    for y in range(-17, 17):
        for x in range(-1, 42):
            for dx, dy in ((0, 1), (1, 0)):
                a, b = kind(floor, x, y), kind(floor, x + dx, y + dy)
                if a == b:
                    continue
                edge = frozenset([(x, y), (x + dx, y + dy)])
                if edge not in closed:
                    loose.append((a, b, x, 15 - y, dx, dy))
    kinds = {}
    for _, k in barriers:
        kinds[k] = kinds.get(k, 0) + 1
    print('floor', floor, kinds)
    print('  open on purpose:', sorted(set(openings)))
    print('  left open:', [l for l in loose if not (set(l[:2]) == {'Walk', 'Shaft'})])
    print('  walk-shaft open:', sorted(set((l[2], l[3]) for l in loose if set(l[:2]) == {'Walk', 'Shaft'})))
