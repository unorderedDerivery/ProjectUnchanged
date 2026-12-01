import bpy
from pathlib import Path
root=Path(__file__).resolve().parent
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=r'C:\Users\c9606\Desktop\unreal\ProjectUnchanged\Tools\art\Floor03\fbx\SM_F3_NoticeBoard.fbx')
bpy.context.view_layer.update()
found=0
for ob in bpy.context.scene.objects:
    if ob.type!='MESH':continue
    note=set();other=set()
    for poly in ob.data.polygons:
        name=ob.material_slots[poly.material_index].name if ob.material_slots else ''
        (note if name=='M_F3_Note_01' else other).update(poly.vertices)
    verts=note-other
    inv=ob.matrix_world.inverted()
    for i in verts:
        v=ob.matrix_world @ ob.data.vertices[i].co
        v.y*=1.9; v.z=.07+(v.z-.07)*1.9
        ob.data.vertices[i].co=inv @ v
    found+=len(verts)
if not found:raise RuntimeError('The original board note was not found')
bpy.ops.object.select_all(action='DESELECT')
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
for o in meshes:o.select_set(True)
bpy.context.view_layer.objects.active=meshes[0];bpy.ops.object.join();o=bpy.context.object;o.name='SM_F10_NoticeBoard'
bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
out=root/'models';out.mkdir(exist_ok=True)
bpy.ops.export_scene.fbx(filepath=str(out/'SM_F10_NoticeBoard.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',add_leaf_bones=False)
print('F10_BOARD_VERTICES',found)
