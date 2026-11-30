from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json

PROJECT = Path(__file__).resolve().parents[3] if Path(__file__).resolve().parent.name == 'Floor09' else Path(r'C:\Users\c9606\Desktop\unreal\ProjectUnchanged')
OUT = Path(__file__).resolve().parent / 'textures'
OUT.mkdir(parents=True, exist_ok=True)
rows = {r['Name']: r for r in json.loads((PROJECT / 'Tools/content_seed/DT_UnchangedEvidence.json').read_text(encoding='utf-8-sig'))}
regular = 'C:/Windows/Fonts/malgun.ttf'
bold = 'C:/Windows/Fonts/malgunbd.ttf'

def wrap(draw, text, font, width):
    lines = []
    for paragraph in text.split('\n'):
        line = ''
        for word in paragraph.split(' '):
            candidate = (line + ' ' + word).strip()
            if line and draw.textlength(candidate, font=font) > width:
                lines.append(line)
                line = word
            else:
                line = candidate
        lines.append(line)
    return lines

def print_note(evidence, suffix):
    im = Image.new('RGB', (1024, 1304), (201, 196, 176))
    d = ImageDraw.Draw(im)
    for i in range(20):
        d.rectangle((i, i, 1023-i, 1303-i), outline=(158+i*2,154+i*2,138+i*2))
    for size in range(50, 17, -1):
        f = ImageFont.truetype(regular, size)
        lines = wrap(d, rows[evidence]['RawText'], f, 824)
        if len(lines)*(size+18) <= 1104: break
    y = 100
    for line in lines:
        d.text((100,y), line, font=f, fill=(34,36,31), anchor='lt', stroke_width=1)
        y += size + 18
    assert y <= 1204
    im.save(OUT / f'T_F9_Note_{suffix}.png')
    return {'id':evidence, 'font_px':size, 'raw_text':rows[evidence]['RawText']}

im = Image.new('RGB',(1024,1450),(231,228,215))
d = ImageDraw.Draw(im); ink=(35,38,32)
d.text((90,95),'9층 배송 수칙',font=ImageFont.truetype(bold,62),fill=ink,anchor='lt',stroke_width=1)
d.line((90,205,934,205),fill=(86,89,77),width=3)
raw=rows['EV-9-01']['RawText']
for size in range(43,25,-1):
    f=ImageFont.truetype(regular,size)
    lines=wrap(d,raw,f,844)
    if len(lines)*(size+20) <= 1050: break
y=275
for line in lines:
    d.text((90,y),line,font=f,fill=ink,anchor='lt',stroke_width=1)
    y += size+20
assert y <= 1360
im.save(OUT/'T_F9_PostingRules.png')

# Preserve the approved 2F plan, including the centered stairs and callout;
# only replace the floor and room labels, matching the existing 3F/4F method.
im=Image.open(PROJECT/'Tools/art/Floor02/ApprovedDetails/T_F2_DirectoryApproved.png').convert('RGB')
d=ImageDraw.Draw(im); bg=im.getpixel((675,110)); green=(0,69,43)
def replace(box,text,pos,size):
    d.rectangle(box,fill=bg)
    d.text(pos,text,font=ImageFont.truetype(bold,size),fill=green,anchor='lt')
replace((185,53,283,129),'9F',(190,53),74)
replace((344,55,612,132),'9층 안내도',(347,57),57)
for x,y,n in [(265,172,901),(445,225,902),(210,538,903),(445,850,904),(265,906,905),(900,172,906),(718,225,907),(718,850,908),(900,906,909)]:
    replace((x-3,y-3,x+55,y+32),str(n),(x,y),27)
im.save(OUT/'T_F9_Directory.png')
manifest=[{'id':'EV-9-01','font_px':size,'raw_text':raw}]
for i in range(1,4): manifest.append(print_note(f'EV-9-N{i}',f'N{i}'))
(OUT.parent/'prints.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('Prepared',len(manifest),'verbatim prints and the 9F directory.')
