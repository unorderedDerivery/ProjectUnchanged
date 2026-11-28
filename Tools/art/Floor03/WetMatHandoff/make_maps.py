from pathlib import Path
from PIL import Image, ImageFilter
import numpy as np, shutil
O=Path(__file__).resolve().parent
source=O/'source_coir_imagegen.png'
n=1024
im=Image.open(source).convert('RGB').resize((n,n),Image.Resampling.LANCZOS)
rgb=np.asarray(im,dtype=np.float32)/255
lum=rgb@np.array([.2126,.7152,.0722],np.float32)
# The wet sample remains fibrous and matte. The same underlying fiber pattern
# keeps the dry/wet comparison about the material, not the object design.
dry=np.clip(rgb*np.array([1.22,1.20,1.15],np.float32)+.035,0,1)
rng=np.random.default_rng(301)
low=Image.fromarray(np.uint8(rng.uniform(35,230,(12,12)))).resize((n,n),Image.Resampling.BICUBIC).filter(ImageFilter.GaussianBlur(36))
patch=np.asarray(low,dtype=np.float32)/255
# Unevenly soaked areas retain the exact same fiber pattern and hue as the dry mat.
wet=np.clip(dry*(.47+.28*patch[:,:,None]),0,1)
# Keep the original dark rubber binding on both states.  Only the dry fabric
# is brightened to a recognisable beige; the wet fibres retain their tone.
dry=np.clip(dry*np.array([1.10,1.05,.90],np.float32)+np.array([.20,.29,.29],np.float32),0,1)
yy,xx=np.mgrid[0:n,0:n]; u=xx/(n-1); v=yy/(n-1)
# Approximately 2 cm binding on the existing 70 x 100 cm mat.
distance=np.minimum(np.minimum(u,1-u)*.7,np.minimum(v,1-v))
fabric=np.clip((distance-.018)/.004,0,1)[:,:,None]
binding=np.array([.045,.046,.042],np.float32)
dry=dry*fabric+binding*(1-fabric)
wet=wet*fabric+binding*(1-fabric)
for name,arr in [('Wet',wet),('Dry',dry)]:
 Image.fromarray(np.uint8(arr*255+.5)).save(O/f'T_DoorMat_{name}_BaseColor.png')
 rough=np.clip((.77 if name=='Wet' else .94)+.08*(lum-lum.mean()),0,1)
 orm=np.empty((n,n,3),np.uint8);orm[:,:,0]=255;orm[:,:,1]=np.uint8(rough*255+.5);orm[:,:,2]=0
 Image.fromarray(orm).save(O/f'T_DoorMat_{name}_ORM.png')
# DirectX normal map: preserve modest fine-fiber relief; green is inverted.
sm=np.asarray(im.convert('L').filter(ImageFilter.GaussianBlur(.7)),dtype=np.float32)/255
dy,dx=np.gradient(sm);nx=-dx*1.6;ny=dy*1.6;nz=np.ones_like(nx);length=np.sqrt(nx*nx+ny*ny+nz*nz)
normal=np.stack([nx/length,ny/length,nz/length],-1)*.5+.5
Image.fromarray(np.uint8(np.clip(normal,0,1)*255+.5)).save(O/'T_DoorMat_Normal_DirectX.png')
# Transparent overlay: a thin asymmetric damp rim, not a puddle. Its central
# transparent region is 70x100 cm on a plane spanning 100x130 cm.
y,x=np.mgrid[0:n,0:n];x=(x/(n-1)-.5)*100;y=(y/(n-1)-.5)*130
outside=np.maximum(np.abs(x)-35,np.abs(y)-50)
undulation=(np.sin(x*.19+y*.12)+np.sin(y*.27-x*.08))*.9
falloff=np.clip(1-(outside-undulation)/10,0,1)
inner=np.clip((outside+1.0)/1.5,0,1)
grain=np.asarray(im.convert('L').filter(ImageFilter.GaussianBlur(8)),np.float32)/255
alpha=np.clip(falloff*inner*(.23+.22*grain),0,.36)
halo=np.empty((n,n,4),np.uint8);halo[:,:,:3]=[43,39,33];halo[:,:,3]=np.uint8(alpha*255)
Image.fromarray(halo).save(O/'T_DoorMat_WetEdge_RGBA.png')
print('Created color, ORM, DirectX normal and transparent wet edge textures.')

