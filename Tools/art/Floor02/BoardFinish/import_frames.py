import unreal,json
from pathlib import Path
O=Path(__file__).resolve().parent;D='/Game/Unchanged/Art/Floor02';tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
textures={}
for name in ['PostingRules','PostingService','PostingManagement']:
 t=unreal.AssetImportTask();t.filename=str(O/'textures'/('T_F2_'+name+'.png'));t.destination_path=D+'/Textures';t.destination_name='T_F2_'+name;t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);textures[name]=unreal.load_asset(D+'/Textures/T_F2_'+name);assert textures[name]
 textures[name].set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON);textures[name].set_editor_property('srgb',True);lib.save_loaded_asset(textures[name])
for spec in json.loads((O/'materials.json').read_text()):
 if spec['reuse']:continue
 name=spec['name'];m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
 if name.startswith('M_F2_Posting'):
  n=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-320,0);n.texture=textures[name[5:]];ml.connect_material_property(n,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
 elif name=='M_F2_BoardFelt':
  wp=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-600,0)
  n=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-250,0);i=unreal.CustomInput();i.set_editor_property('input_name','P');n.set_editor_property('inputs',[i]);n.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
  n.set_editor_property('code','''float2 u=float2(P.x,P.z);float2 t=u*18.0;float aa=1-saturate(max(fwidth(t.x),fwidth(t.y))*.85);float weave=sin(t.x*6.283185)*sin(t.y*6.283185);float grain=sin(u.x*17.31+sin(u.y*8.91))*sin(u.y*19.23);return float3(.065,.085,.066)*(1+.085*weave*aa+.045*grain);''')
  ml.connect_material_expressions(wp,'',n,'P');ml.connect_material_property(n,'',unreal.MaterialProperty.MP_BASE_COLOR)
 else:
  n=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-300,0);n.constant=unreal.LinearColor(*spec['color'],1);ml.connect_material_property(n,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,spec['roughness']),(unreal.MaterialProperty.MP_METALLIC,spec['metallic'])]:
  n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-300,180);n.r=value;ml.connect_material_property(n,'',prop)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0');result=[]
 for item in json.loads((O/'manifest.json').read_text())['assets']:
  existing=unreal.load_asset(D+'/Meshes/'+item['name'])
  if existing:
   data=existing.get_editor_property('asset_import_data');data.convert_scene_unit=True;data.import_uniform_scale=1.
  t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(item['name']+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=item['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False;ui.reset_to_fbx_on_material_conflict=True
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1.;imp.reorder_material_to_fbx_order=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True;t.options=ui
  tools.import_asset_tasks([t]);mesh=unreal.load_asset(D+'/Meshes/'+item['name']);assert mesh
  # Reimport may retain retired material slots; assign by imported slot name.
  for i,slot in enumerate(mesh.static_materials):
   name=str(slot.get_editor_property('imported_material_slot_name')) or str(slot.material_slot_name)
   mat=unreal.load_asset(D+'/Materials/'+name);assert mat,(item['name'],i,name);mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh);b=mesh.get_bounding_box();bounds=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.2 for a,b in zip(bounds,item['bounds_cm'])),(item['name'],bounds,item['bounds_cm'])
  result.append({'mesh':mesh.get_path_name(),'bounds_cm':bounds,'slots':[str(s.get_editor_property('imported_material_slot_name')) for s in mesh.static_materials]})
 (O/'import_result.json').write_text(json.dumps(result,indent=2))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
