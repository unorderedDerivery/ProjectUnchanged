"""Floor 3 owns all new finishes; shared floor 2 and lobby assets are read-only."""
import unreal,json,traceback
from pathlib import Path
O=Path(__file__).resolve().parent;D='/Game/Unchanged/Art/Floor03'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
noise='''struct FN {float h(float3 p){return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453);} float v(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+float3(1,1,1)),f.x),f.y),f.z);}}; FN fn;\n'''
def ci(name):
 x=unreal.CustomInput();x.set_editor_property('input_name',name);return x
def constant(m,prop,v):
 n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-400,600);n.r=v;ml.connect_material_property(n,'',prop)
def new(name):
 m=lib.load_asset(D+'/Materials/'+name) if lib.does_asset_exist(D+'/Materials/'+name) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m);return m
def finish(m):ml.recompile_material(m);assert lib.save_loaded_asset(m);return m
def surface(name,base,rough='.8',strength='.012'):
 m=new(name);m.set_editor_property('tangent_space_normal',False)
 nodes={}
 for k,c in [('P',unreal.MaterialExpressionWorldPosition),('N',unreal.MaterialExpressionVertexNormalWS),('UV',unreal.MaterialExpressionTextureCoordinate),('Wet',unreal.MaterialExpressionScalarParameter)]:nodes[k]=ml.create_material_expression(m,c,-700,len(nodes)*200)
 nodes['Wet'].set_editor_property('parameter_name','Wet');nodes['Wet'].set_editor_property('default_value',0)
 def custom(code,prop,t):
  n=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-300,0);n.set_editor_property('inputs',[ci(k) for k in nodes]);n.set_editor_property('output_type',t);n.set_editor_property('code',noise+code)
  for k,v in nodes.items():ml.connect_material_expressions(v,'',n,k)
  ml.connect_material_property(n,'',prop)
 custom(base,unreal.MaterialProperty.MP_BASE_COLOR,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 custom('return '+rough+';',unreal.MaterialProperty.MP_ROUGHNESS,unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 custom('float aa=1-saturate(length(fwidth(P))*2);float3 v=float3(fn.v(P*5),fn.v(P*5+float3(.1,0,0)),fn.v(P*5+float3(0,.1,0)))-.5;return normalize(N+(v-N*dot(v,N))*'+strength+'*aa);',unreal.MaterialProperty.MP_NORMAL,unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 constant(m,unreal.MaterialProperty.MP_SPECULAR,.24);return finish(m)
surface('M_F3_Wall','''float z=frac((P.z+.001)/340)*340;
float3 paint=z<105?float3(.22,.235,.207):float3(.49,.47,.407);
float patch=smoothstep(.58,.82,fn.v(float3(P.xy*.025,z*.065)));
float age=patch*(.06+.15*saturate((z-180)/55)+.13*(1-saturate(z/35)));
return paint*(.95+.07*fn.v(P*.8)-age);''')
surface('M_F3_Ceiling','return float3(.42,.414,.375)*(.91+.1*fn.v(P*.035)+.045*fn.v(P*2.6));','.91')
surface('M_F3_DoorPaint','return float3(.245,.259,.23)*(.94+.09*fn.v(P*.08)+.025*fn.v(P*1.5));','.59')
surface('M_F3_Floor','''float2 e=min(frac(P.xy/60),1-frac(P.xy/60))*60;float seam=1-smoothstep(.09,.23,min(e.x,e.y));
float speck=fn.v(P*1.9);float3 base=float3(.205,.21,.197)*(.86+.24*speck+.05*fn.v(P*.025));
return lerp(base,float3(.1,.105,.095),seam*.6);''','.65')
surface('M_F3_Scuff','return float3(.31,.30,.267)*(.85+.22*fn.v(P*5));','.92')
surface('M_F3_Mat','''float edge=min(min(UV.x,1-UV.x),min(UV.y,1-UV.y));float binding=1-smoothstep(.022,.038,edge);
float weave=.5+.5*sin(UV.x*440)*sin(UV.y*620);float grain=.85+.22*fn.v(P*9)+.1*weave;
float3 fibre=lerp(float3(.32,.245,.15),float3(.205,.158,.095),Wet)*grain;
return lerp(fibre,float3(.018,.019,.015),binding);''','lerp(.93,.16+.12*fn.v(P*2),Wet)','.08')
for name,emission in [('M_F3_Tube',.65),('M_F3_TubeOff',0)]:
 m=new(name);c=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-500,0);c.constant=unreal.LinearColor(.42,.46,.42,1);ml.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
 v=ml.create_material_expression(m,unreal.MaterialExpressionScalarParameter,-500,200);v.set_editor_property('parameter_name','EmissiveStrength');v.set_editor_property('default_value',emission)
 x=ml.create_material_expression(m,unreal.MaterialExpressionMultiply,-200,0);ml.connect_material_expressions(c,'',x,'A');ml.connect_material_expressions(v,'',x,'B');ml.connect_material_property(x,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR);constant(m,unreal.MaterialProperty.MP_ROUGHNESS,.65);finish(m)
for item in json.loads((O/'prints.json').read_text(encoding='utf-8')):
 t=unreal.AssetImportTask();t.filename=str(O/'textures'/(item['texture']+'.png'));t.destination_path=D+'/Textures';t.destination_name=item['texture'];t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);tex=lib.load_asset(D+'/Textures/'+item['texture']);assert tex
 tex.set_editor_property('srgb',True);tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP);lib.save_loaded_asset(tex)
 m=new(item['material']);m.set_editor_property('two_sided',True);n=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-350,0);n.texture=tex;ml.connect_material_property(n,'RGB',unreal.MaterialProperty.MP_BASE_COLOR);constant(m,unreal.MaterialProperty.MP_ROUGHNESS,.95);constant(m,unreal.MaterialProperty.MP_SPECULAR,.05);finish(m)
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX');result=[]
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 for item in json.loads((O/'manifest.json').read_text()):
  t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(item['name']+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=item['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.import_uniform_scale=1;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=False;t.options=ui
  tools.import_asset_tasks([t]);mesh=lib.load_asset(D+'/Meshes/'+item['name']);assert mesh
  for i,slot in enumerate(mesh.static_materials):
   name=str(slot.get_editor_property('imported_material_slot_name')).split('.')[0];folder='Floor03' if name.startswith('M_F3') else 'Floor02';mat=lib.load_asset('/Game/Unchanged/Art/'+folder+'/Materials/'+name);assert mat,(item['name'],name);mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh);b=mesh.get_bounding_box();bounds=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.2 for a,b in zip(bounds,item['bounds_cm'])),(item['name'],bounds,item['bounds_cm'])
  result.append(dict(name=item['name'],bounds=bounds))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
(O/'import_result.json').write_text(json.dumps(result,indent=2))
unreal.log('FLOOR3_IMPORT_COMPLETE '+str(len(result)))
