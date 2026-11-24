"""Approved floor 2 additions. cm coordinates; +X faces corridor, +Z up.
The directory bitmap is unchanged: the world paper UVs omit its pictured frame.
"""
import bpy, math, json, shutil
from pathlib import Path
O=Path(__file__).resolve().parent
(O/'fbx').mkdir(exist_ok=True)
source=O.parent/'concepts_lived_in/07_directory_clear_callout.png'
if source.exists():shutil.copy2(source,O/'T_F2_DirectoryApproved.png')
assert (O/'T_F2_DirectoryApproved.png').exists(), 'Approved source bitmap required'
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC'
M={};assets={};manifest=[];specs=[]
def mat(k,c,r,metal=0):
 m=bpy.data.materials.new('M_F2_'+k);m.use_nodes=True;m.diffuse_color=(*c,1)
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Metallic'].default_value=metal
 M[k]=m;specs.append(dict(name=m.name,color=c,roughness=r,metallic=metal))
mat('UtilityPaint',(.58,.56,.49),.57)
mat('UtilityGasket',(.045,.046,.039),.8)
mat('UtilityHardware',(.39,.42,.40),.36,.82)
mat('Directory',(.8,.8,.8),.76)
exec((O.parent/'geometry.py').read_text(encoding='utf-8'))
p=[]
box(p,'UtilityPaint',(0,6.6,-18,18,-24,24),.45)
box(p,'UtilityGasket',(6.6,6.85,-16.6,16.6,-22.6,22.6),.3)
box(p,'UtilityPaint',(6.85,7.65,-16.35,16.35,-22.35,22.35),.3)
for z in [-15,15]:
 cyl(p,'UtilityHardware',(7,-16.8,z),.52,4,'Z',20)
 for dz in [-2.2,2.2]:cyl(p,'UtilityPaint',(7,-16.8,z+dz),.58,.4,'Z',20)
cyl(p,'UtilityHardware',(7.9,12.8,-1),1.05,.65,'X',32)
box(p,'UtilityGasket',(8.2,8.25,12.65,12.95,-1.5,-.5),.02)
for y in [-7,7]:
 cyl(p,'UtilityPaint',(2,y,55),.85,62,'Z',20)
 for z in [24.7,84.5]:cyl(p,'UtilityHardware',(2,y,z),1.16,1.4,'Z',20)
 for z in [43,69]:
  box(p,'UtilityPaint',(.2,.8,y-2.2,y+2.2,z-.7,z+.7),.12)
  curve(p,'UtilityHardware',[(.7,y-1.4,z),(2.9,y-1,z),(3.05,y,z),(2.9,y+1,z),(.7,y+1.4,z)],.2,2)
  for dy in [-1.85,1.85]:cyl(p,'UtilityHardware',(.95,y+dy,z),.28,.25,'X',12)
finish('SM_F2_UtilityCabinet',p)

# Measured aluminium frame and a physically separate printed panel.
p=[];w=72;h=w*1050/1335
box(p,'UtilityGasket',(0,1.8,-w/2-1.8,w/2+1.8,-h/2-1.8,h/2+1.8),.15)
for y in [-w/2-1,w/2+1]:box(p,'UtilityHardware',(1.5,2.8,y-1,y+1,-h/2-2,h/2+2),.15)
for z in [-h/2-1,h/2+1]:box(p,'UtilityHardware',(1.5,2.8,-w/2,w/2,z-1,z+1),.15)
# Blender +Y is screen right when looking at the +X face; UE import flips Y.
verts=[(.025,-w/200,-h/200),(.025,w/200,-h/200),(.025,w/200,h/200),(.025,-w/200,h/200)]
me=bpy.data.meshes.new('DirectoryPaper');me.from_pydata(verts,[],[(0,1,2,3)]);me.update()
o=bpy.data.objects.new('DirectoryPaper',me);bpy.context.collection.objects.link(o);o.data.materials.append(M['Directory'])
im=bpy.data.images.load(str(O/'T_F2_DirectoryApproved.png'));iw,ih=im.size
uvs=[(35/iw,1-1081/ih),(1370/iw,1-1081/ih),(1370/iw,1-31/ih),(35/iw,1-31/ih)]
u=me.uv_layers.new(name='UVMap')
for i,pt in enumerate(uvs):u.data[i].uv=pt
n=M['Directory'].node_tree.nodes.new('ShaderNodeTexImage');n.image=im
M['Directory'].node_tree.links.new(n.outputs['Color'],M['Directory'].node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
p.append(o);finish('SM_F2_MapApproved',p)
(O/'manifest.json').write_text(json.dumps({'assets':manifest,'bitmap_size':list(im.size)},indent=2))
(O/'materials.json').write_text(json.dumps(specs,indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor02_ApprovedDetails.blend'))
