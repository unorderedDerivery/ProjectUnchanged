"""Split the existing Tripo pair at its empty gap, preserving every face and UV."""
import bpy,bmesh,json,math,hashlib
from pathlib import Path
from mathutils import Matrix,Vector
O=Path(__file__).parent;R=O.parents[1];source=O/'source/19_shoe_pair.glb'
if not source.exists():source=R/'tripo_props/raw/19_shoe_pair.glb'
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source))
obj=next(o for o in bpy.context.scene.objects if o.type=='MESH');obj.data.transform(Matrix.Rotation(math.pi/2,4,'Z')@obj.matrix_world);obj.parent=None;obj.matrix_world=Matrix.Identity(4)
lo=Vector([min(v.co[k] for v in obj.data.vertices) for k in range(3)]);hi=Vector([max(v.co[k] for v in obj.data.vertices) for k in range(3)]);factor=.27/(hi.x-lo.x)
assert not any(min(obj.data.vertices[i].co.y for i in p.vertices)<0<max(obj.data.vertices[i].co.y for i in p.vertices) for p in obj.data.polygons),'A face bridges the two shoes'
source_faces=len(obj.data.polygons);assets=[];total=0
for sign,side in [(-1,'Left'),(1,'Right')]:
 o=bpy.data.objects.new('SM_Tripo_Shoe_'+side,obj.data.copy());bpy.context.collection.objects.link(o)
 bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.delete(bm,geom=[v for v in bm.verts if v.co.y*sign<0],context='VERTS');bm.to_mesh(o.data);bm.free()
 # Rotate toe +X to -X, then normalize each shoe separately to bottom centre.
 o.data.transform(Matrix.Rotation(math.pi,4,'Z')@Matrix.Scale(factor,4));lo=Vector([min(v.co[k] for v in o.data.vertices) for k in range(3)]);hi=Vector([max(v.co[k] for v in o.data.vertices) for k in range(3)]);o.data.transform(Matrix.Translation(Vector((-(lo.x+hi.x)/2,-(lo.y+hi.y)/2,-lo.z))))
 o.data.materials[0].name='M_Tripo_19_shoe_pair';o.data.update();total+=len(o.data.polygons);o.data.calc_loop_triangles()
 bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/(o.name+'.fbx')),use_selection=True,object_types={'MESH'},axis_forward='X',axis_up='Z',apply_scale_options='FBX_SCALE_ALL',bake_space_transform=True,mesh_smooth_type='FACE',use_mesh_modifiers=False,add_leaf_bones=False,bake_anim=False)
 assets.append({'name':o.name,'bounds_cm':[round(x*100,5) for x in hi-lo],'triangles':len(o.data.loop_triangles),'faces':len(o.data.polygons),'uv_layers':[x.name for x in o.data.uv_layers],'front':'-X','origin':'bottom centre','material':'/Game/Unchanged/Art/LobbyTripoReview/Materials/M_Tripo_19_shoe_pair'})
 o.location.y=(-.07 if side=='Left' else .07)
assert total==source_faces,(total,source_faces)
bpy.data.objects.remove(obj,do_unlink=True)
for im in bpy.data.images:
 if im.has_data:im.pack()
bpy.ops.wm.save_as_mainfile(filepath=str(O/'SplitTripoShoes.blend'))
(O/'shoe_manifest.json').write_text(json.dumps({'source':str(source),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'source_faces':source_faces,'split_faces':total,'assets':assets},indent=2));print('SPLIT_OK',assets)
