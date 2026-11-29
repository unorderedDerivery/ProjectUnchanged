import unreal, json, traceback
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04'); D='/Game/Unchanged/Art/Floor04'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); ml=unreal.MaterialEditingLibrary
try:
 t=unreal.AssetImportTask();t.filename=str(O/'textures/T_F4_DryPeeling_v3.png');t.destination_path=D+'/Textures';t.destination_name='T_F4_DryPeeling_v3';t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);tex=lib.load_asset(D+'/Textures/T_F4_DryPeeling_v3');assert tex
 name='M_F4_WallV3';path=D+'/Materials/'+name
 m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
 def inp(n):
  i=unreal.CustomInput();i.set_editor_property('input_name',n);return i
 p=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-900,0);n=ml.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-900,200);t=ml.create_material_expression(m,unreal.MaterialExpressionTextureObject,-900,400);t.texture=tex
 c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-400,0);c.set_editor_property('inputs',[inp('P'),inp('N'),inp('T')]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 c.set_editor_property('code',r'''float horizontal=abs(N.x)>abs(N.y)?P.y:P.x;
float u=frac(horizontal/420.0); float z=frac((P.z+0.01)/340.0)*340.0;
float v=z>=105.0 ? lerp(0.64,0.0,saturate((z-105.0)/130.0)) : lerp(1.0,0.64,saturate(z/105.0));
float3 a=Texture2DSample(T,TSampler,float2(u,v)).rgb;
float3 b=Texture2DSample(T,TSampler,float2(frac(u+0.5),v)).rgb;
float w=sin(3.14159265*u);return lerp(b,a,w*w);''')
 ml.connect_material_expressions(p,'',c,'P');ml.connect_material_expressions(n,'',c,'N');ml.connect_material_expressions(t,'',c,'T');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.88),(unreal.MaterialProperty.MP_SPECULAR,.20)]:
  x=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-350,300);x.r=value;ml.connect_material_property(x,'',prop)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 (O/'wall_v3_import.json').write_text(json.dumps({'success':True,'material':path},indent=2));unreal.log('FLOOR4_WALL_V3_IMPORTED')
except Exception:
 (O/'wall_v3_import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
