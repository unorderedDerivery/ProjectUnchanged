import unreal,json,traceback
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04');D='/Game/Unchanged/Art/Floor04';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
try:
 name='M_F4_DryTile';path=D+'/Materials/'+name;m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
 p=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-700,0);i=unreal.CustomInput();i.set_editor_property('input_name','P');c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-300,0);c.set_editor_property('inputs',[i]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 c.set_editor_property('code',r'''float2 q=P.xy/45.0; float2 f=frac(q);float2 e=min(f,1-f)*45.0; float grout=1-smoothstep(.16,.48,min(e.x,e.y));float2 cell=floor(q);float tile=frac(sin(dot(cell,float2(127.1,311.7)))*43758.5453);float grit=frac(sin(dot(floor(P.xy*1.3),float2(41.3,289.7)))*43758.5453);float3 surface=float3(.17,.17,.155)*(.90+.16*tile+.065*(grit-.5));return lerp(surface,float3(.075,.077,.070),grout*.75);''')
 ml.connect_material_expressions(p,'',c,'P');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.9),(unreal.MaterialProperty.MP_SPECULAR,.12)]:
  n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-300,300);n.r=value;ml.connect_material_property(n,'',prop)
 ml.recompile_material(m);assert lib.save_loaded_asset(m);(O/'dry_tile_import.json').write_text(json.dumps({'success':True,'material':path},indent=2));unreal.log('FLOOR4_DRY_TILE_IMPORTED')
except Exception:(O/'dry_tile_import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
