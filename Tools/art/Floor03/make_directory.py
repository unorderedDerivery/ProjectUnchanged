"""Uniform-scale, actual floor footprint and door positions for sign art approval."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json, math

root=Path(__file__).resolve().parent
data=json.loads((root/'layout_data.json').read_text(encoding='utf-8'))
im=Image.new('RGB',(1600,1280),'#f0eee2');d=ImageDraw.Draw(im)
INK='#263f33';FILL='#dce1d6';GREEN='#0d7146';RED='#ad4433'
def text(p,t,size=27,color=INK,bold=False,anchor='mm'):
    f=ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf' if bold else 'C:/Windows/Fonts/malgun.ttf',size)
    d.text(p,t,font=f,fill=color,anchor=anchor)
def xy(x,y):return (308+x*24,245+(16-y)*24)
def line(a,b,color=INK,width=3): d.line((*xy(*a),*xy(*b)),fill=color,width=width)
def box(q,fill,outline=None,width=2):
    x0,y0,x1,y1=q;d.rectangle((*xy(x0,y1),*xy(x1,y0)),fill=fill,outline=outline,width=width)
text((95,80),'3F',59,bold=True,anchor='lm');text((245,80),'3층 안내도',43,bold=True,anchor='lm')
d.line((95,143,1505,143),fill=GREEN,width=8)
rects=data['floor_plan_cells']+data['stairs']
cells={(x,y) for a,b,c,e in rects for x in range(a,c) for y in range(b,e)}
for x,y in cells:box((x,y,x+1,y+1),FILL)
for x,y in cells:
    if (x-1,y) not in cells:line((x,y),(x,y+1))
    if (x+1,y) not in cells:line((x+1,y),(x+1,y+1))
    if (x,y-1) not in cells:line((x,y),(x+1,y))
    if (x,y+1) not in cells:line((x,y+1),(x+1,y+1))
# Real inner boundary at each stair entrance and the actual centered 1.1 m opening.
line((14,4),(16.45,4));line((17.55,4),(20,4))
line((32,-3),(32,-.55));line((32,.55),(32,3))
# Stair geometry follows BuildStairLevel: two 1.35 m flights and a .2 m spine.
for east in (False,True):
    mid=0 if east else 17; start=35.4 if east else 7.4
    def point(u,v):return (v,u) if east else (u,v)
    for side in (-1,1):
        lo=mid+.1 if side>0 else mid-1.45
        hi=mid+1.45 if side>0 else mid-.1
        for i in range(11):line(point(lo,start+i*.28),point(hi,start+i*.28),GREEN,2)
        line(point(lo,start),point(lo,start+2.8),GREEN,2)
        line(point(hi,start),point(hi,start+2.8),GREEN,2)
    p=xy(36.5,-2.2) if east else xy(17,11.7)
    text(p,'계단',24,GREEN,True)
# Elevator cabin partitions and doors, including the hall beneath the crossbar.
for cx in (14,18):
    box((cx-1,-7,cx+1,-5),'#f5f1e5',INK)
    line((cx-1,-5),(cx-.55,-5));line((cx+.55,-5),(cx+1,-5))
    line((cx-.55,-5),(cx+.55,-5),'#779987',4)
text(xy(16,-8.4),'엘리베이터',23,GREEN,True)
# Room-door symbols mark only actual entrances; unbuilt apartment interiors are not invented.
doors=[(1,1,15.98,-90),(2,7.98,15,180),(3,.02,0,0),(4,7.98,-15,180),(5,1,-15.98,90),
       (6,31,15.98,-90),(7,24.02,15,0),(8,24.02,-15,0),(9,31,-15.98,90)]
for room,x,y,yaw in doors:
    if yaw in (90,-90):line((x-.5,y),(x+.5,y),FILL,6);line((x-.5,y),(x+.5,y),GREEN,3)
    else:line((x,y-.5),(x,y+.5),FILL,6);line((x,y-.5),(x,y+.5),GREEN,3)
for x,y,t in data['rooms']:text(xy(x,y),'3'+t[1:],28,bold=True)
px,py=xy(13,.98);d.ellipse((px-7,py-7,px+7,py+7),fill=RED)
d.line((px,py-9,px-35,py-39),fill=RED,width=2)
text((px-40,py-60),'현재 위치',23,RED,True)
d.line((95,1130,1505,1130),fill='#8fa095',width=2)
text((100,1190),'● 현재 위치       ━ 출입문       계단 / 엘리베이터',25,anchor='lm')
text((1500,1190),'3F',30,GREEN,True,anchor='rm')
im.save(root/'textures'/'T_F3_Directory.png')
print('Uniform scale = 24 pixels/metre on both axes; actual stair/hall centre offset = 1 metre.')
