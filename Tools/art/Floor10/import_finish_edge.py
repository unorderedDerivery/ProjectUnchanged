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
    task=unreal.AssetImportTask();task.filename=str(root/'SM_F10_FinishEdge.fbx');task.destination_path=dest+'/Meshes'
    task.destination_name='SM_F10_FinishEdge';task.automated=True;task.save=True;task.replace_existing=False;task.options=ui;task.factory=unreal.FbxFactory()
    tools.import_asset_tasks([task]);mesh=lib.load_asset(dest+'/Meshes/SM_F10_FinishEdge')
    if not mesh:raise RuntimeError('Finish edge import failed')
    material=lib.load_asset(dest+'/Materials/M_F10_PlugPale')
    if not material:raise RuntimeError('Finish edge material missing')
    mesh.set_material(0,material);lib.save_loaded_asset(mesh);unreal.log('F10_FINISH_EDGE_OK')
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
