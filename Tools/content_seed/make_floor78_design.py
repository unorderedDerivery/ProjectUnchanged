# Writes Docs/기획/7-8층_맵_설계.html: the proposal for floors 7 and 8 as one block of alleys, with its plans drawn
# from the rectangles below. The rectangles are in the villa's own cells (1 cell = 1 m, x 0..32 west to east,
# y -16..16 south to north), the same units UnchangedVilla.cpp builds floors from, so a plan that is agreed here can be
# typed into the game as it stands.
# Usage: python Tools/content_seed/make_floor78_design.py

import io
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "Docs", "기획", "7-8층_맵_설계.html")
S = 15  # pixels per cell

CENTRAL = (14, 4, 18, 10)
EAST = (32, -2, 38, 2)

# what the lower floors look like, for comparison: two wings, a bar, the tips, the lift hall and the stair lobby
OLD = [(0, -16, 2, 16), (30, -16, 32, 16), (2, -1, 30, 1), (12, -5, 20, -1), (14, 1, 18, 4),
       (2, 14, 8, 16), (24, 14, 30, 16), (2, -16, 8, -14), (24, -16, 30, -14)]

def lattice(xs, ys, x0, x1, y0=-16, y1=16):
    """Alleys one cell wide along every x in xs and every y in ys: a grid of square rings."""
    return [(x, y0, x + 1, y1) for x in xs] + [(x0, y, x1, y + 1) for y in ys]


def cut(rects, hole):
    """Takes hole out of every rectangle that crosses it, leaving the pieces either side."""
    hx0, hy0, hx1, hy1 = hole
    out = []
    for x0, y0, x1, y1 in rects:
        if x1 <= hx0 or x0 >= hx1 or y1 <= hy0 or y0 >= hy1:
            out.append((x0, y0, x1, y1))
            continue
        if y1 - y0 == 1 and hy0 <= y0 and y1 <= hy1:      # an alley running east-west
            if x0 < hx0:
                out.append((x0, y0, hx0, y1))
            if x1 > hx1:
                out.append((hx1, y0, x1, y1))
        elif x1 - x0 == 1 and hx0 <= x0 and x1 <= hx1:    # an alley running north-south
            if y0 < hy0:
                out.append((x0, y0, x1, hy0))
            if y1 > hy1:
                out.append((x0, hy1, x1, y1))
        else:
            out.append((x0, y0, x1, y1))
    return out


# the four inner stairs stand in the four corners, alike to the last step: 2 m wide, 5 m long
STAIRS = [("NW", (1, 10, 3, 15)), ("NE", (29, 10, 31, 15)), ("SW", (1, -15, 3, -10)), ("SE", (29, -15, 31, -10))]
YARD = (13, -3, 19, 1)

# Floor 7 is two grids of rings that do not touch: the west one, which the central stairs reach, and the east one,
# which is reached only by going up to floor 8 and coming down one of the east stairs.
_west7 = lattice((0, 6, 12, 19), (-16, -10, -4, 1, 9, 15), 0, 20)
_west7 = cut(_west7, (13, 9, 19, 10))      # the stairwell stands where this alley would run
_west7 = cut(_west7, (6, -9, 7, -4))       # two rings knocked into one long one
_east7 = lattice((25, 31), (-16, -10, -4, 1, 9, 15), 25, 32)
F7 = {
    "walk": _west7 + _east7 + [(14, 1, 18, 4), YARD],
    "solid": [(15, -2, 17, 0)],
    "stairs": STAIRS,
    "doors": [("701", 0, 12, "w"), ("702", 9, 16, "n"), ("703", 0, 4, "w"), ("704", 9, -9, "n"), ("705", 0, -7, "w"),
              ("706", 32, 12, "e"), ("707", 32, 5, "e"), ("708", 16, -9, "n"), ("709", 32, -7, "e")],
    "signs": [(16, -3.5, "#e0457b", "붉은 간판"), (6.5, 9.5, "#35b7c9", "푸른 간판"), (25.5, -9.5, "#d9a441", "노란 등")],
    "marks": [("central", "중앙 계단: 7층까지 온다"), ("east_blocked", "동쪽 계단 문: 열면 벽")],
}

