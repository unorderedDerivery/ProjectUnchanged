"""Tileable, dry 10F construction surfaces; output is sRGB base color."""
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
from pathlib import Path

OUT=Path(__file__).resolve().parent/'surfaces'; OUT.mkdir(exist_ok=True)
N=1024
def smooth_periodic(seed, scale):
    rng=np.random.default_rng(seed)
    noise=rng.standard_normal((N,N)).astype(np.float32)
    fx=np.fft.fftfreq(N)[None,:]; fy=np.fft.fftfreq(N)[:,None]
    f=np.exp(-(fx*fx+fy*fy)*(scale*scale))
    a=np.fft.ifft2(np.fft.fft2(noise)*f).real
    return (a/(a.std()+1e-6)).astype(np.float32)

def concrete(name,base,seed,form=False):
    fine=smooth_periodic(seed,3); med=smooth_periodic(seed+1,15); broad=smooth_periodic(seed+2,65)
    v=base+fine*1.5+med*2.2+broad*2.0
    if form:
        # Faint horizontal board joins / form-tie circles, continuous at the tile edges.
        yy=np.arange(N)[:,None]; xx=np.arange(N)[None,:]
        dist=np.minimum(yy%256,256-yy%256)
        v-=np.maximum(0,1-dist/2.7)*4.5
        for cy in (128,384,640,896):
            for cx in (128,640):
                rr=np.sqrt((xx-cx)**2+(yy-cy)**2)
                v-=np.clip(1-np.abs(rr-5)/2,0,1)*5
    a=np.clip(v,0,255).astype('uint8')
    Image.merge('RGB',(Image.fromarray(a),Image.fromarray(np.clip(a.astype(int)*.99,0,255).astype('uint8')),Image.fromarray(np.clip(a.astype(int)*.97,0,255).astype('uint8')))).save(OUT/name)

concrete('T_F10_ConcreteWall.png',87,31,True)
concrete('T_F10_ConcreteFloor.png',83,52,False)
concrete('T_F10_ConcreteSlab.png',77,73,True)

# Clean pale tiles beneath a restrained translucent protective sheet. The
# seams tile at 2 m and no footmarks, damp marks or lettering are introduced.
fine=smooth_periodic(100,3); med=smooth_periodic(101,15); broad=smooth_periodic(102,70)
v=177+fine*.65+med*1.2+broad*1.3
coord=np.arange(N); grid=np.minimum(coord%307,307-coord%307)
# Use the same periodic seam every half texture: a 1 m tile on a 2 m repeat.
grid=np.minimum(coord%512,512-coord%512)
v-=np.maximum(0,1-grid[None,:]/2)*6+np.maximum(0,1-grid[:,None]/2)*6
a=np.uint8(np.clip(v,0,255)); img=Image.merge('RGB',(Image.fromarray(a),Image.fromarray(a),Image.fromarray(np.uint8(np.clip(a.astype(int)-2,0,255)))))
# Hairline folds and an understated tape edge; avoid thick yellow hazard stripes.
d=ImageDraw.Draw(img,'RGBA')
for x,phase in [(115,0),(390,25),(755,45)]:
    pts=[(x+int(9*np.sin(y/100+phase)),y) for y in range(0,N,16)]
    d.line(pts,fill=(235,233,223,25),width=2)
d.rectangle((0,0,6,N),fill=(195,190,170,20))
img.save(OUT/'T_F10_FloorSheet.png')
print('Generated floor10 tileable source textures.')
