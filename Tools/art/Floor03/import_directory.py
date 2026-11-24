import unreal
from pathlib import Path
O=Path('C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor03');D='/Game/Unchanged/Art/Floor03';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
t=unreal.AssetImportTask();t.filename=str(O/'textures/T_F3_Directory.png');t.destination_path=D+'/Textures';t.destination_name='T_F3_Directory';t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);texture=lib.load_asset(D+'/Textures/T_F3_Directory')
m=lib.load_asset(D+'/Materials/M_F3_Directory') if lib.does_asset_exist(D+'/Materials/M_F3_Directory') else tools.create_asset('M_F3_Directory',D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
n=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-350,0);n.texture=texture;ml.connect_material_property(n,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.93),(unreal.MaterialProperty.MP_SPECULAR,.06)]:
 c=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-350,250);c.r=value;ml.connect_material_property(c,'',prop)
ml.recompile_material(m);lib.save_loaded_asset(m)
mesh=lib.load_asset(D+'/Meshes/SM_F3_Map') if lib.does_asset_exist(D+'/Meshes/SM_F3_Map') else lib.duplicate_asset('/Game/Unchanged/Art/Floor02/Meshes/SM_F2_MapApproved',D+'/Meshes/SM_F3_Map')
for i,s in enumerate(mesh.static_materials):
 if s.material_interface.get_name() in ['M_F2_Directory','M_F3_Directory']:mesh.set_material(i,m)
lib.save_loaded_asset(mesh)
result='Floor 3 directory uses the real footprint and 301–309 labels.'