# Floor 8 is one grid, set half a block off floor 7's: every stair comes up at a corner that looks like the one below
# and is not over it. The middle block has no floor; one bridge crosses it.
_all8 = lattice((0, 4, 12, 19, 27, 31), (-16, -9, -4, 1, 6, 15), 0, 32)
_all8 = cut(_all8, (13, 6, 19, 7))         # the stairwell
_all8 = cut(_all8, (4, 2, 5, 6))
_all8 = cut(_all8, (27, -8, 28, -4))
F8 = {
    "walk": _all8 + [(16, -3, 17, 1)],
    "void": [(13, -3, 16, 1), (17, -3, 19, 1)],
    "solid": [],
    "stairs": STAIRS,
    "doors": [("801", 0, 11, "w"), ("802", 8, 16, "n"), ("803", 0, 3, "w"), ("804", 8, -8, "n"), ("805", 0, -12, "w"),
              ("806", 32, 11, "e"), ("807", 23, -8, "n"), ("808", 23, 7, "n"), ("809", 32, -12, "e")],
    "signs": [(16.5, -1, "#e0457b", "아래로 붉은 간판"), (4.5, 6.5, "#35b7c9", "푸른 간판"), (27.5, -8.5, "#d9a441", "노란 등")],
    "marks": [("central_blocked", "중앙 계단 문: 벽돌로 막힘"), ("east", "동쪽 계단: 8층으로 온다")],
}


def area(rects, minus=()):
    cells = set()
    for x0, y0, x1, y1 in rects:
        cells |= {(x, y) for x in range(x0, x1) for y in range(y0, y1)}
    for x0, y0, x1, y1 in minus:
        cells -= {(x, y) for x in range(x0, x1) for y in range(y0, y1)}
    return len(cells)


def px(x):
    return (x + 1) * S


def py(y):
    return (16 - y + 1) * S


def rect(r, cls, extra=""):
    x0, y0, x1, y1 = r
    return '<rect class="%s" x="%.1f" y="%.1f" width="%.1f" height="%.1f" %s/>' % (cls, px(x0), py(y1), (x1 - x0) * S, (y1 - y0) * S, extra)


def plan(floor=None, title=""):
    w, h = (38 + 2) * S, 34 * S
    out = ['<svg viewBox="0 0 %d %d" role="img" aria-label="%s">' % (w, h, title)]
    out.append('<defs><pattern id="steps" width="6" height="6" patternUnits="userSpaceOnUse"><path d="M0 3h6" class="hatch"/></pattern>'
               '<pattern id="pit" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 3.5h7" class="hatch"/></pattern></defs>')
    out.append(rect((0, -16, 32, 16), "shell"))
    out.append(rect(CENTRAL, "well"))
    out.append(rect(EAST, "well"))
    out.append('<text class="lbl" x="%d" y="%d">중앙 계단</text>' % (px(14.3), py(6.6)))
    out.append('<text class="lbl" x="%d" y="%d">동쪽 계단</text>' % (px(32.4), py(-0.3)))
    if floor is None:
        for r in OLD:
            out.append(rect(r, "walk"))
        out.append('<text class="lbl" x="%d" y="%d">가운데 복도</text>' % (px(6), py(-0.3)))
        out.append('<text class="lbl v" x="%d" y="%d" transform="rotate(-90 %d %d)">서쪽 복도</text>' % (px(1.2), py(-8), px(1.2), py(-8)))
        out.append('<text class="lbl v" x="%d" y="%d" transform="rotate(-90 %d %d)">동쪽 복도</text>' % (px(31.2), py(-8), px(31.2), py(-8)))
    else:
        for r in floor["walk"]:
            out.append(rect(r, "walk"))
        for r in floor.get("void", []):
            out.append(rect(r, "void", 'fill="url(#pit)"'))
        for r in floor["solid"]:
            out.append(rect(r, "pile"))
        for name, r in floor["stairs"]:
            out.append(rect(r, "stair", 'fill="url(#steps)"'))
            out.append('<text class="lbl s" x="%.0f" y="%.0f">%s</text>' % (px(r[0]) + 2, py(r[1]) - 4, name))
        for label, x, y, side in floor["doors"]:
            dx = {"w": 0.45, "e": -0.45}.get(side, 0)
            dy = {"n": -0.45, "s": 0.45}.get(side, 0)
            out.append('<circle class="door" cx="%.1f" cy="%.1f" r="4.2"/>' % (px(x + dx), py(y + dy)))
            tx = px(x) + (12 if side == "w" else 8 if side == "e" else -10)
            ty = py(y) + (4 if side in "we" else (-9 if side == "n" else 16))
            out.append('<text class="num" x="%.0f" y="%.0f">%s</text>' % (tx, ty, label))
        for x, y, colour, name in floor["signs"]:
            out.append('<circle cx="%.1f" cy="%.1f" r="6" fill="%s" opacity="0.9"/><circle cx="%.1f" cy="%.1f" r="13" fill="%s" opacity="0.18"/>' % (px(x), py(y), colour, px(x), py(y), colour))
        for kind, text in floor["marks"]:
            if kind.startswith("central"):
                out.append('<text class="note" x="%d" y="%d">%s</text>' % (px(10.5), py(10.6), text))
                if kind.endswith("blocked"):
                    out.append('<path class="block" d="M%d %d h%d"/>' % (px(15), py(4), 2 * S))
            else:
                out.append('<text class="note" x="%d" y="%d">%s</text>' % (px(26.4), py(5.3), text))
                if kind.endswith("blocked"):
                    out.append('<path class="block" d="M%d %d v%d"/>' % (px(32), py(1), 2 * S))
    out.append("</svg>")
    return "\n".join(out)


