"""Thin 22 x 28 cm sheets, +X face, centred at the authored note position."""
import bpy,json
from pathlib import Path
O=Path(__file__).resolve().parent
(O/'fbx').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC'
manifest=[]
for n in (1,2,3):
    mat=bpy.data.materials.new(f'M_F2_Note_N{n}');mat.use_nodes=True
    bsdf=mat.node_tree.nodes.get('Principled BSDF');bsdf.inputs['Roughness'].default_value=.95
    tex=mat.node_tree.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(O/'textures'/f'T_F2_Note_N{n}.png'));tex.image.pack()
    mat.node_tree.links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
    # Printed paper sits 0.4 mm off its wall; its original aiming box stays unchanged.
    vs=[(.0004,-.11,-.14),(.0004,.11,-.14),(.0004,.11,.14),(.0004,-.11,.14)]
    mesh=bpy.data.meshes.new('PrintedSheet');mesh.from_pydata(vs,[],[(0,1,2),(0,2,3)]);mesh.update()
    uv=mesh.uv_layers.new(name='UVMap')
    coords=[(0,0),(1,0),(1,1),(0,1)]
    for loop in mesh.loops:uv.data[loop.index].uv=coords[loop.vertex_index]
    obj=bpy.data.objects.new(f'SM_F2_Note_N{n}',mesh);bpy.context.collection.objects.link(obj);obj.data.materials.append(mat)
    bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/f'{obj.name}.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
    manifest.append({'name':obj.name,'material':mat.name,'texture':f'T_F2_Note_N{n}'})
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor02_PrintedNotes.blend'))
(O/'manifest.json').write_text(json.dumps(manifest,indent=2))
