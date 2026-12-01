import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/models';dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.convert_scene=True;ui.static_mesh_import_data.convert_scene_unit=True
ui.static_mesh_import_data.auto_generate_collision=False;ui.static_mesh_import_data.generate_lightmap_u_vs=False
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
try:
    task=unreal.AssetImportTask();task.filename=str(root/'SM_F10_NoticeBoard.fbx');task.destination_path=dest+'/Meshes'
    task.destination_name='SM_F10_NoticeBoard';task.automated=True;task.save=True;task.replace_existing=False;task.options=ui;task.factory=unreal.FbxFactory()
    tools.import_asset_tasks([task]);mesh=lib.load_asset(dest+'/Meshes/SM_F10_NoticeBoard')
    if not mesh:raise RuntimeError('Board import failed')
    for i,slot in enumerate(mesh.static_materials):
        name=str(slot.get_editor_property('imported_material_slot_name'))
        folder='Floor03' if name.startswith('M_F3_') else 'Floor02'
        material=lib.load_asset('/Game/Unchanged/Art/'+folder+'/Materials/'+name)
        if not material:raise RuntimeError('Missing board material '+name)
        mesh.set_material(i,material)
    lib.save_loaded_asset(mesh);unreal.log('F10_BOARD_IMPORT_OK')
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
