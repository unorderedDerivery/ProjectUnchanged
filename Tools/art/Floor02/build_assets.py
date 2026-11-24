"""Floor 2 approved B: Korean pressed-steel doors and measured corridor trims.
Centimetre design coordinates, FBX exported in metres with +X front. No paid generation.
"""
import bpy, math, json, random
from pathlib import Path
from mathutils import Vector
O=Path(__file__).resolve().parent
(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC'
M={};specs=[];assets={};manifest=[]
def mat(k,c,r,metal=0,grain=0):
 m=bpy.data.materials.new('M_F2_'+k);m.use_nodes=True;m.diffuse_color=(*c,1)
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Metallic'].default_value=metal
 if grain:
  n=m.node_tree.nodes.new('ShaderNodeTexNoise');n.inputs['Scale'].default_value=grain
  b=m.node_tree.nodes.new('ShaderNodeBump');b.inputs['Strength'].default_value=.12;b.inputs['Distance'].default_value=.00012
  m.node_tree.links.new(n.outputs['Fac'],b.inputs['Height']);m.node_tree.links.new(b.outputs[0],p.inputs['Normal'])
 M[k]=m;specs.append(dict(name=m.name,color=c,roughness=r,metallic=metal,texture_scale=grain))
mat('DoorPaint',(.255,.27,.245),.47,0,260)
mat('FramePaint',(.17,.185,.17),.49,0,260)
mat('Metal',(.44,.46,.445),.31,.86,380)
mat('Dark',(.014,.019,.018),.56)
mat('Ivory',(.59,.55,.445),.59,0,250)
mat('Skirting',(.095,.105,.10),.42,0,180)
mat('Trim',(.47,.455,.40),.78,0,200)
mat('Board',(.115,.135,.105),.93,0,320)
mat('Ink',(.025,.06,.042),.9)
mat('Paper',(.64,.60,.50),.91,0,240)
# Reuse tested export/axis and primitive construction helpers, no original asset changes.
exec((O/'geometry.py').read_text(encoding='utf-8'))

def stamped(p,y,z,w,h):
 def oct(w,h,c):return [(-w/2+c,-h/2),(w/2-c,-h/2),(w/2,-h/2+c),(w/2,h/2-c),(w/2-c,h/2),(-w/2+c,h/2),(-w/2,h/2-c),(-w/2,-h/2+c)]
 rings=[(4.51,w,h,2.8),(4.63,w-.65,h-.65,2.5),(4.98,w-2.0,h-2.0,2),(5.02,w-2.6,h-2.6,1.8)]
 vs=[(x/100,-(y+a)/100,(z+b)/100) for x,ww,hh,c in rings for a,b in oct(ww,hh,c)]
 fs=[]
 for j in range(3):
  for i in range(8):fs.append((j*8+i,j*8+(i+1)%8,(j+1)*8+(i+1)%8,(j+1)*8+i))
 fs.append(tuple(range(24,32)))
 fs=[tuple(reversed(f)) for f in fs]
 me=bpy.data.meshes.new('pressed');me.from_pydata(vs,[],fs);me.update()
 ob=bpy.data.objects.new('pressed',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M['DoorPaint']);uv(ob);p.append(ob)

for variant in ['Mechanical','Digital']:
 p=[]
 box(p,'DoorPaint',(0,4.5,-50,50,1,211),.12)
 # shallow, stamped geometry matching the supplied Korean villa references
 for yy in [-18.5,18.5]:
  for zz,hh in [(23,24),(69,48),(129,48),(185,25)]:stamped(p,yy,zz,27,hh)
 # hinge barrels and folded leaf perimeter, all distinct from the handle assembly
 for z in [25,105,188]:
  cyl(p,'Metal',(2,49.8,z),.75,8,'Z',20)
  for dz in [-4.2,4.2]:cyl(p,'Metal',(2,49.8,z+dz),.81,.5,'Z',20)
 cyl(p,'Metal',(5.1,0,162),.85,.7,'X',24);cyl(p,'Dark',(5.5,0,162),.45,.09,'X',20)
 if variant=='Mechanical':
  cyl(p,'Metal',(5.3,-41.5,100),3.1,1.2,'X',32)
  cyl(p,'Metal',(7,-41.5,100),1.05,2,'X',24)
  bpy.ops.mesh.primitive_uv_sphere_add(segments=28,ring_count=16,radius=1,location=(.091,.415,1))
  ob=bpy.context.object;ob.scale=(.025,.028,.028);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);ob.data.materials.append(M['Metal']);uv(ob);p.append(ob)
  for f in ob.data.polygons:f.use_smooth=True
  box(p,'Dark',(11.55,11.64,-41.65,-41.35,99.2,100.7),.05)
  box(p,'Metal',(4.6,5.3,-44.7,-38.3,118,126),.45)
  cyl(p,'Metal',(5.6,-41.5,122),1.4,.8,'X',28)
  box(p,'Dark',(6.01,6.06,-41.64,-41.36,121.2,122.8),.04)
  for z in [119,125]:cyl(p,'Dark',(5.33,-41.5,z),.19,.07,'X',12)
 else:
  box(p,'Metal',(4.6,5.2,-45,-38,111,128),.5)
  box(p,'Dark',(5.2,6.8,-44.6,-38.4,111.4,127.6),.65)
  for z in [115,117.5,120,122.5]:
   for y in [-43.2,-41.5,-39.8]:box(p,'Metal',(6.8,7.05,y-.45,y+.45,z-.55,z+.55),.18)
  box(p,'Dark',(7.06,7.10,-43.5,-39.5,125.4,126.3),.15)
  cyl(p,'Metal',(5.2,-41.5,100),3,1,'X',32)
  cyl(p,'Metal',(6.8,-41.5,100),.95,2.3,'X',24)
  curve(p,'Metal',[(7.9,-41.5,100),(9,-41.5,100),(9.6,-39,100),(9.6,-31,100),(8.6,-29.6,100)],.8,3)
 finish('SM_F2_Door_'+variant,p)

