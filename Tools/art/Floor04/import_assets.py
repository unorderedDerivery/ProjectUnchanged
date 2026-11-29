import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04'); D='/Game/Unchanged/Art/Floor04'
lib=unreal.EditorAssetLibrary;at=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
try:
 t=unreal.AssetImportTask();t.filename=str(O/'textures/T_F4_DamagedPlaster.png');t.destination_path=D+'/Textures';t.destination_name='T_F4_DamagedPlaster';t.automated=True;t.replace_existing=True;t.save=True;at.import_asset_tasks([t]);tex=lib.load_asset(D+'/Textures/T_F4_DamagedPlaster');assert tex
 def new(name):
  path=D+'/Materials/'+name;m=lib.load_asset(path) if lib.does_asset_exist(path) else at.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);return m
 def inp(n):
  x=unreal.CustomInput();x.set_editor_property('input_name',n);return x
 def scalar(m,prop,value):
  c=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-400,400);c.r=value;ml.connect_material_property(c,'',prop)
 def surface(name,wall):
  m=new(name)
  p=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-900,0);n=ml.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-900,200)
  u=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-650,0);u.set_editor_property('inputs',[inp('P'),inp('N')]);u.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT2)
  u.set_editor_property('code','float2 q=abs(N.z)>.7?P.xy:(abs(N.x)>abs(N.y)?P.yz:P.xz); return frac(q/400.0);')
  ml.connect_material_expressions(p,'',u,'P');ml.connect_material_expressions(n,'',u,'N')
  sample=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-400,0);sample.texture=tex;ml.connect_material_expressions(u,'',sample,'UVs')
  c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-100,0);c.set_editor_property('inputs',[inp('C'),inp('P')]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
  c.set_editor_property('code',('float z=fmod(P.z+0.01,340.0); float upper=step(105.0,z); return C*lerp(float3(.38,.47,.39),float3(.82,.80,.74),upper);' if wall else 'return C*float3(.67,.67,.62);'))
  ml.connect_material_expressions(sample,'RGB',c,'C');ml.connect_material_expressions(p,'',c,'P');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR);scalar(m,unreal.MaterialProperty.MP_ROUGHNESS,.9);scalar(m,unreal.MaterialProperty.MP_SPECULAR,.2);ml.recompile_material(m);assert lib.save_loaded_asset(m)
  return m
 surface('M_F4_Wall',True);surface('M_F4_Ceiling',False)
 m=new('M_F4_GuideHousing');c=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0);c.constant=unreal.LinearColor(.12,.115,.10,1);ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR);scalar(m,unreal.MaterialProperty.MP_METALLIC,.35);scalar(m,unreal.MaterialProperty.MP_ROUGHNESS,.72);ml.recompile_material(m);assert lib.save_loaded_asset(m)
 old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
 try:
  unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
  t=unreal.AssetImportTask();t.filename=str(O/'fbx/SM_F4_LowGuide.fbx');t.destination_path=D+'/Meshes';t.destination_name='SM_F4_LowGuide';t.automated=True;t.replace_existing=True;t.save=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  data=ui.static_mesh_import_data;data.combine_meshes=True;data.convert_scene=True;data.convert_scene_unit=True;data.auto_generate_collision=False;data.generate_lightmap_u_vs=False;t.options=ui;at.import_asset_tasks([t])
  mesh=lib.load_asset(D+'/Meshes/SM_F4_LowGuide');assert mesh
  for i,slot in enumerate(mesh.static_materials):
   name=str(slot.get_editor_property('imported_material_slot_name')); material=lib.load_asset(D+'/Materials/M_F4_GuideHousing') if 'Housing' in name else lib.load_asset('/Game/Unchanged/Art/Floor03/Materials/M_F3_Tube') if 'Glass' in name else None
   assert material,(i,name);mesh.set_material(i,material)
  assert lib.save_loaded_asset(mesh);b=mesh.get_bounding_box();bounds=[round(b.max.x-b.min.x,2),round(b.max.y-b.min.y,2),round(b.max.z-b.min.z,2)]
  assert sorted(abs(x-y) for x,y in zip(sorted(bounds),sorted([2.3,18,9])))[-1] < 1.0,bounds
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
 (O/'import_result.json').write_text(json.dumps({'success':True,'bounds_cm':bounds,'slots':[str(s.get_editor_property('imported_material_slot_name')) for s in mesh.static_materials]},indent=2));unreal.log('FLOOR4_ASSETS_IMPORTED')
except Exception:(O/'import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
