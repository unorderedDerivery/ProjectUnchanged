import bpy
from pathlib import Path
root=Path(__file__).resolve().parent
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
mat=bpy.data.materials.new('M_F10_PlugPale');mat.diffuse_color=(.76,.75,.68,1)
def box(name,at,size):
    bpy.ops.mesh.primitive_cube_add(size=1,location=at);o=bpy.context.object;o.name=name;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(mat);return o
# Two very thin vertical wallpaper cut edges plus a narrow floor-sheet edge.
# The corridor stays fully open: no barrier, frame or blocking geometry.
parts=[box('Left wallpaper cut',(-.995,0,1.175),(.006,.014,2.35)),box('Right wallpaper cut',(.995,0,1.175),(.006,.014,2.35)),box('Sheet cut edge',(0,0,.002),(1.99,.018,.004))]
bpy.ops.object.select_all(action='DESELECT')
for o in parts:o.select_set(True)
bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();o=bpy.context.object;o.name='SM_F10_FinishEdge'
bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
out=root/'models';out.mkdir(exist_ok=True)
bpy.ops.export_scene.fbx(filepath=str(out/'SM_F10_FinishEdge.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',add_leaf_bones=False)
