"""Editable print layouts, rasterized from exact source text; no screenshot editing."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import json,html,textwrap
O=Path(__file__).resolve().parent;(O/'textures').mkdir(exist_ok=True)
S=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/content_seed/DT_UnchangedEvidence.json')
if S.exists():
 rows=json.loads(S.read_text(encoding='utf-8-sig'));rule=next(r for r in rows if r['Name']=='EV-2-01')['RawText']
 (O/'rule_source.json').write_text(json.dumps({'evidence':'EV-2-01','RawText':rule},ensure_ascii=False,indent=2),encoding='utf-8')
else:rule=json.loads((O/'rule_source.json').read_text(encoding='utf-8'))['RawText']
W,H=1024,1450;BG=(231,228,215);INK=(35,38,32)
class Page:
 def __init__(self,title):
  self.im=Image.new('RGB',(W,H),BG);self.d=ImageDraw.Draw(self.im);self.svg=['<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1450" viewBox="0 0 1024 1450">','<rect width="1024" height="1450" fill="#e7e4d7"/>']
  self.text(90,95,title,62,True);self.line(90,205,934,205,3)
 def text(self,x,y,s,size=36,bold=False):
  f=ImageFont.truetype('C:/Windows/Fonts/malgun'+('bd' if bold else '')+'.ttf',size)
  self.d.text((x,y),s,font=f,fill=INK,anchor='lt',stroke_width=1,stroke_fill=INK)
  self.svg.append(f'<text x="{x}" y="{y}" dominant-baseline="text-before-edge" font-family="Malgun Gothic" font-size="{size}" font-weight="{700 if bold else 400}" fill="#232620" stroke="#232620" stroke-width="1" paint-order="stroke fill">{html.escape(s)}</text>')
 def line(self,x,y,x2,y2,width=4):
  self.d.line((x,y,x2,y2),fill=(86,89,77),width=width);self.svg.append(f'<path d="M{x},{y} L{x2},{y2}" stroke="#56594d" stroke-width="{width}"/>')
 def para(self,s,y,size=39,x=90,width=844):
  f=ImageFont.truetype('C:/Windows/Fonts/malgun.ttf',size);line=''
  for word in s.split():
   candidate=(line+' '+word).strip()
   if self.d.textlength(candidate,font=f)>width and line:self.text(x,y,line,size);y+=size*1.55;line=word
   else:line=candidate
  if line:self.text(x,y,line,size);y+=size*1.55
  return y
 def table(self,rows,y):
  xs=[90,490,735,934];rh=100
  for i,row in enumerate(rows):
   self.line(xs[0],y+i*rh,xs[-1],y+i*rh)
   for j,s in enumerate(row):self.text(xs[j]+18,y+i*rh+32,s,34,i==0)
  self.line(xs[0],y+len(rows)*rh,xs[-1],y+len(rows)*rh)
  for x in xs:self.line(x,y,x,y+len(rows)*rh)
 def save(self,name):
  self.im.save(O/'textures'/('T_F2_'+name+'.png'));(O/('T_F2_'+name+'.svg')).write_text('\n'.join(self.svg+['</svg>']),encoding='utf-8')
p=Page('2층 배송 수칙');y=286
for line in rule.splitlines():
 if line[:2] in ['1.','2.','3.']:y=p.para(line,y,48)+56
p.line(90,1180,934,1180,2);p.text(90,1230,'수칙은 변경되지 않았습니다.',39);p.save('PostingRules')
p=Page('시설 점검 안내');y=p.para('공용 시설의 정기 점검을 실시합니다.',285,37);p.para('시설 이용에 참고하여 주시기 바랍니다.',y+22,37)
p.table([['점검 항목','구분','확인'],['승강기','정기','완료'],['소방 설비','정기','완료'],['급수 설비','정기','완료'],['전기 설비','정기','완료']],580)
p.line(90,1240,934,1240);p.text(90,1300,'관리실',35);p.save('PostingService')
p=Page('관리 안내');y=p.para('공용 공간의 원활한 관리를 위해 아래와 같이 안내합니다.',285,37)
p.table([['관리 항목','주기','비고'],['공용부 청소','정기','점검'],['소모품 교체','수시','점검'],['공용 조명','정기','점검'],['시설물 정비','수시','점검']],580)
p.line(90,1240,934,1240);p.text(90,1300,'관리실',35);p.save('PostingManagement')
print('Printed exact floor 2 rules and two subordinate maintenance notices; SVG sources retained.')
