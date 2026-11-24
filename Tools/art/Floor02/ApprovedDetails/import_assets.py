import unreal,json
from pathlib import Path
O=Path(__file__).resolve().parent;D='/Game/Unchanged/Art/Floor02'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
task=unreal.AssetImportTask();task.filename=str(O/'T_F2_DirectoryApproved.png');task.destination_path=D+'/Textures';task.destination_name='T_F2_DirectoryApproved';task.automated=True;task.replace_existing=True;task.save=True
tools.import_asset_tasks([task]);texture=unreal.load_asset(D+'/Textures/T_F2_DirectoryApproved');assert texture
texture.set_editor_property('srgb',True);assert lib.save_loaded_asset(texture)
for spec in json.loads((O/'materials.json').read_text()):
 name=spec['name'];m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 ml.delete_all_material_expressions(m)
 if name=='M_F2_Directory':
  c=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-300,0);c.texture=texture
  ml.connect_material_property(c,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
 else:
  c=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-300,0);c.constant=unreal.LinearColor(*spec['color'],1)
  ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,spec['roughness']),(unreal.MaterialProperty.MP_METALLIC,spec['metallic'])]:
  c=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-300,200);c.r=value;ml.connect_material_property(c,'',prop)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 result=[]
 for item in json.loads((O/'manifest.json').read_text())['assets']:
  existing=unreal.load_asset(D+'/Meshes/'+item['name'])
  if existing:
   # UE reimport keeps the existing asset's FBX options, even with task replacement enabled.
   prior=existing.get_editor_property('asset_import_data')
   prior.set_editor_property('convert_scene_unit',True)
   prior.set_editor_property('import_uniform_scale',1.0)
  task=unreal.AssetImportTask();task.filename=str(O/'fbx'/(item['name']+'.fbx'));task.destination_path=D+'/Meshes';task.destination_name=item['name'];task.automated=True;task.replace_existing=True;task.replace_existing_settings=True;task.save=False;task.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  ui.set_editor_property('reset_to_fbx_on_material_conflict',True)
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1.;imp.reorder_material_to_fbx_order=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True
  task.options=ui;tools.import_asset_tasks([task]);mesh=unreal.load_asset(D+'/Meshes/'+item['name']);assert mesh
  for i,s in enumerate(mesh.static_materials):
   mat=unreal.load_asset(D+'/Materials/'+str(s.material_slot_name));assert mat;mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh)
  b=mesh.get_bounding_box();size=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.2 for a,b in zip(size,item['bounds_cm'])),(item['name'],size)
  result.append(dict(name=item['name'],bounds_cm=size,materials=[str(s.material_slot_name) for s in mesh.static_materials]))
 (O/'import_result.json').write_text(json.dumps(result,indent=2))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
