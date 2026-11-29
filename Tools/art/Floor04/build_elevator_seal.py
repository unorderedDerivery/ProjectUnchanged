import bpy,bmesh,math,json
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04');(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False);bpy.context.scene.unit_settings.system='METRIC';bpy.context.preferences.filepaths.save_version=0
source=Path(r'C:/Users/c9606/Documents/Codex/2026-10-28/a/lobby_ux/detail/Lobby_C_Detail.blend')
with bpy.data.libraries.load(str(source),link=False) as (src,dst):
 assert 'SM_LobbyLiftLeaf_D' in src.objects;dst.objects=['SM_LobbyLiftLeaf_D']
base=dst.objects[0];bpy.context.collection.objects.link(base);base.location=(0,0,0)
leaves=[]
for name,offset in [('SM_F4_LiftLeaf_Left',-.08),('SM_F4_LiftLeaf_Right',.085)]:
 ob=base.copy();ob.data=base.data.copy();ob.name=name;bpy.context.collection.objects.link(ob)
 bm=bmesh.new();bm.from_mesh(ob.data)
 # Dense local cuts preserve the manufactured profile and create subtle press marks in the metal panel.
 for z in [-.85,-.70,-.55,-.40,-.25,-.10,.05,.20,.35,.50,.65,.80]:
  bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=1e-6,plane_co=(0,0,z),plane_no=(0,0,1),clear_inner=False,clear_outer=False)
 for y in [-.24,-.18,-.12,-.06,0,.06,.12,.18,.24]:
  bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=1e-6,plane_co=(0,y,0),plane_no=(0,1,0),clear_inner=False,clear_outer=False)
 for v in bm.verts:
  x,y,z=v.co
  if abs(y)>.25 or abs(z)>.95:continue
  dent=math.exp(-((y-offset)/.09)**2-((z-.20)/.15)**2)+.65*math.exp(-((y+offset*.6)/.07)**2-((z+.42)/.11)**2)
  # x is the leaf thickness axis, shift both skins together to keep the sheet solid.
  v.co.x-=.013*min(1,dent)
 bm.to_mesh(ob.data);bm.free();ob.data.update();leaves.append(ob)
bpy.data.objects.remove(base,do_unlink=True)
# Separately modelled sagging safety tape, so only the sealed 4F state displays it.
verts=[];faces=[];indices=[]
for z0,sag,slope,phase in [(1.55,.055,-.022,0),(1.08,.075,.014,1),(.63,.035,-.028,0)]:
 length=1.24;segments=28;width=.055
 def centre(y):return z0-sag*(1-(2*y/length)**2)+slope*(2*y/length)
 for i in range(segments):
  y0=-length*.5+length*i/segments;y1=-length*.5+length*(i+1)/segments;edge=.018
  # The two edges lean in opposite directions, making diagonal warning stripes on one continuous strip.
  y0b=y0-edge;y1b=y1-edge;y0t=y0+edge;y1t=y1+edge
  def point(y,z):return (.015+.004*math.sin(y*3.0),y,z)
  b=len(verts);verts.extend([point(y0b,centre(y0b)-width*.5),point(y1b,centre(y1b)-width*.5),point(y1t,centre(y1t)+width*.5),point(y0t,centre(y0t)+width*.5)]);faces.append((b,b+1,b+2,b+3));indices.append((i+phase)%2)
# Printed service card: paper and subtle non-letter decorative rules, not a gameplay clue.
def rect(x,y0,y1,z0,z1,mat):
 b=len(verts);verts.extend([(x,y0,z0),(x,y1,z0),(x,y1,z1),(x,y0,z1)]);faces.append((b,b+1,b+2,b+3));indices.append(mat)
rect(.012,-.105,.105,1.17,1.43,2)
rect(.017,-.078,.078,1.377,1.388,3)
for z in [1.33,1.30,1.27,1.24]:rect(.017,-.078,.055,z,z+.005,3)
mesh=bpy.data.meshes.new('Bent safety tape and notice');mesh.from_pydata(verts,[],faces);mesh.update();tape=bpy.data.objects.new('SM_F4_LiftSeal',mesh);bpy.context.collection.objects.link(tape)
for name,color in [('M_F4_TapeYellow',(.53,.37,.05,1)),('M_F4_TapeDark',(.048,.044,.033,1)),('M_F4_SealPaper',(.59,.56,.49,1)),('M_F4_SealInk',(.13,.13,.11,1))]:
 m=bpy.data.materials.new(name);m.diffuse_color=color;m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=color;m.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.88;tape.data.materials.append(m)
for f,i in zip(mesh.polygons,indices):f.material_index=i
# The strip and notice face the X axis. Planar Y/Z UVs give every face a non-degenerate tangent basis.
uv=mesh.uv_layers.new(name='UVMap')
for loop in mesh.loops:
 v=mesh.vertices[loop.vertex_index].co
 uv.data[loop.index].uv=(v.y/1.3+.5,v.z/2.2)
manifest=[]
for ob in leaves+[tape]:
 bpy.ops.object.select_all(action='DESELECT');ob.select_set(True);bpy.context.view_layer.objects.active=ob
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/(ob.name+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 manifest.append({'name':ob.name,'materials':[m.name for m in ob.data.materials],'bounds_cm':[round(x*100,2) for x in ob.dimensions],'vertices':len(ob.data.vertices)})
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor04_ElevatorSeal.blend'));(O/'elevator_damage_manifest.json').write_text(json.dumps(manifest,indent=2))
