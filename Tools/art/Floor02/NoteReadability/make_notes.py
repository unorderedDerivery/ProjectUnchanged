"""Print the current evidence verbatim; exact text stays in the source manifest."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json, html

O=Path(__file__).resolve().parent
PROJECT=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged')
SOURCE=PROJECT/'Tools/content_seed/DT_UnchangedEvidence.json'
rows=json.loads(SOURCE.read_text(encoding='utf-8-sig'))
(O/'textures').mkdir(exist_ok=True)
manifest=[]
W,H=1024,1304
for number in (1,2,3):
    row=next(r for r in rows if r['Name']==f'EV-2-N{number}')
    raw=row['RawText']; lines=raw.splitlines()
    image=Image.new('RGB',(W,H),(226,222,205)); draw=ImageDraw.Draw(image)
    # Small edge shading, with a clear, unweathered reading area.
    for i in range(15):
        c=205+i
        draw.rectangle((i,i,W-1-i,H-1-i),outline=(c,c-3,c-15))
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}">',f'<rect width="{W}" height="{H}" fill="#e2decd"/>']
    text_runs=[]
    def text(x,y,t,size,bold=False):
        font=ImageFont.truetype('C:/Windows/Fonts/malgun'+('bd' if bold else '')+'.ttf',size)
        draw.text((x,y),t,font=font,fill=(31,35,30),anchor='lt',stroke_width=1,stroke_fill=(31,35,30))
        svg.append(f'<text x="{x}" y="{y}" dominant-baseline="text-before-edge" font-family="Malgun Gothic" font-size="{size}" font-weight="{700 if bold else 400}" fill="#1f231e" stroke="#1f231e" stroke-width="1" paint-order="stroke fill">{html.escape(t)}</text>')
        text_runs.append(t)
    def wrapped(t,size):
        font=ImageFont.truetype('C:/Windows/Fonts/malgun.ttf',size)
        out=[];line=''
        for word in t.split(' '):
            candidate=(line+' '+word).strip()
            if draw.textlength(candidate,font=font)>864 and line:
                out.append(line);line=word
            else:line=candidate
        if line:out.append(line)
        return out
    header=lines[0].split(' · ',1)
    text(80,85,header[0],60,True)
    if len(header)>1:text(80,170,header[1],34)
    draw.line((80,235,944,235),fill=(70,74,63),width=3)
    svg.append('<path d="M80 235H944" stroke="#464a3f" stroke-width="3"/>')
    text(80,278,lines[1],43,True)
    size=44
    while sum(len(wrapped(t,size))*(size+22)+30 for t in lines[2:])+380>H-80:size-=1
    y=380
    for t in lines[2:]:
        for line in wrapped(t,size):text(80,y,line,size);y+=size+22
        y+=30
    assert y<=H-80,(row['Name'],y)
    name=f'T_F2_Note_N{number}'
    image.save(O/'textures'/f'{name}.png')
    (O/f'{name}.svg').write_text('\n'.join(svg+['</svg>']),encoding='utf-8')
    manifest.append({'id':row['Name'],'RawText':raw,'texture':name,'body_font_px':size,'last_line_bottom':y})
(O/'note_sources.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps([{'id':r['id'],'font':r['body_font_px']} for r in manifest]))
