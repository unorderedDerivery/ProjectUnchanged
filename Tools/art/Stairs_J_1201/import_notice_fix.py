from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir())/'Tools/art/Stairs_J_1201'
dest='/Game/Unchanged/Art/Stairs'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;edit=unreal.MaterialEditingLibrary
task=unreal.AssetImportTask();task.filename=str(root/'T_Stair_Notice5.png');task.destination_path=dest+'/Textures';task.destination_name='T_Stair_Notice5';task.automated=True;task.replace_existing=True;task.save=True
tools.import_asset_tasks([task]);texture=lib.load_asset(dest+'/Textures/T_Stair_Notice5')
if not texture:raise RuntimeError('notice texture was not imported')
texture.set_editor_property('srgb',True);texture.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);texture.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP);texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
assert lib.save_loaded_asset(texture)
path=dest+'/Materials/M_Stair_Notice5'
mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_Stair_Notice5',dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
edit.delete_all_material_expressions(mat);mat.set_editor_property('two_sided',True)
sample=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-400,0);sample.texture=texture;edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.95),(unreal.MaterialProperty.MP_SPECULAR,.05)]:
 n=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-350,200);n.r=value;edit.connect_material_property(n,'',prop)
edit.recompile_material(mat);assert lib.save_loaded_asset(mat)

# These are used by ISM components. Saving the usage flag prevents missing
# materials outside the editor and removes the Map Check warnings at source.
usage=unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
for name in ['M_Stair_Steel','M_Stair_NosingDark','M_Stair_Underside']:
 m=lib.load_asset(dest+'/Materials/'+name)
 if not m:raise RuntimeError('Missing stair material '+name)
 edit.set_material_usage(m,usage)
 edit.recompile_material(m)
 if not lib.save_loaded_asset(m):raise RuntimeError('Could not save '+name)
 if not m.get_editor_property('used_with_instanced_static_meshes'):raise RuntimeError('ISM usage not set on '+name)
 unreal.log('STAIR_ISM_FIXED '+name)
unreal.log('STAIR_NOTICE_IMPORTED '+path)
