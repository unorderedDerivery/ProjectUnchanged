import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04');D='/Game/Unchanged/Art/Floor04';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
try:
 old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
 try:
  unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
  t=unreal.AssetImportTask();t.filename=str(O/'fbx/SM_F4_LiftSeal.fbx');t.destination_path=D+'/Meshes';t.destination_name='SM_F4_LiftSeal';t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.import_uniform_scale=1;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=False;t.options=ui;tools.import_asset_tasks([t])
  mesh=lib.load_asset(D+'/Meshes/SM_F4_LiftSeal');assert mesh
  for i,slot in enumerate(mesh.static_materials):
   name=str(slot.get_editor_property('imported_material_slot_name')).split('.')[0];mat=lib.load_asset(D+'/Materials/'+name);assert mat,name;mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh);(O/'seal_uv_reimport.json').write_text(json.dumps({'success':True,'slots':len(mesh.static_materials)},indent=2));unreal.log('FLOOR4_SEAL_UV_REIMPORT_OK')
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
except Exception:(O/'seal_uv_reimport_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
