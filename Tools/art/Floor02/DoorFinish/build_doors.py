"""Approved aged brass hardware. Door leaf and hinges retain the original dimensions.
Centimeters in helpers, Blender meters, FBX +X front / +Z up.
"""
import bpy,math,json
from pathlib import Path
from mathutils import Vector
O=Path(__file__).resolve().parent;(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC';M={};assets={};manifest=[]
def mat(k,c,r,metal=0):
 m=bpy.data.materials.new('M_F2_'+k);m.use_nodes=True;m.diffuse_color=(*c,1);p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Metallic'].default_value=metal;M[k]=m;return m
mat('DoorPaint',(.255,.27,.245),.47);mat('Metal',(.44,.46,.445),.31,.86);mat('Dark',(.014,.019,.018),.56)
m=mat('AntiqueBrass',(.16,.12,.058),.57,.85);nt=m.node_tree;n=nt.nodes;lk=nt.links;p=n.get('Principled BSDF')
v=n.new('ShaderNodeVertexColor');v.layer_name='Wear';sep=n.new('ShaderNodeSeparateColor');lk.new(v.outputs['Color'],sep.inputs[0])
g=n.new('ShaderNodeNewGeometry');noise=n.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=105;noise.inputs['Detail'].default_value=3;lk.new(g.outputs['Position'],noise.inputs['Vector'])
mul=n.new('ShaderNodeMath');mul.operation='MULTIPLY';mul.inputs[1].default_value=.5;lk.new(noise.outputs['Fac'],mul.inputs[0]);add=n.new('ShaderNodeMath');add.operation='ADD';lk.new(mul.outputs[0],add.inputs[0]);lk.new(sep.outputs['Red'],add.inputs[1]);sub=n.new('ShaderNodeMath');sub.operation='SUBTRACT';sub.inputs[1].default_value=.23;sub.use_clamp=True;lk.new(add.outputs[0],sub.inputs[0])
ramp=n.new('ShaderNodeValToRGB');ramp.color_ramp.elements[0].position=.06;ramp.color_ramp.elements[0].color=(.055,.05,.033,1);ramp.color_ramp.elements[1].position=.91;ramp.color_ramp.elements[1].color=(.42,.31,.13,1);lk.new(sub.outputs[0],ramp.inputs[0]);lk.new(ramp.outputs['Color'],p.inputs['Base Color'])
rough=n.new('ShaderNodeMapRange');rough.inputs['From Min'].default_value=0;rough.inputs['From Max'].default_value=1;rough.inputs['To Min'].default_value=.72;rough.inputs['To Max'].default_value=.40;lk.new(sub.outputs[0],rough.inputs['Value']);lk.new(rough.outputs[0],p.inputs['Roughness'])
fine=n.new('ShaderNodeTexNoise');fine.inputs['Scale'].default_value=2600;fine.inputs['Detail'].default_value=2;lk.new(g.outputs['Position'],fine.inputs['Vector']);bump=n.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.12;bump.inputs['Distance'].default_value=.000025;lk.new(fine.outputs['Fac'],bump.inputs['Height']);lk.new(bump.outputs[0],p.inputs['Normal'])
# Reference-guided albedo carries the fine rubbed grain; vertex wear controls where it is exposed.
im=bpy.data.images.load(str(O/'textures/T_F2_AgedBrass.png'));im.pack();tex=n.new('ShaderNodeTexImage');tex.image=im;tex.projection='BOX';tex.projection_blend=.3
scale=n.new('ShaderNodeVectorMath');scale.operation='SCALE';scale.inputs[3].default_value=6.667;lk.new(g.outputs['Position'],scale.inputs[0]);lk.new(scale.outputs['Vector'],tex.inputs['Vector'])
gain=n.new('ShaderNodeMapRange');gain.inputs['To Min'].default_value=.45;gain.inputs['To Max'].default_value=2.6;lk.new(sub.outputs[0],gain.inputs['Value']);tint=n.new('ShaderNodeVectorMath');tint.operation='SCALE';lk.new(tex.outputs['Color'],tint.inputs[0]);lk.new(gain.outputs[0],tint.inputs[3]);lk.new(tint.outputs['Vector'],p.inputs['Base Color'])
exec((O/'geometry.py').read_text(encoding='utf-8'))
def wear(ob,value):
 a=ob.data.color_attributes.get('Wear') or ob.data.color_attributes.new(name='Wear',type='FLOAT_COLOR',domain='POINT')
 for i,d in enumerate(a.data):
  q=ob.data.vertices[i].co;w=value(q) if callable(value) else value;d.color=(w,w,w,1)
 return ob
def normals(ob):
 bpy.ops.object.select_all(action='DESELECT');ob.select_set(True);bpy.context.view_layer.objects.active=ob;bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.normals_make_consistent(inside=False);bpy.ops.object.mode_set(mode='OBJECT');ob.select_set(False)
def spun(p,profile,cy,cz,ring=False):
 verts=[];faces=[];segments=64
 for x,r,w in profile:
  for i in range(segments):
   a=math.tau*i/segments;verts.append((x/100,(-cy+r*math.cos(a))/100,(cz+r*math.sin(a))/100))
 for j in range(len(profile)-1):
  for i in range(segments):a=j*segments+i;b=j*segments+(i+1)%segments;faces.append((a,b,b+segments,a+segments))
 if ring:
  for i in range(segments):a=(len(profile)-1)*segments+i;b=(len(profile)-1)*segments+(i+1)%segments;faces.append((a,b,(i+1)%segments,i))
 else:faces.extend([tuple(reversed(range(segments))),tuple(range((len(profile)-1)*segments,len(profile)*segments))])
 me=bpy.data.meshes.new('Machined profile');me.from_pydata(verts,[],faces);me.update();ob=bpy.data.objects.new('Manufactured brass',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M['AntiqueBrass']);normals(ob)
 for f in me.polygons:f.use_smooth=len(f.vertices)==4
 uv(ob);a=me.color_attributes.new(name='Wear',type='FLOAT_COLOR',domain='POINT')
 for j,(_,_,w) in enumerate(profile):
  for i in range(segments):a.data[j*segments+i].color=(w,w,w,1)
 p.append(ob);return ob
def cut(ob,polygon,x0,x1,cy,cz):
 verts=[(x/100,(-cy+u)/100,(cz+v)/100) for x in [x0,x1] for u,v in polygon];L=len(polygon);faces=[tuple(reversed(range(L))),tuple(range(L,2*L))]+[(i,(i+1)%L,(i+1)%L+L,i+L) for i in range(L)]
 me=bpy.data.meshes.new('Keyway tool');me.from_pydata(verts,[],faces);me.update();me.materials.append(M['AntiqueBrass']);tool=bpy.data.objects.new('Keyway tool',me);bpy.context.collection.objects.link(tool);normals(tool)
 bpy.context.view_layer.objects.active=ob;mod=ob.modifiers.new('Real recessed opening','BOOLEAN');mod.operation='DIFFERENCE';mod.solver='EXACT';mod.object=tool;bpy.ops.object.modifier_apply(modifier=mod.name);bpy.data.objects.remove(tool,do_unlink=True)
def cylinder_lock(p,front,cy,cz,r=.95):
 spun(p,[(front-.30,r+.13,.32),(front-.04,r+.13,.55),(front,r+.04,.64),(front-.01,r,.35),(front-.30,r,.20)],cy,cz,True)
 ob=cyl(p,'AntiqueBrass',(front-.18,cy,cz),r-.035,.30,'X',64)
 polygon=[(-.09,-.55),(.08,-.55),(.08,-.18),(.16,-.08),(.16,.08),(.07,.16),(.07,.55),(-.08,.55),(-.08,.23),(-.17,.13),(-.17,-.02),(-.09,-.10)]
 cut(ob,polygon,front-.4,front+.1,cy,cz);wear(ob,.58)
 # Black backing sits behind the opening, not on the metal face.
 cyl(p,'Dark',(front-.25,cy,cz),r-.07,.025,'X',48)
def screw(p,x,y,z):
 ob=cyl(p,'AntiqueBrass',(x,y,z),.23,.13,'X',24)
 cross=[(-.04,-.15),(.04,-.15),(.04,-.04),(.15,-.04),(.15,.04),(.04,.04),(.04,.15),(-.04,.15),(-.04,.04),(-.15,.04),(-.15,-.04),(-.04,-.04)]
 cut(ob,cross,x-.015,x+.10,y,z);wear(ob,.44)
def rosette(p,cy,z):
 spun(p,[(4.53,3.12,.1),(4.62,3.27,.48),(4.85,3.27,.58),(5.13,3.06,.38),(5.32,2.72,.16),(5.4,1.36,.13)],cy,z)
 spun(p,[(5.38,1.26,.1),(5.48,1.34,.5),(5.65,1.34,.42),(5.75,1.15,.14),(7.85,1.15,.12),(8.0,1.3,.42)],cy,z)
def lever(p,cy,z):
 # Rounded rectangular oval section along a gentle, physically grippable curve.
 points=[(7.6,0),(8.65,.7),(9.35,2),(9.6,3.8),(9.6,6.5),(9.45,9),(8.9,11)]
 verts=[];faces=[];N=24
 for j,(x,y) in enumerate(points):
  prev=Vector(points[max(0,j-1)]);nxt=Vector(points[min(len(points)-1,j+1)]);t=(nxt-prev).normalized();nx,ny=-t.y,t.x
  radius=.84 if 0<j<len(points)-1 else .64
  for i in range(N):a=math.tau*i/N;verts.append(((x+nx*.62*math.cos(a))/100,(-cy-y-ny*.62*math.cos(a))/100,(z+radius*math.sin(a))/100))
 for j in range(len(points)-1):
  for i in range(N):a=j*N+i;b=j*N+(i+1)%N;faces.append((a,b,b+N,a+N))
 faces.extend([tuple(reversed(range(N))),tuple(range((len(points)-1)*N,len(points)*N))]);me=bpy.data.meshes.new('Lever grip');me.from_pydata(verts,[],faces);me.update();ob=bpy.data.objects.new('Short oval lever',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M['AntiqueBrass']);normals(ob)
 bpy.context.view_layer.objects.active=ob;be=ob.modifiers.new('Soft grip transitions','SUBSURF');be.levels=2;bpy.ops.object.modifier_apply(modifier=be.name)
 for f in ob.data.polygons:f.use_smooth=True
 wear(ob,lambda q:.35+.35*max(0,min(1,(q.z*100-z+.8)/1.6)));uv(ob);p.append(ob)
def stamped(p,y,z,w,h):
 def oct(w,h,c):return [(-w/2+c,-h/2),(w/2-c,-h/2),(w/2,-h/2+c),(w/2,h/2-c),(w/2-c,h/2),(-w/2+c,h/2),(-w/2,h/2-c),(-w/2,-h/2+c)]
 rings=[(4.51,w,h,2.8),(4.63,w-.65,h-.65,2.5),(4.98,w-2,h-2,2),(5.02,w-2.6,h-2.6,1.8)];vs=[(x/100,-(y+a)/100,(z+b)/100) for x,ww,hh,c in rings for a,b in oct(ww,hh,c)];fs=[]
 for j in range(3):
  for i in range(8):fs.append((j*8+i,j*8+(i+1)%8,(j+1)*8+(i+1)%8,(j+1)*8+i))
 fs.append(tuple(range(24,32)));fs=[tuple(reversed(f)) for f in fs];me=bpy.data.meshes.new('pressed');me.from_pydata(vs,[],fs);me.update();ob=bpy.data.objects.new('pressed',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M['DoorPaint']);uv(ob);p.append(ob)
for variant in ['Mechanical']:
 p=[];box(p,'DoorPaint',(0,4.5,-50,50,1,211),.12)
 for y in [-18.5,18.5]:
  for z,h in [(23,24),(69,48),(129,48),(185,25)]:stamped(p,y,z,27,h)
 for z in [25,105,188]:
  cyl(p,'Metal',(2,49.8,z),.75,8,'Z',20)
  for dz in [-4.2,4.2]:cyl(p,'Metal',(2,49.8,z+dz),.81,.5,'Z',20)
 cyl(p,'Metal',(5.1,0,162),.85,.7,'X',24);cyl(p,'Dark',(5.5,0,162),.45,.09,'X',20)
 cy=-41.5;rosette(p,cy,100)
 if variant=='Mechanical':
  spun(p,[(7.72,1.3,.12),(8.0,1.8,.24),(8.5,2.36,.35),(9.05,2.65,.48),(9.7,2.64,.68),(10.4,2.43,.77),(10.95,2.05,.82),(11.21,1.75,.75),(11.28,1.02,.63)],cy,100)
  cylinder_lock(p,11.70,cy,100)
  ob=box(p,'AntiqueBrass',(4.55,5.24,cy-2.9,cy+2.9,117.7,126.3),.42);wear(ob,.18)
  cylinder_lock(p,5.58,cy,122,1.04)
  for z in [118.8,125.2]:screw(p,5.31,cy,z)
 else:
  box(p,'Metal',(4.6,5.2,-45,-38,111,128),.5);box(p,'Dark',(5.2,6.8,-44.6,-38.4,111.4,127.6),.65)
  for z in [115,117.5,120,122.5]:
   for y in [-43.2,-41.5,-39.8]:box(p,'Metal',(6.8,7.05,y-.45,y+.45,z-.55,z+.55),.18)
  box(p,'Dark',(7.06,7.10,-43.5,-39.5,125.4,126.3),.15);lever(p,cy,100)
 for ob in p:
  for i,material in enumerate(ob.data.materials):
   if material is None:ob.data.materials[i]=M['AntiqueBrass']
  if not ob.data.color_attributes.get('Wear'):wear(ob,0)
 finish('SM_F2_Door_'+variant,p)
# Thin luminous aperture sits in the actual 0.8–1.0 cm threshold clearance.
mat('DoorGapSlit',(1,.64,.30),.8)
p=[];box(p,'DoorGapSlit',(5.04,5.07,-45,45,.82,.99),0);finish('SM_F2_DoorGapSlit',p)
(O/'manifest.json').write_text(json.dumps({'assets':manifest},indent=2))
# Save production objects at their authored origins before arranging the preview.
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor02_AgedBrassDoors.blend'))
for ob in bpy.data.objects:ob.hide_render=True
def aim(ob,point):ob.rotation_euler=(Vector(point)-ob.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(.58,.61,1.13));cam=bpy.context.object;aim(cam,(.07,.415,1.115));cam.data.type='ORTHO';cam.data.ortho_scale=.46;S.camera=cam
for loc,power,size in [((1,1.4,1.7),90,1),((.7,-.5,1.2),50,.8)]:
 bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.data.energy=power;l.data.shape='DISK';l.data.size=size;aim(l,(0,.6,1.1))
S.world.color=(.15,.15,.15);S.render.engine='CYCLES';S.cycles.samples=32;S.cycles.use_denoising=True;S.render.resolution_x=1000;S.render.resolution_y=1000;S.render.resolution_percentage=100;S.view_settings.view_transform='AgX';S.render.image_settings.file_format='PNG'
for var in ['Mechanical']:
 ob=assets['SM_F2_Door_'+var];ob.hide_render=False;S.render.filepath=str(O/('hardware_'+var.lower()+'.png'));bpy.ops.render.render(write_still=True);ob.hide_render=True
