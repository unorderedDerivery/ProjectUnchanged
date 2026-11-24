"""Physical torn paper, eased rubber-edged mat and localized paint scuffs. Units metres."""
import bpy,math,json,random
from pathlib import Path
O=Path(__file__).resolve().parent;(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC';items=json.loads((O/'prints.json').read_text(encoding='utf-8'))
manifest=[]
def mat(name):
 m=bpy.data.materials.get(name) or bpy.data.materials.new(name);m.use_nodes=True;return m
def save(obj,name):
 bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj;obj.name=name
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/(name+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 manifest.append(dict(name=name,materials=[m.name for m in obj.data.materials],bounds_cm=[round(d*100,3) for d in obj.dimensions]))
for k,item in enumerate(items):
 if item['medium']=='PostedNotice':continue
 torn=item['medium']=='TornPage';rng=random.Random(301+k)
 # Tiny edge variations for wall records, unmistakable physical tears on detached pieces.
 profile=[(0,0),(1,0),(1,1),(0,1)]
 if torn:
  profile=[(0,.04)]+[(i/16,.025+rng.random()*.055) for i in range(1,16)]+[(1,.045),(1,1),(0,1)]
 w,h=(.18,.24) if torn else (.22,.28)
 def pos(u,v):
  curl=.002*(1-v)**5+.0005*math.sin(u*math.pi)
  return ((u-.5)*w,(v-.5)*h,.004+curl) if torn else (.0005+curl,(u-.5)*w,(v-.5)*h)
 verts=[pos(.5,.5)]+[pos(u,v) for u,v in profile];faces=[(0,i+1,(i+1)%len(profile)+1) for i in range(len(profile))]
 me=bpy.data.meshes.new('Paper fibres edge');me.from_pydata(verts,[],faces);me.update();ob=bpy.data.objects.new(item['name'],me);bpy.context.collection.objects.link(ob)
 uvs=me.uv_layers.new(name='UVMap');uvcoords=[(.5,.5)]+profile
 for loop in me.loops:uvs.data[loop.index].uv=uvcoords[loop.vertex_index]
 ob.data.materials.append(mat(item['material']));save(ob,item['name'])
# Rounded shallow mat keeps the existing 70 x 100 cm gameplay footprint.
bpy.ops.mesh.primitive_cube_add(size=1,location=(0,0,.006));ob=bpy.context.object;ob.scale=(.7,1,.012);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
be=ob.modifiers.new('Rounded rubber binding','BEVEL');be.width=.005;be.segments=4;bpy.ops.object.modifier_apply(modifier=be.name)
while ob.data.uv_layers: ob.data.uv_layers.remove(ob.data.uv_layers[0])
uv=ob.data.uv_layers.new(name='UVMap')
for l in ob.data.loops:
 p=ob.data.vertices[l.vertex_index].co;uv.data[l.index].uv=(p.x/.7+.5,p.y+ .5)
ob.data.materials.append(mat('M_F3_Mat'));bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');save(ob,'SM_F3_Mat')
# Shallow jagged paint grazes: no repeated claw-logo shape, no collision.
vs=[];fs=[];rng=random.Random(307)
for k in range(7):
 y0=rng.uniform(-.25,-.05);length=rng.uniform(.15,.55);z=rng.uniform(-.12,.12);width=rng.uniform(.001,.005)
 base=len(vs)
 for i in range(10):
  yy=y0+length*i/9;zz=z+math.sin(i*.7+k)*.003+rng.uniform(-.002,.002)
  for side in (-1,1):vs.append((.001,yy,zz+side*width*math.sin(math.pi*i/9)))
 for i in range(9):a=base+2*i;fs.append((a,a+1,a+3,a+2))
me=bpy.data.meshes.new('Irregular paint abrasions');me.from_pydata(vs,[],fs);me.update();ob=bpy.data.objects.new('Scuffs',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(mat('M_F3_Scuff'));save(ob,'SM_F3_WallScuffs')
# Keep the approved manufactured frame, with only the current floor's notice.
source=O.parent/'Floor02/BoardFinish/Floor02_ProfiledBoards.blend'
with bpy.data.libraries.load(str(source),link=False) as (src,dst):dst.objects=['SM_F2_NoticeBoard']
board=dst.objects[0];bpy.context.collection.objects.link(board)
import bmesh
bm=bmesh.new();bm.from_mesh(board.data)
remove_slots={i for i,m in enumerate(board.data.materials) if m and m.name.split('.')[0] in ('M_F2_PostingService','M_F2_PostingManagement')}
bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.material_index in remove_slots],context='FACES');bm.to_mesh(board.data);bm.free()
for i,m in enumerate(board.data.materials):
 if m and m.name.split('.')[0]=='M_F2_PostingRules':board.data.materials[i]=mat('M_F3_Note_01')
save(board,'SM_F3_NoticeBoard')
(O/'manifest.json').write_text(json.dumps(manifest,indent=2));bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor03_Details.blend'))
