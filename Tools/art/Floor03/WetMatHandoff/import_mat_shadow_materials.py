import unreal,json,traceback
from pathlib import Path
P=Path(__file__).resolve().parent;O=P
D='/Game/Unchanged/Art/Floor03';lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();ml=unreal.MaterialEditingLibrary
try:
 textures={}
 for n in ['T_DoorMat_Dry_BaseColor','T_DoorMat_Wet_BaseColor','T_DoorMat_Dry_ORM','T_DoorMat_Wet_ORM','T_DoorMat_Normal_DirectX','T_DoorMat_WetEdge_RGBA']:
  t=unreal.AssetImportTask();t.filename=str(P/(n+'.png'));t.destination_path=D+'/Textures';t.destination_name=n;t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);tex=lib.load_asset(D+'/Textures/'+n);assert tex,n
  if 'ORM' in n:tex.set_editor_property('srgb',False);tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
  if 'Normal' in n:tex.set_editor_property('srgb',False);tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
  if 'WetEdge' in n:tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
  assert lib.save_loaded_asset(tex);textures[n]=tex
 def fresh(name):
  path=D+'/Materials/'+name;m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);return m
 def sample(m,name,normal=False):
  n=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-700,0);n.texture=textures[name]
  if normal:n.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
  elif 'ORM' in name:n.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
  return n
 def lerp(m,a,b,wet,output_a='RGB',output_b='RGB'):
  n=ml.create_material_expression(m,unreal.MaterialExpressionLinearInterpolate,-200,0);ml.connect_material_expressions(a,output_a,n,'A');ml.connect_material_expressions(b,output_b,n,'B');ml.connect_material_expressions(wet,'',n,'Alpha');return n
 m=fresh('M_F3_Mat');wet=ml.create_material_expression(m,unreal.MaterialExpressionScalarParameter,-900,0);wet.set_editor_property('parameter_name','Wet');wet.set_editor_property('default_value',0)
 a=sample(m,'T_DoorMat_Dry_BaseColor');b=sample(m,'T_DoorMat_Wet_BaseColor');color=lerp(m,a,b,wet);ml.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
 a=sample(m,'T_DoorMat_Dry_ORM');b=sample(m,'T_DoorMat_Wet_ORM');rough=lerp(m,a,b,wet,'G','G');ml.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
 normal=sample(m,'T_DoorMat_Normal_DirectX',True);ml.connect_material_property(normal,'RGB',unreal.MaterialProperty.MP_NORMAL)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 m=fresh('M_F3_MatWetEdge');m.set_editor_property('material_domain',unreal.MaterialDomain.MD_DEFERRED_DECAL);m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
 t=sample(m,'T_DoorMat_WetEdge_RGBA');ml.connect_material_property(t,'RGB',unreal.MaterialProperty.MP_BASE_COLOR);ml.connect_material_property(t,'A',unreal.MaterialProperty.MP_OPACITY)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 m=fresh('M_F3_GapShadow');m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
 uv=ml.create_material_expression(m,unreal.MaterialExpressionTextureCoordinate,-600,0);clock=ml.create_material_expression(m,unreal.MaterialExpressionTime,-600,250)
 def ci(x):i=unreal.CustomInput();i.set_editor_property('input_name',x);return i
 c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0);c.set_editor_property('inputs',[ci('UV'),ci('T')]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 c.set_editor_property('code','float p=UV.x; float drift=.12*sin(T*.45); float a=1-smoothstep(.025,.042,abs(p-drift-.075)); float b=1-smoothstep(.025,.042,abs(p-drift+.075)); float edge=1-smoothstep(.425,.45,abs(p)); float shade=saturate(max(a,b)); return float3(1,.73,.42)*8*edge*lerp(1,.035,shade);')
 ml.connect_material_expressions(uv,'',c,'UV');ml.connect_material_expressions(clock,'',c,'T');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);ml.recompile_material(m);assert lib.save_loaded_asset(m)
 # Two softly feathered moving occlusions projected in the spill immediately outside 303.
 m=fresh('M_F3_GapShadowFloor');m.set_editor_property('material_domain',unreal.MaterialDomain.MD_DEFERRED_DECAL);m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
 uv=ml.create_material_expression(m,unreal.MaterialExpressionTextureCoordinate,-600,0);clock=ml.create_material_expression(m,unreal.MaterialExpressionTime,-600,200)
 c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0);c.set_editor_property('inputs',[ci('UV'),ci('T')]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 c.set_editor_property('code','float drift=.10*sin(T*.45); float x=UV.y-.5-drift; float a=1-smoothstep(.025,.06,abs(x-.105)); float b=1-smoothstep(.025,.06,abs(x+.105)); float fade=smoothstep(.03,.15,UV.x)*(1-smoothstep(.60,.98,UV.x)); return max(a,b)*fade*.45;')
 ml.connect_material_expressions(uv,'',c,'UV');ml.connect_material_expressions(clock,'',c,'T');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_OPACITY)
 black=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,350);black.constant=unreal.LinearColor(.005,.004,.003,1);ml.connect_material_property(black,'',unreal.MaterialProperty.MP_BASE_COLOR)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 (O/'import_result.json').write_text(json.dumps({'success':True,'textures':list(textures),'materials':['M_F3_Mat','M_F3_MatWetEdge','M_F3_GapShadow']},indent=2));unreal.log('F3_MAT_SHADOW_IMPORTED')
except Exception:(O/'import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
