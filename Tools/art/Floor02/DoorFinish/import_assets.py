import unreal,json
from pathlib import Path
O=Path(__file__).resolve().parent;D='/Game/Unchanged/Art/Floor02';tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
assert not unreal.EditorLevelLibrary.get_game_world(),'Stop PIE first'
t=unreal.AssetImportTask();t.filename=str(O/'textures/T_F2_AgedBrass.png');t.destination_path=D+'/Textures';t.destination_name='T_F2_AgedBrass';t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);albedo=unreal.load_asset(D+'/Textures/T_F2_AgedBrass');assert albedo
def ci(name):
 i=unreal.CustomInput();i.set_editor_property('input_name',name);return i
noise='''struct FN {float h(float3 p){return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453);} float v(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+float3(1,1,1)),f.x),f.y),f.z);}}; FN fn;\n'''
name='M_F2_AntiqueBrass';m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);m.set_editor_property('tangent_space_normal',False)
p=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-600,0);v=ml.create_material_expression(m,unreal.MaterialExpressionVertexColor,-600,200);n=ml.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-600,400)
texture=ml.create_material_expression(m,unreal.MaterialExpressionTextureObject,-600,600);texture.texture=albedo
def custom(code,prop,typ):
 x=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0);x.set_editor_property('inputs',[ci('P'),ci('Wear'),ci('N'),ci('Tex')]);x.set_editor_property('output_type',typ);x.set_editor_property('code',noise+code);ml.connect_material_expressions(p,'',x,'P');ml.connect_material_expressions(v,'R',x,'Wear');ml.connect_material_expressions(n,'',x,'N');ml.connect_material_expressions(texture,'',x,'Tex');ml.connect_material_property(x,'',prop)
mask='float patina=.65*fn.v(P*.95)+.25*fn.v(P*3.7)+.10*fn.v(P*19);float w=saturate(Wear*.95+(patina-.5)*.65);'
custom(mask+'float3 weights=pow(abs(N),6);weights/=max(dot(weights,1),.001);float3 base=Texture2DSample(Tex,TexSampler,P.yz/15).rgb*weights.x+Texture2DSample(Tex,TexSampler,P.xz/15).rgb*weights.y+Texture2DSample(Tex,TexSampler,P.xy/15).rgb*weights.z;return base*lerp(.45,2.6,w);',unreal.MaterialProperty.MP_BASE_COLOR,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
custom(mask+'return lerp(.73,.41,w);',unreal.MaterialProperty.MP_ROUGHNESS,unreal.CustomMaterialOutputType.CMOT_FLOAT1)
custom(mask+'return lerp(.72,.94,w);',unreal.MaterialProperty.MP_METALLIC,unreal.CustomMaterialOutputType.CMOT_FLOAT1)
custom('float aa=1-saturate(length(fwidth(P))*3);float3 g=float3(fn.v(P*18+float3(.1,0,0)),fn.v(P*18+float3(0,.1,0)),fn.v(P*18+float3(0,0,.1)))-.5;return normalize(N+(g-N*dot(g,N))*.045*aa);',unreal.MaterialProperty.MP_NORMAL,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
ml.recompile_material(m);assert lib.save_loaded_asset(m)
name='M_F2_DoorGapSlit';m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
uv=ml.create_material_expression(m,unreal.MaterialExpressionTextureCoordinate,-500,0);c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0);c.set_editor_property('inputs',[ci('UV')]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3);c.set_editor_property('code','float edge=1-smoothstep(.425,.45,abs(UV.x));return float3(1,.73,.42)*8*edge;');ml.connect_material_expressions(uv,'',c,'UV');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);ml.recompile_material(m);assert lib.save_loaded_asset(m)
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0');result=[]
 for item in json.loads((O/'manifest.json').read_text())['assets']:
  existing=unreal.load_asset(D+'/Meshes/'+item['name'])
  if existing:
   data=existing.get_editor_property('asset_import_data');data.convert_scene_unit=True;data.import_uniform_scale=1.;data.vertex_color_import_option=unreal.VertexColorImportOption.REPLACE
  t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(item['name']+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=item['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False;ui.reset_to_fbx_on_material_conflict=True
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1.;imp.reorder_material_to_fbx_order=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True;imp.vertex_color_import_option=unreal.VertexColorImportOption.REPLACE;t.options=ui;tools.import_asset_tasks([t])
  mesh=unreal.load_asset(D+'/Meshes/'+item['name']);assert mesh
  for i,s in enumerate(mesh.static_materials):
   name=str(s.get_editor_property('imported_material_slot_name')) or str(s.material_slot_name);mat=unreal.load_asset(D+'/Materials/'+name);assert mat,(item['name'],name);mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh);b=mesh.get_bounding_box();bounds=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.2 for a,b in zip(bounds,item['bounds_cm'])),(item['name'],bounds)
  result.append({'name':item['name'],'bounds_cm':bounds,'slots':[str(s.get_editor_property('imported_material_slot_name')) for s in mesh.static_materials]})
 (O/'import_result.json').write_text(json.dumps(result,indent=2))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
