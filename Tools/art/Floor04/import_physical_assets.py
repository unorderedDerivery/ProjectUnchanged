import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04');D='/Game/Unchanged/Art/Floor04';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
try:
 colors={'M_F4_ChipLight':(.61,.58,.49),'M_F4_ChipGreen':(.22,.27,.20),'M_F4_ChipPlaster':(.35,.33,.29),'M_F4_TapeYellow':(.53,.37,.05),'M_F4_TapeDark':(.048,.044,.033),'M_F4_SealPaper':(.59,.56,.49),'M_F4_SealInk':(.13,.13,.11)}
 for name,rgb in colors.items():
  path=D+'/Materials/'+name;m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);m.set_editor_property('two_sided',True)
  c=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0);c.constant=unreal.LinearColor(*rgb,1);ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
  for prop,val in [(unreal.MaterialProperty.MP_ROUGHNESS,.88),(unreal.MaterialProperty.MP_SPECULAR,.12)]:
   n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-400,250);n.r=val;ml.connect_material_property(n,'',prop)
  ml.recompile_material(m);assert lib.save_loaded_asset(m)
 items=json.loads((O/'physical_damage_manifest.json').read_text())+json.loads((O/'elevator_damage_manifest.json').read_text());old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX');result=[]
 try:
  unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
  for item in items:
   t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(item['name']+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=item['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
   ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
   imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.import_uniform_scale=1;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=False;t.options=ui;tools.import_asset_tasks([t])
   mesh=lib.load_asset(D+'/Meshes/'+item['name']);assert mesh,item['name']
   for i,slot in enumerate(mesh.static_materials):
    name=str(slot.get_editor_property('imported_material_slot_name')).split('.')[0];folder='Floor04' if name.startswith('M_F4_') else 'Floor02' if name.startswith('M_F2_') else 'LobbyC';mat=lib.load_asset('/Game/Unchanged/Art/'+folder+'/Materials/'+name);assert mat,(item['name'],name);mesh.set_material(i,mat)
   assert lib.save_loaded_asset(mesh);b=mesh.get_bounding_box();bounds=[round(b.max.x-b.min.x,2),round(b.max.y-b.min.y,2),round(b.max.z-b.min.z,2)];assert all(abs(a-b)<.25 for a,b in zip(bounds,item['bounds_cm'])),(item['name'],bounds,item['bounds_cm']);result.append({'name':item['name'],'bounds_cm':bounds,'slots':len(mesh.static_materials)})
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
 (O/'physical_assets_import.json').write_text(json.dumps(result,indent=2));unreal.log('FLOOR4_PHYSICAL_ASSETS_IMPORTED')
except Exception:(O/'physical_assets_import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
