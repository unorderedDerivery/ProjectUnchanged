import unreal,json
from pathlib import Path
O=Path(__file__).parent;D='/Game/Unchanged/Art/SharedProps/Meshes';lib=unreal.EditorAssetLibrary;at=unreal.AssetToolsHelpers.get_asset_tools()
assert not unreal.EditorLevelLibrary.get_game_world()
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX');out=[]
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 for row in json.loads((O/'shoe_manifest.json').read_text())['assets']:
  t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(row['name']+'.fbx'));t.destination_path=D;t.destination_name=row['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.import_uniform_scale=1.;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True;t.options=ui
  at.import_asset_tasks([t]);mesh=unreal.load_asset(D+'/'+row['name']);assert mesh;mat=unreal.load_asset(row['material']);assert mat;mesh.set_material(0,mat);assert lib.save_loaded_asset(mesh)
  b=mesh.get_bounding_box();dims=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.1 for a,b in zip(dims,row['bounds_cm'])),dims
  out.append({'asset':mesh.get_path_name(),'bounds_cm':dims,'material':mat.get_path_name()})
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
(O/'shoe_import_result.json').write_text(json.dumps(out,indent=2));result=out
