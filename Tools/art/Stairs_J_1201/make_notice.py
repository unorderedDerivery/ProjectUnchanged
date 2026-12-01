from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
row=next(r for r in json.loads((ROOT/'Tools/content_seed/DT_UnchangedEvidence.json').read_text(encoding='utf-8-sig')) if r['Name']=='EV-L-07')
body,signature=row['RawText'].split('\n\n')
assert body.startswith('※') and signature=='― 관리실'
im=Image.new('RGB',(1400,944),(235,232,219));d=ImageDraw.Draw(im)
d.rectangle((22,22,1377,921),outline=(132,130,116),width=3)
d.rectangle((33,33,1366,910),outline=(197,194,180),width=2)
font=ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf',68)
words=body.split(' ');lines=[];line=''
for word in words:
 candidate=(line+' '+word).strip()
 if line and d.textlength(candidate,font=font)>1150:
  lines.append(line);line=word
 else:line=candidate
if line:lines.append(line)
height=len(lines)*115;y=(720-height)//2
for line in lines:
 d.text((700,y),line,font=font,fill=(42,43,37),anchor='mt');y+=115
sig=ImageFont.truetype('C:/Windows/Fonts/malgun.ttf',50)
d.text((1220,770),signature,font=sig,fill=(52,52,45),anchor='rt')
im.save(HERE/'T_Stair_Notice5.png')
(HERE/'notice_source.json').write_text(json.dumps({'id':row['Name'],'raw_text':row['RawText'],'lines':lines},ensure_ascii=False,indent=2),encoding='utf-8')
print('EV-L-07 verbatim:',repr(row['RawText']))
