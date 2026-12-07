from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import json
O=Path(r'C:\Users\c9606\Desktop\unreal\ProjectUnchanged\Tools\art\Floor04'); tex=O/'textures';tex.mkdir(exist_ok=True)
rows=json.loads((O.parents[1]/'content_seed/DT_UnchangedEvidence.json').read_text(encoding='utf-8-sig'));items=[]
for row in rows:
 if not row['Name'].startswith('EV-4-') or row['Medium'] not in ('HandNote','TornPage','PostedNotice'):continue
 suffix=row['Name'][5:];W,H=1024,1304
 im=Image.new('RGB',(W,H),(201,196,176));d=ImageDraw.Draw(im)
 for i in range(20):d.rectangle((i,i,W-i-1,H-i-1),outline=(158+i*2,154+i*2,138+i*2))
 def wrap(s,font):
  result=[];line=''
  for ch in s:
   if d.textlength(line+ch,font=font)>824 and line:result.append(line);line=''
   line+=ch
  result.append(line);return result
 size=50
 while True:
  f=ImageFont.truetype('C:/Windows/Fonts/malgun.ttf',size);lines=[wrap(s,f) if s else [''] for s in row['RawText'].splitlines()]
  if sum(len(l)*(size+18)+20 for l in lines)<H-210 or size<=18:break
  size-=1
 y=100
 for para in lines:
  for line in para:d.text((100,y),line,font=f,fill=(34,36,31),anchor='lt',stroke_width=1);y+=size+18
  y+=20
 name='T_F4_Note_'+suffix;im.save(tex/(name+'.png'));items.append({'id':row['Name'],'suffix':suffix,'texture':name,'material':'M_F4_Note_'+suffix,'name':'SM_F4_Note_'+suffix,'medium':row['Medium'],'font_px':size})
(O/'prints.json').write_text(json.dumps(items,ensure_ascii=False,indent=2),encoding='utf-8')
# Keep the user-approved rotated plan; 410 is intentionally absent.
im=Image.open(O/'reference/T_F4_DirectoryRotated.png').convert('RGB')
im.save(tex/'T_F4_Directory.png');print('notes',len(items),'map',im.size)