p=[]
# three folded-steel frame members, inner reveal and compression seal
for y in [-53.2,53.2]:
 box(p,'FramePaint',(-.5,5.9,y-3.2,y+3.2,0,217),.18)
 box(p,'Dark',(4.1,4.5,y-2.7,y+2.7,.9,212.4),.1)
box(p,'FramePaint',(-.5,5.9,-56.4,56.4,211.7,217),.18)
box(p,'Dark',(4.1,4.5,-50.5,50.5,211.4,212.2),.08)
box(p,'Metal',(-.4,6.1,-50.5,50.5,0,.8),.10)
finish('SM_F2_DoorFrame',p)

p=[]
box(p,'Metal',(0,.65,-12,12,-4.8,4.8),.30)
box(p,'Dark',(.65,.82,-11.45,11.45,-4.25,4.25),.25)
for y in [-10.8,10.8]:cyl(p,'Metal',(.88,y,3.5),.22,.12,'X',16)
finish('SM_F2_NumberPlate',p)
p=[]
box(p,'Dark',(0,.6,-3.8,3.8,-6,6),.5)
box(p,'Ivory',(.6,2.4,-3.6,3.6,-5.8,5.8),.7)
for z in [1,2,3]:box(p,'Dark',(2.40,2.45,-2.3,2.3,z,z+.22),.1)
cyl(p,'Metal',(2.5,0,-2.2),1.5,.3,'X',32);cyl(p,'Ivory',(2.7,0,-2.2),1.15,.3,'X',32)
finish('SM_F2_Doorbell',p)