def section():
    # a cut through the block, not to scale: which stairs reach which floor
    return """<svg viewBox="0 0 640 250" role="img" aria-label="7층과 8층의 단면">
<rect class="shell" x="60" y="30" width="470" height="180"/>
<path class="lvl" d="M60 120h470M60 210h470M60 30h470"/>
<text class="lbl" x="66" y="52">8층</text><text class="lbl" x="66" y="142">7층</text><text class="lbl" x="66" y="232">6층</text>
<rect class="well" x="250" y="120" width="56" height="130"/><text class="lbl s" x="254" y="238">중앙 계단</text>
<path class="block" d="M250 120h56"/><text class="note" x="196" y="112">8층 문은 막힘</text>
<rect class="well" x="530" y="30" width="56" height="220"/><text class="lbl s" x="534" y="238">동쪽 계단</text>
<path class="block" d="M530 130v70"/><text class="note" x="446" y="200">7층 문은 벽</text>
<rect class="void" x="330" y="30" width="70" height="90" fill="url(#pit2)"/>
<defs><pattern id="pit2" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 3.5h7" class="hatch"/></pattern></defs>
<text class="lbl s" x="336" y="80">뚫린 곳</text><path class="lvl" d="M330 62h70"/><text class="note" x="404" y="66">다리</text>
<path class="flight" d="M110 205 L160 125"/><text class="lbl s" x="98" y="118">NW</text>
<path class="flight" d="M440 205 L490 125"/><text class="lbl s" x="494" y="170">SE</text>
<path class="flight" d="M440 115 L470 125 M455 205 L500 125" opacity="0"/>
<path class="flight" d="M200 205 L230 165 M190 165h40"/><text class="lbl s" x="176" y="160">다락</text>
<circle cx="365" cy="190" r="6" fill="#e0457b"/><circle cx="365" cy="190" r="14" fill="#e0457b" opacity="0.18"/>
</svg>"""


