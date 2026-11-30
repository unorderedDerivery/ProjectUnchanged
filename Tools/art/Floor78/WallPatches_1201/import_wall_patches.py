import unreal,os,json,traceback
root=os.path.join(unreal.Paths.project_dir(),'Tools','art','Floor78','WallPatches_1201');dest='/Game/Unchanged/Art/Floor78';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
try:
 mats={n:lib.load_asset(dest+'/Materials/'+n) for n in ['M_F78_WornWood','M_F78_Door_Rust_V2','M_F78_NailSilver']}
 if not all(mats.values()):raise RuntimeError('Missing existing finish materials')
 old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX');unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 report={}
 try:
  for name in ['SM_F78_WallPlywoodPatch','SM_F78_WallCorrugatedPatch']:
   path=dest+'/Meshes/'+name+'_UE'
   if lib.does_asset_exist(path):raise RuntimeError('Refusing to overwrite '+path)
   ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
   ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
   d=ui.static_mesh_import_data;d.combine_meshes=True;d.convert_scene=True;d.convert_scene_unit=True;d.auto_generate_collision=False
   t=unreal.AssetImportTask();t.filename=os.path.join(root,'models',name+'.fbx');t.destination_path=dest+'/Meshes';t.destination_name=name+'_UE';t.automated=True;t.replace_existing=False;t.options=ui;t.factory=unreal.FbxFactory();tools.import_asset_tasks([t])
   mesh=lib.load_asset(path)
   if not mesh:raise RuntimeError('Import failed '+name)
   slots=[]
   for i,s in enumerate(mesh.static_materials):
    n=str(s.get_editor_property('imported_material_slot_name'))
    if n not in mats:raise RuntimeError('Unexpected material '+n)
    mesh.set_material(i,mats[n]);slots.append(n)
   if not lib.save_loaded_asset(mesh,only_if_is_dirty=False):raise RuntimeError('Save failed '+path)
   bounds=mesh.get_bounding_box();report[name]={'min':[bounds.min.x,bounds.min.y,bounds.min.z],'max':[bounds.max.x,bounds.max.y,bounds.max.z],'slots':slots}
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
 with open(os.path.join(root,'import_result.json'),'w',encoding='utf-8') as f:json.dump(report,f,indent=2)
 unreal.log('F78_WALL_PATCHES_IMPORT_OK')
except Exception:
 with open(os.path.join(root,'import_error.txt'),'w',encoding='utf-8') as f:f.write(traceback.format_exc())
 raise
