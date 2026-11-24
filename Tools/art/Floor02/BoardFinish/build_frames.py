"""Approved profiled aluminium frame for both floor 2 boards. +X front, cm."""
import bpy,math,json
from pathlib import Path
from mathutils import Vector
O=Path(__file__).resolve().parent;(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC';M={};specs=[];assets={};manifest=[]
def mat(k,c,r,metal=0,reuse=False):
 m=bpy.data.materials.new('M_F2_'+k);m.use_nodes=True;m.diffuse_color=(*c,1);p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Metallic'].default_value=metal;M[k]=m
 specs.append(dict(name=m.name,color=c,roughness=r,metallic=metal,reuse=reuse))
mat('FrameSatin',(.43,.45,.435),.44,.82)
mat('BoardFelt',(.065,.085,.066),.95)
mat('PaperEdge',(.70,.68,.60),.92)
mat('UtilityGasket',(.045,.046,.039),.8,reuse=True)
mat('Directory',(.8,.8,.8),.76,reuse=True)
for k in ['PostingRules','PostingService','PostingManagement']:
 mat(k,(.75,.72,.65),.9)
 im=bpy.data.images.load(str(O/'textures'/('T_F2_'+k+'.png')));im.pack();n=M[k].node_tree.nodes.new('ShaderNodeTexImage');n.image=im;M[k].node_tree.links.new(n.outputs['Color'],M[k].node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
exec((O.parent/'geometry.py').read_text(encoding='utf-8'))
def frame(p,w,h):
 # Cross section from inner retaining lip to outer rounded edge, including recessed channel.
 profile=[(0,1.9),(.12,2.12),(.4,2.38),(.75,2.42),(.98,2.28),(1.1,2.08),(1.48,2.08),(1.65,2.78),(1.95,2.98),(2.35,3.02),(2.65,2.86),(2.8,2.62),(2.8,.35),(0,.35)]
 corners=[(-1,-1),(1,-1),(1,1),(-1,1)]
 for side in range(4):
  a=corners[side];b=corners[(side+1)%4];v=[]
  for s,x in profile:
   for c,other in [(a,b),(b,a)]:
    y=c[0]*(w/2+s);z=c[1]*(h/2+s)
    # A 0.06cm join gap separates the four real mitred pieces.
    if c[0]!=other[0]:y+=.03*(other[0]-c[0])
    else:z+=.03*(other[1]-c[1])
    v.append((x/100,-y/100,z/100))
  f=[];n=len(profile)
  for j in range(n):k=(j+1)%n;f.append((j*2,j*2+1,k*2+1,k*2))
  f += [tuple(range(0,n*2,2)),tuple(reversed(range(1,n*2,2)))]
  me=bpy.data.meshes.new('Mitred aluminium extrusion');me.from_pydata(v,[],f);me.update();ob=bpy.data.objects.new('Frame rail',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M['FrameSatin'])
  bpy.context.view_layer.objects.active=ob;ob.select_set(True)
  bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.normals_make_consistent(inside=False);bpy.ops.object.mode_set(mode='OBJECT')
  be=ob.modifiers.new('Soft extrusion lips','BEVEL');be.width=.0003;be.segments=2;bpy.ops.object.modifier_apply(modifier=be.name);uv(ob);p.append(ob);ob.select_set(False)
 # Inset black seal is separate and does not look like another shiny square bar.
 for y in [-w/2+.1,w/2-.1]:box(p,'UtilityGasket',(1.7,1.94,y-.18,y+.18,-h/2,h/2),.08)
 for z in [-h/2+.1,h/2-.1]:box(p,'UtilityGasket',(1.7,1.94,-w/2,w/2,z-.18,z+.18),.08)
 for y,z in [(-w/2-1.95,0),(w/2+1.95,0),(0,-h/2-1.95)]:
  cyl(p,'FrameSatin',(3.01,y,z),.37,.15,'X',24)
  box(p,'UtilityGasket',(3.09,3.105,y-.23,y+.23,z-.035,z+.035),.01)
def sheet(p,k,cy,cz,w,h,curl=True,uvrect=(0,0,1,1),depth=1.93):
 nx,nz=12,16;verts=[];faces=[]
 for j in range(nz+1):
  v=j/nz
  for i in range(nx+1):
   u=i/nx;lift=(.14*(1-v)**4*(.3+.7*abs(2*u-1)**2)+.025*math.sin(u*math.pi)) if curl else 0
   verts.append(((depth+lift)/100,(-cy+(u-.5)*w)/100,(cz+(v-.5)*h)/100))
 for j in range(nz):
  for i in range(nx):a=j*(nx+1)+i;faces.append((a,a+1,a+nx+2,a+nx+1))
 me=bpy.data.meshes.new('Printed paper');me.from_pydata(verts,[],faces);me.update();ob=bpy.data.objects.new('Printed paper',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M[k]);ob.data.materials.append(M['PaperEdge']);u=me.uv_layers.new(name='UVMap')
 for poly in me.polygons:
  for li in poly.loop_indices:
   vi=me.loops[li].vertex_index;uu=(vi%(nx+1))/nx;vv=(vi//(nx+1))/nz;u.data[li].uv=(uvrect[0]+uu*(uvrect[2]-uvrect[0]),uvrect[1]+vv*(uvrect[3]-uvrect[1]))
 bpy.context.view_layer.objects.active=ob;ob.select_set(True);sol=ob.modifiers.new('Paper thickness','SOLIDIFY');sol.thickness=.00014;sol.offset=-1;sol.material_offset=1;sol.material_offset_rim=1;bpy.ops.object.modifier_apply(modifier=sol.name);ob.select_set(False);p.append(ob)
p=[];box(p,'BoardFelt',(0,1.8,-60,60,-40,40),.1);frame(p,120,80)
for cy,k in [(34,'PostingService'),(0,'PostingRules'),(-34,'PostingManagement')]:
 sheet(p,k,cy,7,24,34)
 for dy in [-10,10]:
  cyl(p,'UtilityGasket',(2.15,cy+dy,22.5),.34,.32,'X',24)
  cyl(p,'FrameSatin',(2.32,cy+dy,22.5),.12,.03,'X',16)
finish('SM_F2_NoticeBoard',p)
p=[];w=72;h=w*1050/1335;box(p,'UtilityGasket',(0,1.8,-w/2,w/2,-h/2,h/2),.1);frame(p,w,h)
sheet(p,'Directory',0,0,w-.4,h-.4,False,(35/1403,1-1081/1121,1370/1403,1-31/1121),1.94)
finish('SM_F2_MapApproved',p)
(O/'manifest.json').write_text(json.dumps({'assets':manifest},indent=2));(O/'materials.json').write_text(json.dumps(specs,indent=2));bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor02_ProfiledBoards.blend'))
