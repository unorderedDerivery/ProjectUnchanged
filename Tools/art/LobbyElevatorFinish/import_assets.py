import unreal,json,traceback,shutil
from pathlib import Path
O=Path(__file__).resolve().parent
(O/'backup').mkdir(exist_ok=True)
D='/Game/Unchanged/Art/LobbyC'
lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 specs={
  'LiftFloor_E':([.22,.225,.21],.64,0),
  'LiftCallSteel_E':([.29,.305,.29],.42,.8),
  'LiftCallFace_E':([.075,.083,.078],.46,.15),
  'LiftCallGlass_E':([.009,.014,.012],.29,.1),
  'LiftCallGlow_E':([.36,.30,.20],.5,0),
  'LiftCallMark_E':([.59,.61,.56],.5,.4),
 }
 def const(mat,value,x,y):
  n=ml.create_material_expression(mat,unreal.MaterialExpressionConstant,x,y);n.r=value;return n
 for key,(color,rough,metal) in specs.items():
  name='M_Lobby_'+key;path=D+'/Materials/'+name
  mat=unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
  ml.delete_all_material_expressions(mat)
  base=ml.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,0);base.constant=unreal.LinearColor(*color,1)
  ml.connect_material_property(base,'',unreal.MaterialProperty.MP_BASE_COLOR)
  ml.connect_material_property(const(mat,rough,-200,150),'',unreal.MaterialProperty.MP_ROUGHNESS)
  ml.connect_material_property(const(mat,metal,-200,250),'',unreal.MaterialProperty.MP_METALLIC)
  if key=='LiftFloor_E':
   uv=ml.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate,-900,0)
   tex=ml.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-650,0)
   task=unreal.AssetImportTask();task.filename=str(O/'T_LiftFloor_E.png');task.destination_path=D+'/Textures';task.automated=True;task.replace_existing=True;task.save=True
   tools.import_asset_tasks([task]);tex.texture=unreal.load_asset(task.imported_object_paths[0])
   ml.connect_material_expressions(uv,'',tex,'UVs');ml.connect_material_property(tex,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
  if key=='LiftCallGlow_E':
   called=ml.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-600,350);called.set_editor_property('parameter_name','Called');called.set_editor_property('default_value',0)
   glow=ml.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-600,500);glow.constant=unreal.LinearColor(2.2,.95,.20,1)
   mul=ml.create_material_expression(mat,unreal.MaterialExpressionMultiply,-300,400)
   ml.connect_material_expressions(called,'',mul,'A');ml.connect_material_expressions(glow,'',mul,'B');ml.connect_material_property(mul,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
  ml.recompile_material(mat);lib.save_loaded_asset(mat)
 results=[]
 for item in json.loads((O/'manifest.json').read_text()):
  name=item['name']
  if name=='SM_LiftCar_D':
   original=Path(unreal.Paths.project_content_dir())/'Unchanged/Art/LobbyC/Meshes/SM_LiftCar_D.uasset'
   backup=O/'backup/SM_LiftCar_D.uasset'
   if not backup.exists():shutil.copy2(original,backup)
  t=unreal.AssetImportTask();t.filename=str(O/'fbx'/f'{name}.fbx');t.destination_path=D+'/Meshes';t.destination_name=name
  t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.save=False;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
  ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  ui.set_editor_property('reset_to_fbx_on_material_conflict',True)
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1
  imp.set_editor_property('reorder_material_to_fbx_order',True);imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True;t.options=ui
  tools.import_asset_tasks([t]);mesh=unreal.load_asset(D+'/Meshes/'+name);assert mesh,name
  for i,slot in enumerate(mesh.get_editor_property('static_materials')):
   mat=unreal.load_asset(D+'/Materials/'+str(slot.material_slot_name));assert mat,(name,str(slot.material_slot_name));mesh.set_material(i,mat)
  lib.save_loaded_asset(mesh)
  box=mesh.get_bounding_box();size=box.max-box.min
  actual=[size.x,size.y,size.z];assert all(abs(a-b)<.2 for a,b in zip(actual,item['bounds_cm'])),(name,actual)
  results.append(dict(name=name,bounds_cm=actual,materials=[str(m.material_slot_name) for m in mesh.get_editor_property('static_materials')]))
 (O/'import_result.json').write_text(json.dumps(results,indent=2));result=results
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
