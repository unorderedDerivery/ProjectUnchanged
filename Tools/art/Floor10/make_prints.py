from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json

ROOT=Path(__file__).resolve().parent
PROJECT=Path(r'C:\Users\c9606\Desktop\unreal\ProjectUnchanged')
OUT=ROOT/'textures'; OUT.mkdir(parents=True,exist_ok=True)
rows={r['Name']:r for r in json.loads((PROJECT/'Tools/content_seed/DT_UnchangedEvidence.json').read_text(encoding='utf-8-sig'))}
ids=['01','01X','02','03','N0','N1','N2','N3','L1','L3','K1','M1','R1']
manifest=[]
font_regular='C:/Windows/Fonts/malgun.ttf'
font_bold='C:/Windows/Fonts/malgunbd.ttf'

def wrap_preserve(draw,text,font,width):
    result=[]
    for paragraph in text.split('\n'):
        remaining=paragraph
        while remaining and draw.textlength(remaining,font=font)>width:
            n=1
            while n<len(remaining) and draw.textlength(remaining[:n+1],font=font)<=width: n+=1
            space=remaining.rfind(' ',0,n+1)
            split=space+1 if space>0 else n
            result.append(remaining[:split]); remaining=remaining[split:]
        result.append(remaining)
    return result

for suffix in ids:
    evidence='EV-10-'+suffix
    raw=rows[evidence]['RawText']
    is_notice=suffix in ('01','01X','02','03')
    bg=(230,228,214) if is_notice else (207,201,181)
    img=Image.new('RGB',(1200,1680),bg); d=ImageDraw.Draw(img)
    d.rectangle((20,20,1179,1659),outline=(174,171,156),width=3)
    # Both variants must retain the same typography and line positions; only
    # the extra eleventh line is allowed to appear on the second reading.
    sizes=[41] if suffix in ('01','01X') else range(51,18,-1)
    for size in sizes:
        f=ImageFont.truetype(font_regular,size)
        lines=wrap_preserve(d,raw,f,1000)
        lineheight=int(size*1.48)
        if len(lines)*lineheight<=1450: break
    else: raise ValueError('text too long: '+evidence)
    # Keep original characters, spaces, blank lines and source order unchanged.
    y=100
    for i,line in enumerate(lines):
        d.text((100,y),line,font=f,fill=(35,36,32),anchor='lt')
        y+=lineheight
    assert y<=1550
    img.save(OUT/('T_F10_Print_'+suffix+'.png'))
    manifest.append({'id':evidence,'font_px':size,'raw_text':raw,'lines':lines})
(ROOT/'prints.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('Created',len(manifest),'prints.')
