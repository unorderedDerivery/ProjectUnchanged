import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Documents/Codex/2026-10-28/a/floor3_1125/wayfinding');D='/Game/Unchanged/Art/Floor03'
lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
try:
 specs={'M_F3Guide_Enamel':((.19,.23,.19),.55,.35,0),'M_F3Guide_Phosphor':((.42,.53,.32),.65,0,.45),'M_F3Guide_Aluminum':((.29,.30,.28),.45,.7,0),'M_F3Guide_White':((.43,.43,.38),.65,0,0),'M_F3Guide_Lens':((.7,.72,.6),.4,0,.06),'M_F3Guide_Red':((.35,.015,.012),.35,0,.12)}
 for name,(color,rough,metal,glow) in specs.items():
  path=D+'/Materials/'+name
  assert not lib.does_asset_exist(path),'Already exists: '+path
  m=tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
  if 'Phosphor' in name:m.set_editor_property('two_sided',True)
  c=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-500,0);c.constant=unreal.LinearColor(*color,1);ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
  for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_METALLIC,metal)]:
   n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-450,200);n.r=value;ml.connect_material_property(n,'',prop)
  if glow:
   g=ml.create_material_expression(m,unreal.MaterialExpressionMultiply,-200,0);v=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-450,350);v.r=glow;ml.connect_material_expressions(c,'',g,'A');ml.connect_material_expressions(v,'',g,'B');ml.connect_material_property(g,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
  ml.recompile_material(m);assert lib.save_loaded_asset(m)
 old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
 try:
  unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
  result=[]
  for item in json.loads((O/'manifest.json').read_text()):
   name=item['name'];path=D+'/Meshes/'+name;assert not lib.does_asset_exist(path),'Already exists: '+path
   t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(name+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=name;t.automated=True;t.replace_existing=False;t.factory=unreal.FbxFactory()
   ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
   imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.import_uniform_scale=1;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=False;t.options=ui
   tools.import_asset_tasks([t]);mesh=lib.load_asset(path);assert mesh,path
   for i,slot in enumerate(mesh.static_materials):
    matname=str(slot.get_editor_property('imported_material_slot_name')).split('.')[0];m=lib.load_asset(D+'/Materials/'+matname);assert m,matname;mesh.set_material(i,m)
   b=mesh.get_bounding_box();bounds=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.25 for a,b in zip(bounds,item['bounds_cm'])),(name,bounds,item['bounds_cm']);assert lib.save_loaded_asset(mesh)
   result.append({'name':name,'bounds':bounds,'materials':[str(s.get_editor_property('imported_material_slot_name')) for s in mesh.static_materials]})
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
 (O/'import_result.json').write_text(json.dumps({'success':True,'meshes':result},indent=2))
except Exception:
 (O/'import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
