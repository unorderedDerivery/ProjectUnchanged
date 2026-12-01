import bpy, os
from pathlib import Path
root=Path(__file__).resolve().parent
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
def mat(name,rgb):
    m=bpy.data.materials.new(name); m.diffuse_color=(*rgb,1); return m
frame=mat('M_F10_PanelFrame',(.45,.47,.46)); lens=mat('M_F10_PanelDiffuser',(.8,.83,.84))
def box(name,at,size,m):
    bpy.ops.mesh.primitive_cube_add(size=1,location=at); o=bpy.context.object; o.name=name; o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); o.data.materials.append(m)
    b=o.modifiers.new('Small rounded edge','BEVEL'); b.width=.002; b.segments=2
    bpy.context.view_layer.objects.active=o; bpy.ops.object.modifier_apply(modifier=b.name)
    return o
parts=[]
# Ceiling contact is z=0, the diffuser faces down into the hallway.
for x in (-.291,.291): parts.append(box('Aluminum side',(x,0,-.02),(.018,.6,.04),frame))
for y in (-.291,.291): parts.append(box('Aluminum end',(0,y,-.02),(.564,.018,.04),frame))
parts.append(box('Light diffuser',(0,0,-.033),(.564,.564,.009),lens))
bpy.ops.object.select_all(action='DESELECT')
for o in parts:o.select_set(True)
bpy.context.view_layer.objects.active=parts[0]; bpy.ops.object.join(); ob=bpy.context.object; ob.name='SM_F10_CeilingPanel'
bpy.context.scene.cursor.location=(0,0,0); bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
out=root/'models'; out.mkdir(exist_ok=True)
bpy.ops.export_scene.fbx(filepath=str(out/'SM_F10_CeilingPanel.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',add_leaf_bones=False)
ob.data.calc_loop_triangles(); print('F10_PANEL_TRIANGLES',len(ob.data.loop_triangles))