def main():
    cells_old = sum((r[2] - r[0]) * (r[3] - r[1]) for r in OLD)
    cells7 = area(F7["walk"], F7["solid"])
    cells8 = area(F8["walk"])
    html = """<!doctype html>
<html lang="ko">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>7·8층 맵 설계</title>
<link rel="stylesheet" href="문서.css">
<style>
svg{width:100%;height:auto;display:block;background:var(--panel);border:1px solid var(--line);border-radius:6px}
.shell{fill:var(--chip);stroke:var(--dim);stroke-width:1.5}
.walk{fill:var(--bg);stroke:var(--line);stroke-width:.6}
.well{fill:none;stroke:var(--dim);stroke-width:1.2;stroke-dasharray:4 3}
.void{stroke:var(--warn);stroke-width:1}
.pile{fill:var(--dim)}
.stair{stroke:var(--accent);stroke-width:1.4}
.hatch{stroke:var(--accent);stroke-width:1.1}
.door{fill:var(--accent)}
.num{font:600 11px sans-serif;fill:var(--ink)}
.lbl{font:11px sans-serif;fill:var(--dim)}
.lbl.s{font-size:10px;fill:var(--accent)}
.note{font:600 10.5px sans-serif;fill:var(--warn)}
.block{stroke:var(--warn);stroke-width:4;fill:none}
.lvl{stroke:var(--dim);stroke-width:1;fill:none}
.flight{stroke:var(--accent);stroke-width:3;fill:none}
.plans{display:grid;grid-template-columns:1fr 1fr;gap:16px}
@media (max-width:820px){.plans{grid-template-columns:1fr}}
figure{margin:14px 0}
figcaption{font-size:13px;color:var(--dim);margin-top:6px}
.legend{display:flex;flex-wrap:wrap;gap:14px;font-size:13px;color:var(--dim);margin:8px 0}
.legend i{display:inline-block;width:14px;height:14px;vertical-align:-2px;margin-right:5px;border:1px solid var(--line)}
</style>
</head>
<body>
<div class="wrap">
<header>
  <h1>7·8층 맵 설계</h1>
  <p>ProjectUnchanged · 2026-11-13 · 제안 · 아직 아무것도 만들지 않았다</p>
</header>

<p class="lede">7층과 8층을 <b>ㅁ자 골목이 맞물린 한 덩어리</b>로 만든다. 길은 전부 고리다. 막다른 길은 하나도 없고, 어느 모퉁이를 돌아도 아까 본 것 같은 네거리가 나온다. 걷다 보면 같은 고리를 돌고 있다. 누가 이렇게 지었는가에 대한 답은 하나다. <b>괴이가 건물을 베껴 짓기 시작했다.</b> 한 칸을 지어 보고, 그 칸을 옆에 또 지었다.</p>
<p class="note">2026-11-13 첫 초안에 받은 지적 셋을 반영한 판이다. 구조가 단순하다, 막다른 길은 왜 있나, ㅁ자를 많이 넣어 같은 곳을 돌게 하고 싶다.</p>

<nav>
  <a href="#why">왜 이 모양인가</a>
  <a href="#before">지금까지의 층</a>
  <a href="#plans">7층과 8층 평면</a>
  <a href="#section">단면</a>
  <a href="#walk">하루의 동선</a>
  <a href="#find">길을 찾는 법</a>
  <a href="#build">만드는 방법</a>
  <a href="#ask">정해 주실 것</a>
</nav>

<h2 id="why">왜 이 모양인가</h2>
<p>괴이는 층을 오를수록 글을 배운다. 3층은 긁고 찢었고, 4층은 골라 지웠고, 5층은 모양을 베꼈고, 6층은 무엇이든 베끼되 자리를 몰랐다. 다음은 <b>통째로 지어내는 것</b>이다. 7·8층의 괴이는 문서를 완성된 형태로 위조하고, 같은 솜씨로 복도와 계단과 문을 짓는다.</p>
<p>그래서 이 층의 건물은 그럴듯한데 어딘가 틀렸다. 문을 열면 벽이고, 계단이 천장에서 끝나고, 복도가 한 사람 폭으로 좁아진다. 구룡성채의 느낌(덧대고 또 덧댄 골목, 머리 위의 배관, 층을 건너뛰는 계단, 색색의 간판 불빛)을 가져오되, 그것을 지은 것이 사람이 아니라는 점이 다르다. <b>아무도 살지 않는 건물</b>이라는 전제는 그대로다. 빨래도 화분도 없다. 한 번도 문을 연 적 없는 가게의 간판과, 쌓아 놓고 쓰지 않은 자재만 있다.</p>
<div class="scroll"><table>
<tr><th>가져오는 것</th><th>이 게임에서의 모습</th></tr>
<tr><td class="k">좁은 골목</td><td>폭 1m 길이 전부다. 지금까지의 복도는 2m였다. 화물을 든 채 벽이 양 어깨에 닿는다.</td></tr>
<tr><td class="k">ㅁ자 고리</td><td>길이 집 한 채를 가운데 두고 네모로 돈다. 그런 고리가 층마다 스무 개 남짓 맞물려 있다. 고리의 크기와 생김새가 거의 같다.</td></tr>
<tr><td class="k">층이 섞임</td><td>네 귀퉁이에 똑같이 생긴 안쪽 계단이 하나씩 있다. 8층의 골목은 7층보다 반 칸 어긋나 있어서, 올라오면 아래와 닮았지만 다른 자리다.</td></tr>
<tr><td class="k">뚫린 가운데</td><td>건물 한가운데가 8층 바닥에서 뚫려 있어 7층 홀이 내려다보인다. 두 층에서 하나뿐인, 다른 곳과 다르게 생긴 자리다.</td></tr>
<tr><td class="k">간판 불빛</td><td>색이 다른 불빛이 층마다 셋뿐이다. 나머지 모퉁이는 전부 같은 등이다.</td></tr>
<tr><td class="k">머리 위</td><td>천장이 낮고(2.1m) 배관과 전선 다발이 지나간다. 물이 한 방울씩 떨어진다.</td></tr>
</table></div>

<h2 id="before">지금까지의 층</h2>
<figure>
""" + plan(None, "2~6층의 평면") + """
<figcaption>2~6층은 전부 이 모양이다. 2m 폭의 복도가 H자로 놓이고 문이 그 벽에 붙는다. 걸을 수 있는 바닥은 """ + str(cells_old) + """㎡쯤이다.</figcaption>
</figure>

<h2 id="plans">7층과 8층 평면</h2>
<div class="legend">
  <span><i style="background:var(--bg)"></i>걸을 수 있는 길</span>
  <span><i style="background:var(--chip)"></i>막힌 곳(벽, 들어갈 수 없는 집)</span>
  <span><i style="background:repeating-linear-gradient(0deg,var(--accent) 0 1px,transparent 1px 5px)"></i>안쪽 계단(7층↔8층)</span>
  <span><i style="background:repeating-linear-gradient(45deg,var(--warn) 0 1px,transparent 1px 5px)"></i>뚫린 곳(아래가 보임)</span>
  <span><i style="background:var(--accent);border-radius:50%"></i>배송할 문</span>
  <span><i style="background:#e0457b;border-radius:50%"></i>간판 불빛</span>
</div>
<div class="plans">
<figure>
""" + plan(F7, "7층 평면") + """
<figcaption><b>7층.</b> 고리 묶음이 둘이고 서로 닿지 않는다. 중앙 계단으로 들어오면 서쪽 묶음이다. 동쪽 묶음(706·707·709호)은 8층으로 올라가 동쪽 계단(NE, SE)으로 내려와야 닿는다. 가운데 홀에는 쓰지 않은 자재가 쌓여 있다. 걸을 수 있는 바닥은 """ + str(cells7) + """㎡쯤이다.</figcaption>
</figure>
<figure>
""" + plan(F8, "8층 평면") + """
<figcaption><b>8층.</b> 고리 묶음 하나가 층 전체를 덮는다. 동쪽 계단으로 들어온다. 가운데 한 칸은 바닥이 없고 다리 하나가 남북으로 건넌다. 중앙 계단 쪽 문은 문틀째 벽돌로 막혀 있다. 걸을 수 있는 바닥은 """ + str(cells8) + """㎡쯤이다.</figcaption>
</figure>
</div>
<p class="note">이 평면은 방향을 보여 주려는 초안이다. 칸 하나가 1m이고 게임의 층을 짓는 단위와 같아서, 정해지면 이 숫자를 그대로 게임에 넣는다. 문의 자리와 막다른 길은 수칙을 정할 때 다시 옮긴다.</p>

<h3>같은 곳을 돌게 만드는 장치</h3>
<ul>
  <li><b>막다른 길이 없다.</b> 모든 길이 고리로 닫힌다. 틀린 길로 들어서도 벽에 막혀 돌아서는 일이 없으니, 틀렸다는 것을 알아챌 계기가 없다. 한 바퀴 돌아 같은 자리에 와서야 안다.</li>
  <li><b>고리가 서로 닮았다.</b> 한 변이 5~6m인 네모가 되풀이된다. 네거리마다 길이 넷, 벽 색이 같고 등이 같다.</li>
  <li><b>몇 군데만 다르다.</b> 고리 둘을 터서 길쭉하게 만든 곳이 층마다 두세 곳 있다. 그 자리에서는 "여기서 꺾이겠지" 하는 박자가 한 번 어긋난다.</li>
  <li><b>네 귀퉁이의 계단이 똑같다.</b> NW, NE, SW, SE. 어느 계단으로 올라왔는지를 계단 생김새로는 알 수 없다.</li>
  <li><b>두 층이 반 칸 어긋난다.</b> 7층에서 세 번째 골목이던 자리가 8층에서는 집 한가운데다. 아래층에서 외운 길이 위층에서 통하지 않는다.</li>
  <li><b>7층은 둘로 나뉘어 있다.</b> 서쪽 묶음에서 아무리 돌아도 동쪽 세 집은 나오지 않는다. 8층을 거쳐야 한다는 것은 안내도에서 그 집들의 자리를 보고 짐작해야 한다.</li>
  <li><b>들어오는 계단이 층마다 다르다.</b> 중앙 계단은 7층까지만, 동쪽 계단은 8층으로만 통한다.</li>
</ul>
<p>길을 잃게 만드는 것은 구조이고, 길을 잃은 것으로 벌을 주지는 않는다. 도는 동안 다치지 않는다.</p>

<h3>더 얽히게 할 수 있는 것 (평면에는 아직 안 넣음)</h3>
<ul>
  <li><b>반 층 높이의 고리.</b> 고리 몇 개를 계단 세 단만큼 올리거나 내린다. 지도에서는 이어져 보이는데 걸어 보면 오르내림이 있다.</li>
  <li><b>고리 위를 건너는 다리.</b> 8층의 골목 하나가 7층 홀 위를 지나듯, 다락 높이의 길이 아래 골목 위를 지난다. 위에서는 아래가 보이는데 내려갈 길이 그 자리에 없다.</li>
  <li><b>똑같은 문패.</b> 고리마다 같은 자리에 같은 모양의 문을 둔다. 배송할 문은 그 가운데 하나다.</li>
</ul>

<h2 id="section">단면</h2>
<figure>
""" + section() + """
<figcaption>중앙 계단은 7층에서 끝나고 8층 문은 막혀 있다. 동쪽 계단은 8층으로 통하고 7층 문은 열면 벽이다. 두 층은 안쪽 계단(NW, SE, 그리고 평면의 NE)으로 이어진다. 가운데 뚫린 곳 위로 다리가 지나고, 7층 한쪽에는 반 층 높이의 다락이 있다.</figcaption>
</figure>

<h2 id="walk">하루의 동선 (예)</h2>
<p>7층에 화물 다섯 개가 있는 날을 걸어 보면 이렇다.</p>
<ol>
  <li>1층 → 중앙 계단으로 3층 → 동쪽 계단으로 5층 → 중앙 계단으로 7층. 계단을 두 번 갈아탄다.</li>
  <li>계단 앞에서 붉은 간판이 보이는 홀로 나온다. 서쪽 묶음의 703·701·702호를 찾아 고리를 돈다. 모퉁이가 다 같아서 한두 번은 같은 고리를 다시 돈다.</li>
  <li>704·705호까지 두고 나면 706호가 남는다. 안내도에는 동쪽 끝에 있는데, 서쪽 묶음의 길은 어느 것도 그쪽으로 이어지지 않는다.</li>
  <li>귀퉁이 계단(NW나 SW)으로 8층에 올라간다. 8층은 한 덩어리라 동쪽까지 걸어갈 수 있다. 다만 골목이 아래층과 어긋나 있다.</li>
  <li>동쪽 귀퉁이 계단(NE)으로 내려오면 7층 동쪽 묶음이다. 706호.</li>
  <li>돌아갈 때는 다시 8층으로 올라가 동쪽 계단으로 내려가는 편이 빠르다. 온 길을 되짚으려면 똑같은 계단 넷 가운데 올라온 것을 기억해야 한다.</li>
</ol>

<h2 id="find">길을 찾는 법</h2>
<div class="scroll"><table>
<tr><th>수단</th><th>내용</th></tr>
<tr><td class="k">대피 안내도</td><td>벽에 붙은 안내도는 <b>원래 평면</b>(H자)을 보여 준다. 문의 자리는 맞지만 길은 틀리다. "706호는 동쪽 복도 북쪽"까지는 알려 주고, 어떻게 가는지는 알려 주지 않는다.</td></tr>
<tr><td class="k">간판 불빛</td><td>색이 다른 불빛이 길목마다 하나씩 있다. 수첩에 "붉은 간판에서 왼쪽"처럼 적어 둘 수 있다.</td></tr>
<tr><td class="k">가운데</td><td>홀과 뚫린 곳은 두 층에서 하나뿐인 다르게 생긴 자리다. 붉은 불빛이 골목 끝으로 새어 나온다. 길을 잃으면 그 빛 쪽으로 간다.</td></tr>
<tr><td class="k">수첩</td><td>"푸른 간판에서 오른쪽으로 두 번"처럼 적어 둔다. 같은 고리를 돌았다는 것을 알아채는 것도 적어 둔 것을 다시 볼 때다.</td></tr>
<tr><td class="k">앞 조의 표시</td><td>벽에 분필로 그은 화살표와 호수. 맞는 것도 있고, 누가 그었는지 모를 것도 있다. 수칙을 정할 때 다룬다.</td></tr>
<tr><td class="k">힌트</td><td>수첩에 "힌트"라고 적으면 다음에 갈 방향을 알려 준다(이미 넣기로 한 기능). 도는 것이 지겨워진 사람을 위한 장치다.</td></tr>
</table></div>
<p>길을 잃는 것 자체로는 다치지 않는다. 좁은 길에 서 있거나 지나가는 것으로 피해를 주는 수칙은 넣지 않는다는 원칙을 그대로 지킨다.</p>

<h2 id="build">만드는 방법</h2>
<div class="scroll"><table>
<tr><th>일</th><th>지금 상태</th><th>필요한 것</th></tr>
<tr><td class="k">층마다 다른 평면</td><td>모든 층이 같은 평면 하나를 쓴다</td><td>평면을 층별로 받도록 바꾼다. 벽·바닥·천장은 지금처럼 칸에서 자동으로 선다. 제가 할 수 있다</td></tr>
<tr><td class="k">안쪽 계단</td><td>계단실 두 곳만 계단을 짓는다</td><td>같은 계단을 평면의 아무 자리에나 놓을 수 있게 한다. 폭 2m, 길이 5m</td></tr>
<tr><td class="k">뚫린 바닥과 다리</td><td>바닥은 칸마다 깔린다</td><td>칸을 비우면 뚫린다. 난간은 오늘 만든 기둥·가로대를 쓴다</td></tr>
<tr><td class="k">다락(반 층)</td><td>5·6층에서 바닥을 낮춘 적이 있다</td><td>같은 방식으로 일부 칸의 높이를 올린다</td></tr>
<tr><td class="k">간판 불빛</td><td>1층에 네온 간판이 있다</td><td>색만 바꿔 놓는다. 간판 그림은 아스트라</td></tr>
<tr><td class="k">배관, 전선, 쌓인 자재</td><td>없음</td><td>상자와 원기둥으로 임시로 세우고, 모델은 아스트라</td></tr>
<tr><td class="k">태블릿 지도, 봇</td><td>H자 평면 기준</td><td>지도는 "붙어 있는 안내도"대로 원래 평면을 보여 주면 된다. 봇의 길은 새로 적어야 한다</td></tr>
</table></div>
<p>임시 도형만으로 걸어 볼 수 있는 판을 먼저 만들고, 걸어 보면서 평면을 고친 뒤에 수칙과 기록을 얹는 순서를 권한다.</p>

<h2 id="ask">정해 주실 것</h2>
<ol>
  <li><b>고리의 수와 크기.</b> 이 판은 한 변 5~6m짜리가 층마다 스무 개 남짓이다. 더 잘게(3~4m) 쪼개면 더 헷갈리고 더 답답하다.</li>
  <li><b>얼마나 닮게 할지.</b> 전부 같게 하면 가장 헤매고, 고리마다 벽 색이나 바닥이 조금씩 다르면 눈썰미로 풀 수 있다. 이 판은 "거의 같고 세 곳만 불빛이 다르다"이다.</li>
  <li><b>7층을 둘로 나누는 것.</b> 동쪽 세 집을 8층을 거쳐야 닿게 한 것이 과한지.</li>
  <li><b>안내도.</b> 원래 평면만 보여 주는 지금 안과, 앞 조가 손으로 그린 고리 지도를 따로 찾게 하는 안이 있다.</li>
  <li><b>가운데를 뚫을지.</b> 뚫으면 돌아갈 기준점이 생긴다. 안 뚫으면 기준점 없이 돈다.</li>
  <li><b>날 수와 층 수.</b> 7·8층에 이틀씩이면 14일. 관리실 대장과 엘리베이터 버튼은 10층까지 있고 예전 결정은 "건물은 8층"이었다.</li>
</ol>
<p class="note">수칙, 위조 문서, 수첩을 읽고 쓰는 가짜 메모는 이 문서에서 다루지 않았다. 맵이 정해지면 따로 설계서를 쓴다.</p>

</div>
</body>
</html>
"""
    with io.open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(html)
    print("wrote", len(html), "old", cells_old, "f7", cells7, "f8", cells8)


main()
