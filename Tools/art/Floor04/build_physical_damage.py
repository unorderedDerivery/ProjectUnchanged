"""4F dry impact details. Keep source frame UV and dimensions, and no physics on chips."""
import bpy,bmesh,random,math,json
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04');(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC'
source=O.parent/'Floor02/Floor02_B.blend'
with bpy.data.libraries.load(str(source),link=False) as (src,dst):
 assert 'SM_F2_DoorFrame' in src.objects
 dst.objects=['SM_F2_DoorFrame']
frame=dst.objects[0];frame.name='SM_F4_DamagedDoorFrame';bpy.context.collection.objects.link(frame)
# Cut horizontal loops, retaining existing material/UV data, to create real bent metal instead of a flat decal.
bm=bmesh.new();bm.from_mesh(frame.data)
for z in [i * .035 for i in range(10, 58)]:
 bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=0.00001,plane_co=(0,0,z),plane_no=(0,0,1),clear_inner=False,clear_outer=False)
for v in bm.verts:
 x,y,z=v.co
 if abs(y)<.475 or z>2.05:continue
 # One strong forced buckle by the latch and a smaller nearby impact, fading smoothly into the intact frame.
 a=math.exp(-((z-1.18)/.25)**2) if y<0 else .58*math.exp(-((z-1.47)/.27)**2)
 b=.38*math.exp(-((z-.69)/.12)**2) if y<0 else 0
 force=min(1,a+b)
 v.co.x += .021*force
 v.co.y += (-1 if y<0 else 1)*.020*force
bm.to_mesh(frame.data);bm.free();frame.data.update()
# Dry irregular flakes, shallow thickness, scattered near a wall without collision.
rng=random.Random(4403);verts=[];faces=[];face_mats=[]
for k in range(44):
 radius=rng.uniform(.004,.019) if k<38 else rng.uniform(.020,.032)
 cx=rng.gauss(0,.13);cy=rng.gauss(0,.19);cx=max(-.25,min(.25,cx));cy=max(-.34,min(.34,cy));rot=rng.random()*math.tau
 points=rng.randint(4,7);base=len(verts);angles=[math.tau*i/points+rng.uniform(-.12,.12) for i in range(points)]
 shape=[(cx+math.cos(a+rot)*radius*rng.uniform(.65,1.3),cy+math.sin(a+rot)*radius*rng.uniform(.5,1.0)) for a in angles]
 thick=rng.uniform(.0007,.0018);bottom=.0008;tilt=rng.uniform(-.001,.001)
 verts += [(x,y,bottom) for x,y in shape]+[(x,y,bottom+thick+tilt*(x-cx)/max(radius,.001)) for x,y in shape]
 faces.append(tuple(base+i for i in reversed(range(points))));face_mats.append(2)
 faces.append(tuple(base+points+i for i in range(points)));face_mats.append(rng.choices([0,1,2],weights=[.61,.17,.22])[0])
 for i in range(points):faces.append((base+i,base+(i+1)%points,base+points+(i+1)%points,base+points+i));face_mats.append(2)
mesh=bpy.data.meshes.new('Dry paint flakes with thickness');mesh.from_pydata(verts,[],faces);mesh.update();ob=bpy.data.objects.new('SM_F4_PaintDebris',mesh);bpy.context.collection.objects.link(ob)
for name,color in [('M_F4_ChipLight',(.61,.58,.49,1)),('M_F4_ChipGreen',(.22,.27,.20,1)),('M_F4_ChipPlaster',(.35,.33,.29,1))]:
 m=bpy.data.materials.new(name);m.diffuse_color=color;m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=color;m.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.95;ob.data.materials.append(m)
for face,index in zip(mesh.polygons,face_mats):face.material_index=index
manifest=[]
for obj in [frame,ob]:
 bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/(obj.name+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 manifest.append({'name':obj.name,'materials':[m.name for m in obj.data.materials],'bounds_cm':[round(x*100,2) for x in obj.dimensions],'vertices':len(obj.data.vertices)})
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor04_PhysicalDamage.blend'))
(O/'physical_damage_manifest.json').write_text(json.dumps(manifest,indent=2))