# Trims use the actual H-shaped footprint. Nothing is placed across a doorway.
rects=[(0,-16,2,16),(30,-16,32,16),(0,-1,32,1),(12,-5,20,-1),(14,1,18,4),(0,14,8,16),(24,14,32,16),(0,-16,8,-14),(24,-16,32,-14)]
cells={(x,y) for x0,y0,x1,y1 in rects for x in range(x0,x1) for y in range(y0,y1)}
edges={}
for x,y in sorted(cells):
 for dx,dy,axis,line,inside,along in [(0,-1,'X',y,1,x),(0,1,'X',y+1,-1,x),(-1,0,'Y',x,1,y),(1,0,'Y',x+1,-1,y)]:
  if (x+dx,y+dy) not in cells:edges.setdefault((axis,line,inside),[]).append(along)
openings=[('X',1600,44,156),('Y',800,1444,1556),('Y',0,-56,56),('Y',800,-1556,-1444),('X',-1600,44,156),('X',1600,3044,3156),('Y',2400,1444,1556),('Y',2400,-1556,-1444),('X',-1600,3044,3156),('X',-500,1300,1500),('X',-500,1700,1900),('X',400,1635,1765),('Y',3200,-65,65)]
segments=[]
for (axis,line,inside),vals in sorted(edges.items()):
 vals=sorted(vals);runs=[]
 for v in vals:
  if runs and runs[-1][1]==v:runs[-1][1]=v+1
  else:runs.append([v,v+1])
 for a,b in runs:
  remain=[(a*100,b*100)]
  for ax,ln,lo,hi in openings:
   if ax!=axis or ln!=line*100:continue
   out=[]
   for l,h in remain:
    if h<=lo or l>=hi:out.append((l,h))
    else:
     if l<lo:out.append((l,lo))
     if h>hi:out.append((hi,h))
   remain=out
  segments.extend((axis,line*100,inside,l,h) for l,h in remain)
p=[]
for axis,line,inside,a,b in segments:
 n=math.ceil((b-a)/80)
 for i in range(n):
  l=a+i*(b-a)/n+.1;h=a+(i+1)*(b-a)/n-.1;d=sorted([line,line+inside*1.8])
  box(p,'Skirting',(l,h,*d,.2,11.2) if axis=='X' else(*d,l,h,.2,11.2),.12)
finish('SM_F2_Skirting',p)
p=[]
for axis,line,inside,a,b in segments:
 d=sorted([line,line+inside*1.25]);box(p,'Trim',(a,b,*d,232,235) if axis=='X' else(*d,a,b,232,235),.12)
for axis,line,a,b in openings:
 inside=-1 if (axis,line) in [('X',1600),('Y',800),('Y',3200),('X',400)] else 1
 d=sorted([line,line+inside*1.25]);box(p,'Trim',(a,b,*d,232,235) if axis=='X' else(*d,a,b,232,235),.12)
finish('SM_F2_CeilingTrim',p)

# Separate shallow maintenance panels, a plausible detail rather than unexplained blocks.
p=[]
box(p,'FramePaint',(0,.8,-18,18,-23,23),.18)
box(p,'Dark',(.8,.9,-16.8,16.8,-21.8,21.8),.1)
box(p,'DoorPaint',(.9,1.15,-16.5,16.5,-21.5,21.5),.15)
for z in [-18,18]:cyl(p,'Metal',(1.22,-13.5,z),.22,.1,'X',16)
cyl(p,'Metal',(1.3,13.5,0),.8,.2,'X',24);box(p,'Dark',(1.41,1.43,13.4,13.6,-.5,.5),.01)
finish('SM_F2_ServicePanel',p)

