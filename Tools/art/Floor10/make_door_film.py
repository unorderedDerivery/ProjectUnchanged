from PIL import Image
import numpy as np
from pathlib import Path
N=1024
y,x=np.indices((N,N),dtype=np.float32)
rng=np.random.default_rng(1021)
# Restrained, near-neutral protective film with fine vertical wrinkles.
wave=np.sin(x*.065+np.sin(y*.007)*2.0)*.7+np.sin(x*.019+y*.008)*1.3
glint=np.exp(-((x-(N*.64+9*np.sin(y*.009)))/5)**2)*5
noise=rng.normal(0,.55,(N,N))
v=wave+glint+noise
rgb=np.stack((131+v,145+v,151+v),axis=-1)
out=Path(__file__).resolve().parent/'surfaces';out.mkdir(exist_ok=True)
Image.fromarray(np.uint8(np.clip(rgb,0,255)),'RGB').save(out/'T_F10_DoorFilm.png')
