import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/models'; dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools();edit=unreal.MaterialEditingLibrary
path=dest+'/Materials/M_F10_Cord'
exists=lib.does_asset_exist(path)
m=lib.load_asset(path) if exists else tools.create_asset('M_F10_Cord',dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
if not exists:
    c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0);c.constant=unreal.LinearColor(.14,.145,.135,1)
    edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,200);rough.r=.78
    edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS);edit.recompile_material(m);lib.save_loaded_asset(m)
ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.convert_scene=True;ui.static_mesh_import_data.convert_scene_unit=True
ui.static_mesh_import_data.auto_generate_collision=False;ui.static_mesh_import_data.generate_lightmap_u_vs=False
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
try:
    for name in ('SM_LampCable','SM_LampCableLoose'):
        task=unreal.AssetImportTask();task.filename=str(root/(name+'.fbx'));task.destination_path=dest+'/Meshes'
        task.destination_name=name;task.automated=True;task.save=True;task.replace_existing=True;task.options=ui;task.factory=unreal.FbxFactory()
        tools.import_asset_tasks([task]);mesh=lib.load_asset(dest+'/Meshes/'+name)
        if not mesh:raise RuntimeError('Cable import failed '+name)
        for i,slot in enumerate(mesh.static_materials):
            material=lib.load_asset(dest+'/Materials/'+str(slot.get_editor_property('imported_material_slot_name')))
            if not material:raise RuntimeError('Missing material '+name)
            mesh.set_material(i,material)
        lib.save_loaded_asset(mesh);unreal.log('F10_CABLE_IMPORT_OK '+name)
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
