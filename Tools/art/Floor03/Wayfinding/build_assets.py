import bpy,math,json
from pathlib import Path
O=Path(__file__).resolve().parent;(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC';M={};assets={};manifest=[]
def mat(name,c,rough=.6,metal=0):
 m=bpy.data.materials.new(name);m.diffuse_color=(*c,1);m.use_nodes=True
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
 M[name]=m
mat('M_F3Guide_Enamel',(.19,.23,.19),.55,.35)
mat('M_F3Guide_Phosphor',(.42,.53,.32),.65)
mat('M_F3Guide_Aluminum',(.29,.30,.28),.45,.7)
mat('M_F3Guide_White',(.43,.43,.38),.65)
mat('M_F3Guide_Lens',(.7,.72,.60),.4)
mat('M_F3Guide_Red',(.35,.015,.012),.35)
exec(Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor02/geometry.py').read_text(encoding='utf-8'))
def arrow(name,flip):
 p=[];box(p,'M_F3Guide_Enamel',(0,1.6,-12,12,-5.2,5.2),.3)
 # pictogram is geometry on the inset enamel; no generated text.
 yz=[(-8,-1.2),(1,-1.2),(1,-3.0),(6,0),(1,3.0),(1,1.2),(-8,1.2)]
 if flip:yz=[(-y,z) for y,z in yz][::-1]
 vs=[(.0175,-y/100,z/100) for y,z in yz]
 mesh=bpy.data.meshes.new('direction marking');mesh.from_pydata(vs,[],[list(range(len(vs)))]);mesh.update()
 a=bpy.data.objects.new('phosphor arrow',mesh);bpy.context.collection.objects.link(a);a.data.materials.append(M['M_F3Guide_Phosphor']);p.append(a)
 for y in (-10.4,10.4):
  for z in (-3.8,3.8):cyl(p,'M_F3Guide_Aluminum',(1.7,y,z),.22,.12,'X',12)
 finish(name,p)
arrow('SM_F3Guide_Arrow_R',False);arrow('SM_F3Guide_Arrow_L',True)
p=[]
box(p,'M_F3Guide_White',(0,5,-12,12,-4,4),.5)
box(p,'M_F3Guide_Aluminum',(5,5.6,-9,9,-3.1,3.1),.2)
for y in (-5,5):
 cyl(p,'M_F3Guide_Aluminum',(5.7,y,0),2.45,.9,'X',24)
 cyl(p,'M_F3Guide_Lens',(6.3,y,0),1.75,.45,'X',24)
finish('SM_F3Guide_EmergencyLight',p)
p=[];cyl(p,'M_F3Guide_Aluminum',(0,0,0),1.8,1.8,'X',24);cyl(p,'M_F3Guide_Red',(1.1,0,0),1.25,1,'X',24);finish('SM_F3Guide_RedLamp',p)
(O/'manifest.json').write_text(json.dumps(manifest,indent=2));bpy.ops.wm.save_as_mainfile(filepath=str(O/'F3_Wayfinding.blend'))
print('WAYFINDING_MODELS '+json.dumps(manifest))
