import unreal, json, traceback, runpy
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04'); D='/Game/Unchanged/Art/Floor04'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); ml=unreal.MaterialEditingLibrary
try:
 runpy.run_path(str(O/'import_wall_v3.py'))
 paint=lib.load_asset(D+'/Textures/T_F4_DryPaint_v4');peel=lib.load_asset(D+'/Textures/T_F4_DryPeeling_v3');assert paint and peel
 name='M_F4_WallV5';path=D+'/Materials/'+name;m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
 def inp(n):
  i=unreal.CustomInput();i.set_editor_property('input_name',n);return i
 nodes={}
 for name,typ in [('P',unreal.MaterialExpressionWorldPosition),('N',unreal.MaterialExpressionVertexNormalWS),('Paint',unreal.MaterialExpressionTextureObject),('Peel',unreal.MaterialExpressionTextureObject)]:nodes[name]=ml.create_material_expression(m,typ,-900,len(nodes)*200)
 nodes['Paint'].texture=paint;nodes['Peel'].texture=peel
 c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-350,0);c.set_editor_property('inputs',[inp(x) for x in nodes]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 c.set_editor_property('code',r'''struct N2 { float h(float2 v){return frac(sin(dot(v,float2(127.1,311.7)))*43758.5453);} float n(float2 p){float2 i=floor(p),f=frac(p); f=f*f*(3-2*f);return lerp(lerp(h(i),h(i+float2(1,0)),f.x),lerp(h(i+float2(0,1)),h(i+float2(1,1)),f.x),f.y);} }; N2 noise;
float h=abs(N.x)>abs(N.y)?P.y:P.x; float u=frac(h/420.0); float z=frac((P.z+0.01)/340.0)*340.0;
float v0=z>=105.0?lerp(.665,0,saturate((z-105)/130)):lerp(1,.665,saturate(z/105));
float v1=z>=105.0?lerp(.64,0,saturate((z-105)/130)):lerp(1,.64,saturate(z/105));
float w=sin(3.14159265*u);w*=w;
float3 p=lerp(Texture2DSample(Paint,PaintSampler,float2(frac(u+.5),v0)).rgb,Texture2DSample(Paint,PaintSampler,float2(u,v0)).rgb,w);
float3 q=lerp(Texture2DSample(Peel,PeelSampler,float2(frac(u+.5),v1)).rgb,Texture2DSample(Peel,PeelSampler,float2(u,v1)).rgb,w);
float layer=noise.n(float2(h/240.0,z/145.0)+float2(P.x*.0002+P.y*.0003,2.8));
float mask=smoothstep(.43,.66,layer);return lerp(p,q,mask);''')
 for k,node in nodes.items():ml.connect_material_expressions(node,'',c,k)
 ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.9),(unreal.MaterialProperty.MP_SPECULAR,.18)]:
  x=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-300,300);x.r=value;ml.connect_material_property(x,'',prop)
 ml.recompile_material(m);assert lib.save_loaded_asset(m);(O/'wall_v5_import.json').write_text(json.dumps({'success':True,'material':path},indent=2));unreal.log('FLOOR4_WALL_V5_IMPORTED')
except Exception:(O/'wall_v5_import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
