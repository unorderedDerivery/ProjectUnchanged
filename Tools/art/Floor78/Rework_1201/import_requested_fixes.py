import os,json,unreal
root=os.path.join(unreal.Paths.project_dir(),'Tools','art','Floor78','Rework_1201')
dest='/Game/Unchanged/Art/Floor78';lib=unreal.EditorAssetLibrary
at=unreal.AssetToolsHelpers.get_asset_tools();edit=unreal.MaterialEditingLibrary
# These existing materials are used by the corridor's instanced fittings.
for name in ['M_F78_AgedMetal','M_F78_DarkFittings','M_F78_CableRubber','M_F78_Diffuser']:
 m=lib.load_asset(dest+'/Materials/'+name)
 if not m:raise RuntimeError('Existing fitting material missing: '+name)
 usage=unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
 if not edit.has_material_usage(m,usage):
  edit.set_material_usage(m,usage);edit.recompile_material(m);lib.save_loaded_asset(m)
spec={'M_F78_AlarmRedV2':((.48,.012,.008),0,.88,(.055,.0005,.0003)),
      'M_F78_LiftSteelV2':((.24,.255,.25),.63,.68,None),
      'M_F78_SheetMetalV2':((.19,.20,.19),.62,.78,None),
      'M_F78_SheetRustV2':((.21,.115,.072),.25,.87,None)}
for name,(color,metal,rough,emissive) in spec.items():
 path=dest+'/Materials/'+name
 if lib.does_asset_exist(path):continue
 m=at.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 for prop,value in [(unreal.MaterialProperty.MP_BASE_COLOR,color),(unreal.MaterialProperty.MP_EMISSIVE_COLOR,emissive)]:
  if value is None:continue
  c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-500,0);c.constant=unreal.LinearColor(*value,1)
  edit.connect_material_property(c,'',prop)
 for prop,value in [(unreal.MaterialProperty.MP_METALLIC,metal),(unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_SPECULAR,.15)]:
  c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,250);c.r=value;edit.connect_material_property(c,'',prop)
 edit.recompile_material(m)
 if not lib.save_loaded_asset(m):raise RuntimeError('Cannot save '+path)

names=['SM_F78_LiftFrame_V2','SM_F78_AlarmBellBlue_V2','SM_F78_SodiumWallLamp_V2','SM_F78_MaterialPile_V2']
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
result={}
try:
 for name in names:
  target=dest+'/Meshes/'+name+'_UE'
  if lib.does_asset_exist(target):mesh=lib.load_asset(target)
  else:
   ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
   ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
   data=ui.static_mesh_import_data;data.combine_meshes=True;data.convert_scene=True;data.convert_scene_unit=True;data.auto_generate_collision=False;data.generate_lightmap_u_vs=False;data.import_uniform_scale=1.0
   t=unreal.AssetImportTask();t.filename=os.path.join(root,'models',name+'.fbx');t.destination_path=dest+'/Meshes';t.destination_name=name+'_UE';t.automated=True;t.replace_existing=False;t.save=True;t.options=ui;t.factory=unreal.FbxFactory()
   at.import_asset_tasks([t]);mesh=lib.load_asset(target)
  if not mesh:raise RuntimeError('Mesh missing '+target)
  slots=[]
  for i,slot in enumerate(mesh.static_materials):
   slotname=str(slot.get_editor_property('imported_material_slot_name'));mat=lib.load_asset(dest+'/Materials/'+slotname)
   if not mat:raise RuntimeError('Material missing: '+slotname)
   mesh.set_material(i,mat);slots.append(slotname)
  lib.save_loaded_asset(mesh);b=mesh.get_bounding_box()
  result[name]={'bounds_cm':[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z],'slots':slots}
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
with open(os.path.join(root,'import_result.json'),'w',encoding='utf-8') as f:json.dump(result,f,indent=2)
unreal.log('F78_REWORK_1201_OK '+str(result))
