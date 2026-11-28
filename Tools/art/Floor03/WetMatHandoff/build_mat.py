import bpy,json,math
from pathlib import Path
O=Path(__file__).resolve().parent
src=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor03/Floor03_Details.blend')
bpy.ops.wm.open_mainfile(filepath=str(src))
matobj=bpy.data.objects['SM_F3_Mat']
for o in list(bpy.data.objects):
 if o!=matobj:bpy.data.objects.remove(o,do_unlink=True)
matobj.name='SM_DoorMat';matobj.data.materials.clear()
def material(kind):
 m=bpy.data.materials.new('M_DoorMat_'+kind);m.use_nodes=True;n=m.node_tree.nodes;l=m.node_tree.links;bs=n.get('Principled BSDF')
 col=n.new('ShaderNodeTexImage');col.image=bpy.data.images.load(str(O/f'T_DoorMat_{kind}_BaseColor.png'),check_existing=True);l.new(col.outputs['Color'],bs.inputs['Base Color'])
 orm=n.new('ShaderNodeTexImage');orm.image=bpy.data.images.load(str(O/f'T_DoorMat_{kind}_ORM.png'),check_existing=True);orm.image.colorspace_settings.name='Non-Color'
 sep=n.new('ShaderNodeSeparateColor');l.new(orm.outputs['Color'],sep.inputs['Color']);l.new(sep.outputs['Green'],bs.inputs['Roughness'])
 tex=n.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(O/'T_DoorMat_Normal_DirectX.png'),check_existing=True);tex.image.colorspace_settings.name='Non-Color'
 # Blender displays the DirectX map after flipping G back to OpenGL.
 split=n.new('ShaderNodeSeparateColor');inv=n.new('ShaderNodeMath');inv.operation='SUBTRACT';inv.inputs[0].default_value=1;comb=n.new('ShaderNodeCombineColor')
 l.new(tex.outputs['Color'],split.inputs[0]);l.new(split.outputs['Red'],comb.inputs['Red']);l.new(split.outputs['Green'],inv.inputs[1]);l.new(inv.outputs[0],comb.inputs['Green']);l.new(split.outputs['Blue'],comb.inputs['Blue'])
 norm=n.new('ShaderNodeNormalMap');norm.inputs['Strength'].default_value=.35;l.new(comb.outputs[0],norm.inputs['Color']);l.new(norm.outputs['Normal'],bs.inputs['Normal'])
 return m
dry=material('Dry');dry.use_fake_user=True;wet=material('Wet');matobj.data.materials.append(wet)
bpy.context.view_layer.objects.active=matobj
bpy.ops.object.select_all(action='DESELECT');matobj.select_set(True)
bpy.ops.export_scene.fbx(filepath=str(O/'SM_DoorMat.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False,path_mode='AUTO')
info={'dimensions_cm':[round(v*100,2) for v in matobj.dimensions],'origin_m':list(matobj.location),'vertices':len(matobj.data.vertices),'triangles':sum(len(p.vertices)-2 for p in matobj.data.polygons),'uv_layers':len(matobj.data.uv_layers),'material_slots':[m.name for m in matobj.data.materials]}
assert all(abs(a-b)<.02 for a,b in zip(info['dimensions_cm'],[70,100,1.2])),info
assert info['triangles']<3000 and info['uv_layers']==1
(O/'mesh_info.json').write_text(json.dumps(info,indent=2))
# Save a compact source file with both swappable materials and paths relative
# to its new location, without touching the original project file.
for old in list(bpy.data.materials):
 if old not in (dry,wet):bpy.data.materials.remove(old)
for img in list(bpy.data.images):
 if img.users==0:bpy.data.images.remove(img)
bpy.ops.wm.save_as_mainfile(filepath=str(O/'DoorMat_Source.blend'),relative_remap=False)
for img in bpy.data.images:
 if img.source=='FILE' and img.filepath:img.filepath='//'+Path(img.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(O/'DoorMat_Source.blend'),relative_remap=False)
print('DOORMAT_VALIDATION '+json.dumps(info))
