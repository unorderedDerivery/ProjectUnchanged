import os,json,traceback,unreal
root=os.path.join(unreal.Paths.project_dir(),'Tools','art','Floor78','Rework_H5_H7')
dest='/Game/Unchanged/Art/Floor78'; lib=unreal.EditorAssetLibrary; at=unreal.AssetToolsHelpers.get_asset_tools(); edit=unreal.MaterialEditingLibrary

def load(path):
 o=lib.load_asset(path)
 if not o: raise RuntimeError('Missing: '+path)
 return o

def import_it(filename,where,name,options=None,factory=None):
 path=dest+'/'+where+'/'+name
 if lib.does_asset_exist(path):return load(path)
 t=unreal.AssetImportTask(); t.filename=filename;t.destination_path=dest+'/'+where;t.destination_name=name;t.automated=True;t.replace_existing=False;t.save=True
 if options:t.options=options
 if factory:t.factory=factory
 at.import_asset_tasks([t]);return load(path)

def surface(name,tex,world=True,metal=.0,rough=.96):
 path=dest+'/Materials/'+name
 if lib.does_asset_exist(path):return load(path)
 m=at.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 sample=edit.create_material_expression(m,unreal.MaterialExpressionTextureSample,-400,0);sample.texture=tex
 if world:
  p=edit.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-900,0)
  n=edit.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-900,200)
  uv=edit.create_material_expression(m,unreal.MaterialExpressionCustom,-650,0)
  ins=[]
  for s in ['P','N']:
   i=unreal.CustomInput();i.set_editor_property('input_name',s);ins.append(i)
  uv.set_editor_property('inputs',ins);uv.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT2)
  uv.set_editor_property('code','return (abs(N.z)>.7 ? P.xy : (abs(N.x)>abs(N.y) ? P.yz : P.xz))/200.0;')
  edit.connect_material_expressions(p,'',uv,'P');edit.connect_material_expressions(n,'',uv,'N');edit.connect_material_expressions(uv,'',sample,'UVs')
 edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_METALLIC,metal),(unreal.MaterialProperty.MP_SPECULAR,.15)]:
  c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,300);c.r=value;edit.connect_material_property(c,'',prop)
 edit.recompile_material(m);lib.save_loaded_asset(m,only_if_is_dirty=False);return m

try:
 block=import_it(os.path.join(root,'T_F78_BlockWall_V2.png'),'Textures','T_F78_BlockWall_V2')
 rust=import_it(os.path.join(root,'T_F78_DoorRust.png'),'Textures','T_F78_DoorRust_V2')
 concrete=load(dest+'/Textures/T_F78_Concrete')
 wall=surface('M_F78_Wall_Block_V2',block)
 floor=surface('M_F78_Floor_Dust_V2',concrete)
 ceiling=surface('M_F78_Ceiling_Concrete_V2',concrete)
 door=surface('M_F78_Door_Rust_V2',rust,False,.25,.88)
 wood={x:load(dest+'/Materials/'+x) for x in ['M_F78_WornWood','M_F78_PlywoodEdge','M_F78_NailSilver']}
 old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 report={}
 try:
  for name in ['SM_F78_BridgeDeck100_V2','SM_F78_BridgeRail100_V2']:
   ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
   ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
   ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.convert_scene=True;ui.static_mesh_import_data.convert_scene_unit=True;ui.static_mesh_import_data.auto_generate_collision=False
   mesh=import_it(os.path.join(root,'models',name+'.fbx'),'Meshes',name+'_UE',ui,unreal.FbxFactory())
   slots=[]
   for i,s in enumerate(mesh.static_materials):
    sn=str(s.get_editor_property('imported_material_slot_name'))
    if sn not in wood:raise RuntimeError('Unknown slot '+sn)
    mesh.set_material(i,wood[sn]);slots.append(sn)
   lib.save_loaded_asset(mesh,only_if_is_dirty=False)
   b=mesh.get_bounding_box();report[name]={'min':[b.min.x,b.min.y,b.min.z],'max':[b.max.x,b.max.y,b.max.z],'slots':slots}
 finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
 with open(os.path.join(root,'import_result.json'),'w',encoding='utf-8') as f:json.dump(report,f,indent=2)
 unreal.log('F78_H5_H7_IMPORT_OK')
except Exception:
 with open(os.path.join(root,'import_error.txt'),'w',encoding='utf-8') as f:f.write(traceback.format_exc())
 raise