# A framed posting surface with real edge profile and fixing screws; gameplay paper stays separate.
for name,w,h in [('NoticeBoard',120,80),('MapFrame',70,50)]:
 p=[];box(p,'Board',(0,1.8,-w/2,w/2,-h/2,h/2),.2)
 for y in [-w/2,w/2]:box(p,'Metal',(.5,3.5,y-1.4,y+1.4,-h/2-1.4,h/2+1.4),.25)
 for z in [-h/2,h/2]:box(p,'Metal',(.5,3.5,-w/2,w/2,z-1.4,z+1.4),.25)
 for y in [-w/2+2,w/2-2]:
  for z in [-h/2+2,h/2-2]:cyl(p,'Metal',(1.95,y,z),.3,.2,'X',16)
 if name=='NoticeBoard':
  for yy,zz in [(-34,7),(0,7),(34,7)]:
   box(p,'Paper',(1.85,1.92,yy-12,yy+12,zz-17,zz+17),.08)
   # A fine neutral typeset facsimile signals a readable posting; actual rules open via existing interaction.
   box(p,'Ink',(1.925,1.93,yy-8,yy+6,zz+11,zz+11.5),0)
   for row in range(13):
    for col in range(3):
     length=4.0 if (row+col)%4 else 2.6
     box(p,'Ink',(1.925,1.93,yy-8+col*5.5,yy-8+col*5.5+length,zz+8-row*1.55,zz+8.12-row*1.55),0)
   for sy in [-9,9]:cyl(p,'Metal',(2.02,yy+sy,zz+15),.25,.13,'X',16)
 else:
  box(p,'Paper',(1.85,1.92,-31,31,-21,21),.07)
  # Accurate H-plan schematic: same two wings, middle bar and inward tips as the game.
  for bounds in [(1.93,1.95,-25,-22,-16,16),(1.93,1.95,22,25,-16,16),(1.93,1.95,-25,25,-1.2,1.2)]:box(p,'Ink',bounds,0)
  for yy in [-20,20]:
   for zz in [-14.5,14.5]:box(p,'Ink',(1.93,1.95,yy-4,yy+4,zz-1.2,zz+1.2),0)
  box(p,'Ink',(1.93,1.95,-6,6,-7,0),0)
  for yy in [-4,4]:box(p,'FramePaint',(1.96,1.97,yy-2,yy+2,-10,-7.5),0)
 finish('SM_F2_'+name,p)

exec((O/'shoe_geometry.py').read_text(encoding='utf-8'))

(O/'materials.json').write_text(json.dumps(specs,indent=2))
(O/'manifest.json').write_text(json.dumps({'assets':manifest,'doors_leaf_cm':[4.5,100,210],'front':'+X','origin':'rear centre floor','source':'approved B and user Korean door references'},indent=2))
# Compact studio scene preserves the editable models and gives a geometry quality check.
for n,ob in assets.items():ob.hide_render=True
for i,var in enumerate(['Mechanical','Digital']):
 ob=assets['SM_F2_Door_'+var];ob.hide_render=False;ob.location.y=(i-.5)*1.45
 fr=assets['SM_F2_DoorFrame'].copy();fr.data=fr.data.copy();bpy.context.collection.objects.link(fr);fr.hide_render=False;fr.location.y=ob.location.y
 pl=assets['SM_F2_NumberPlate'].copy();pl.data=pl.data.copy();bpy.context.collection.objects.link(pl);pl.hide_render=False;pl.location=(.052,ob.location.y,1.8)
S.render.engine='CYCLES';S.cycles.samples=32;S.cycles.use_denoising=True;S.render.threads_mode='FIXED';S.render.threads=4
S.render.resolution_x=1280;S.render.resolution_y=960;S.render.resolution_percentage=100;S.world.color=(.12,.12,.12)
bpy.ops.object.camera_add(location=(5.5,-2.6,2.6));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,1.05))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=3.6;S.camera=cam
for loc,power,size in [((3,-3,4),450,3),((2,2,2),250,2)]:
 bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.data.energy=power;l.data.shape='DISK';l.data.size=size;l.rotation_euler=(Vector((0,0,1))-l.location).to_track_quat('-Z','Y').to_euler()
S.view_settings.view_transform='AgX';S.render.filepath=str(O/'door_models.png')
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor02_B.blend'));bpy.ops.render.render(write_still=True)
print('FLOOR2_ASSETS_COMPLETE',len(manifest))
