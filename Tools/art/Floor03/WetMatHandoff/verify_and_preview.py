import bpy,math,json
from mathutils import Vector
from pathlib import Path
O=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(O/'DoorMat_Source.blend'))
ob=bpy.data.objects['SM_DoorMat'];ob.location.x=-.50;ob.data.materials[0]=bpy.data.materials['M_DoorMat_Dry']
other=ob.copy();other.data=ob.data.copy();bpy.context.collection.objects.link(other);other.location.x=.50;other.data.materials[0]=bpy.data.materials['M_DoorMat_Wet']
bpy.ops.mesh.primitive_plane_add(size=7,location=(0,0,-.005));floor=bpy.context.object
m=bpy.data.materials.new('PreviewFloor');m.diffuse_color=(.19,.20,.18,1);m.use_nodes=True;m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.19,.20,.18,1);m.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.72;floor.data.materials.append(m)
def aim(o,p):o.rotation_euler=(Vector(p)-o.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.light_add(type='AREA',location=(0,-1.6,2.5));light=bpy.context.object;light.data.energy=130;light.data.shape='RECTANGLE';light.data.size=1.4;light.data.size_y=.3;aim(light,(0,0,0))
bpy.ops.object.camera_add(location=(0,-2.8,2.0));cam=bpy.context.object;aim(cam,(0,0,0));cam.data.type='ORTHO';cam.data.ortho_scale=2.7;bpy.context.scene.camera=cam
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.device='CPU';scene.render.resolution_x=1400;scene.render.resolution_y=850;scene.render.resolution_percentage=100
scene.world.color=(.03,.03,.03);scene.view_settings.view_transform='AgX';scene.view_settings.look='AgX - Medium High Contrast'
scene.render.filepath=str(O/'preview_blender.png');bpy.ops.render.render(write_still=True)
# Import the FBX in a new scene to validate exported geometry and UVs.
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.fbx(filepath=str(O/'SM_DoorMat.fbx'),use_manual_orientation=True,axis_forward='X',axis_up='Z')
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];assert len(meshes)==1
x=meshes[0];assert len(x.data.uv_layers)==1
info={'imported_mesh':x.name,'dimensions_m':[round(v,4) for v in x.dimensions],'uv_layers':len(x.data.uv_layers),'slots':[m.name for m in x.data.materials]}
expected=sorted([.7,1,.012]);assert all(abs(a-b)<.002 for a,b in zip(sorted(info['dimensions_m']),expected)),info
(O/'fbx_import_check.json').write_text(json.dumps(info,indent=2));print('FBX_IMPORT_CHECK '+json.dumps(info))
