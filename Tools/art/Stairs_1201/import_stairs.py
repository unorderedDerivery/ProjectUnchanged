import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Stairs_1201/models'
dest='/Game/Unchanged/Art/Stairs'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); edit=unreal.MaterialEditingLibrary

def material(name, color, roughness, metallic=0):
 path=dest+'/Materials/'+name
 m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 edit.delete_all_material_expressions(m)
 c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-350,0);c.constant=unreal.LinearColor(*color,1)
 edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,roughness),(unreal.MaterialProperty.MP_METALLIC,metallic)]:
  node=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-350,200);node.r=value;edit.connect_material_property(node,'',prop)
 edit.recompile_material(m);assert lib.save_loaded_asset(m);return m

mats={}
for name,color,rough,metal in [('M_Stair_Steel',(.22,.225,.21),.48,.72),('M_Stair_NosingDark',(.065,.066,.06),.83,0),('M_Stair_Underside',(.28,.28,.255),.94,0)]:
 mats[name]=material(name,color,rough,metal)
 edit.set_material_usage(mats[name],unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
 edit.recompile_material(mats[name]);assert lib.save_loaded_asset(mats[name])

# World-space grain keeps the paint consistent on tall walls and both axes.
name='M_Stair_Wall'; path=dest+'/Materials/'+name
m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
wp=edit.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-700,0)
node=edit.create_material_expression(m,unreal.MaterialExpressionCustom,-350,0)
i=unreal.CustomInput();i.set_editor_property('input_name','P');node.set_editor_property('inputs',[i]);node.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('code','''float grain=frac(sin(dot(floor(P*1.7),float3(12.9898,78.233,37.719)))*43758.5453); float mottled=frac(sin(dot(floor(P*.045),float3(23.42,41.72,81.21)))*43758.5453); return float3(.52,.50,.44)*(.96+grain*.035+mottled*.025);''')
edit.connect_material_expressions(wp,'',node,'P');edit.connect_material_property(node,'',unreal.MaterialProperty.MP_BASE_COLOR)
r=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-350,200);r.r=.89;edit.connect_material_property(r,'',unreal.MaterialProperty.MP_ROUGHNESS)
edit.recompile_material(m);assert lib.save_loaded_asset(m)

# Fine, world-space terrazzo-like concrete also maps correctly to the vertical risers.
name='M_Stair_Tread';path=dest+'/Materials/'+name
m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
wp=edit.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-700,0)
node=edit.create_material_expression(m,unreal.MaterialExpressionCustom,-350,0)
i=unreal.CustomInput();i.set_editor_property('input_name','P');node.set_editor_property('inputs',[i]);node.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('code','''struct FNoise { float hash(float3 p){return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453);} float val(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(hash(i),hash(i+float3(1,0,0)),f.x),lerp(hash(i+float3(0,1,0)),hash(i+float3(1,1,0)),f.x),f.y),lerp(lerp(hash(i+float3(0,0,1)),hash(i+float3(1,0,1)),f.x),lerp(hash(i+float3(0,1,1)),hash(i+float3(1,1,1)),f.x),f.y),f.z);} }; FNoise fn; float n=fn.val(P*.08); float grain=fn.val(P*1.35); return float3(.30,.305,.285)*(.94+.08*n+.035*(grain-.5));''')
edit.connect_material_expressions(wp,'',node,'P');edit.connect_material_property(node,'',unreal.MaterialProperty.MP_BASE_COLOR)
r=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-350,200);r.r=.82;edit.connect_material_property(r,'',unreal.MaterialProperty.MP_ROUGHNESS)
edit.recompile_material(m);assert lib.save_loaded_asset(m)

prior=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 for name in ['SM_Stair_WallRailFlight','SM_Stair_WallRailLanding','SM_Stair_Nosing135','SM_Stair_Underside280']:
  t=unreal.AssetImportTask();t.filename=str(root/(name+'.fbx'));t.destination_path=dest+'/Meshes';t.destination_name=name;t.automated=True;t.replace_existing=True;t.save=False;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True;t.options=ui
  tools.import_asset_tasks([t]);mesh=lib.load_asset(dest+'/Meshes/'+name)
  if not mesh:raise RuntimeError('Missing '+name)
  for index,slot in enumerate(mesh.static_materials):
   key=str(slot.material_slot_name)
   if key not in mats:raise RuntimeError('Unexpected material slot '+key+' on '+name)
   mesh.set_material(index,mats[key])
  assert lib.save_loaded_asset(mesh)
  box=mesh.get_bounding_box();unreal.log('STAIR_ASSET_OK '+name+' min='+str(box.min)+' max='+str(box.max))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(prior))
