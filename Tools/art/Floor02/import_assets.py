import unreal,json
from pathlib import Path
O=Path(__file__).resolve().parent
D='/Game/Unchanged/Art/Floor02'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
def ci(n):
 p=unreal.CustomInput();p.set_editor_property('input_name',n);return p
noise='''struct FNoise {
 float hash(float3 p){ return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453); }
 float val(float3 p){ float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(hash(i),hash(i+float3(1,0,0)),f.x),lerp(hash(i+float3(0,1,0)),hash(i+float3(1,1,0)),f.x),f.y),lerp(lerp(hash(i+float3(0,0,1)),hash(i+float3(1,0,1)),f.x),lerp(hash(i+float3(0,1,1)),hash(i+float3(1,1,1)),f.x),f.y),f.z); }
}; FNoise fn;
'''
def material(name,color,rough,metal=0,kind='grain'):
 m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 ml.delete_all_material_expressions(m)
 p=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-700,0)
 n=ml.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-700,230)
 def custom(code,prop,typ=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
  node=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,100)
  node.set_editor_property('inputs',[ci('P'),ci('N')]);node.set_editor_property('output_type',typ);node.set_editor_property('code',noise+code)
  ml.connect_material_expressions(p,'',node,'P');ml.connect_material_expressions(n,'',node,'N');ml.connect_material_property(node,'',prop)
 c='float3('+','.join(str(x) for x in color)+')'
 code='float aa=1-saturate(length(fwidth(P))*2);return '+c+'*(.975+.05*fn.val(P*.8)+.025*(fn.val(P*7)-.5)*aa);'
 if kind=='wall':
  code='float h=frac((P.z+.001)/340)*340;float3 b=h<105?float3(.245,.255,.22):float3(.60,.565,.475); float roll=fn.val(float3(P.xy*.8,P.z*.25));return b*(.97+.05*roll+.02*fn.val(P*.035));'
 elif kind=='floor':
  code='''float2 cell=floor(P.xy/60);float2 edge=min(frac(P.xy/60),1-frac(P.xy/60))*60;
float seam=1-smoothstep(.09,.23,min(edge.x,edge.y));
float2 q=P.xy*1.55;float2 g=floor(q),f=frac(q);float d=10;float id=0;
for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){float2 v=float2(x,y);float h=fn.hash(float3(g+v,1));float2 o=float2(h,fn.hash(float3(g+v,4)));float dd=length(v+o-f);if(dd<d){d=dd;id=h;}}
float aa=max(length(fwidth(q))*.7,.015);float chip=1-smoothstep(.15+id*.17-aa,.15+id*.17+aa,d);
float3 cement=float3(.26,.265,.25)*( .94+.1*fn.val(P*.12));float3 stone=id>.55?float3(.36,.365,.34):float3(.17,.18,.17);
return lerp(lerp(cement,stone,chip*.55),float3(.13,.14,.13),seam*.65);'''
 elif kind=='ceiling':code='return '+c+'*(.94+.08*fn.val(P*2.8));'
 custom(code,unreal.MaterialProperty.MP_BASE_COLOR)
 custom(('float2 g=min(frac(P.xy/60),1-frac(P.xy/60))*60;return lerp(.43,.78,1-smoothstep(.1,.23,min(g.x,g.y)));' if kind=='floor' else 'return '+str(rough)+';'),unreal.MaterialProperty.MP_ROUGHNESS,unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 custom('return '+str(metal)+';',unreal.MaterialProperty.MP_METALLIC,unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 m.set_editor_property('tangent_space_normal',False)
 strength='.018' if kind in ['wall','ceiling'] else '.008'
 custom('float aa=1-saturate(length(fwidth(P))*2.0);float3 v=float3(fn.val(P*5+float3(.1,0,0)),fn.val(P*5+float3(0,.1,0)),fn.val(P*5+float3(0,0,.1)))-.5;return normalize(N+(v-N*dot(v,N))*'+strength+'*aa);',unreal.MaterialProperty.MP_NORMAL)
 ml.recompile_material(m);assert lib.save_loaded_asset(m);return m
for s in json.loads((O/'materials.json').read_text()):material(s['name'],s['color'],s['roughness'],s['metallic'])
material('M_F2_Wall',(.60,.565,.475),.82,kind='wall')
material('M_F2_Floor',(.26,.265,.25),.43,kind='floor')
material('M_F2_Ceiling',(.61,.585,.515),.9,kind='ceiling')
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 result=[]
 for item in json.loads((O/'manifest.json').read_text())['assets']:
  task=unreal.AssetImportTask();task.filename=str(O/'fbx'/(item['name']+'.fbx'));task.destination_path=D+'/Meshes';task.destination_name=item['name'];task.automated=True;task.replace_existing=True;task.replace_existing_settings=True;task.save=False;task.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  ui.set_editor_property('reset_to_fbx_on_material_conflict',True)
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1.;imp.reorder_material_to_fbx_order=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True
  task.options=ui;tools.import_asset_tasks([task]);mesh=unreal.load_asset(D+'/Meshes/'+item['name']);assert mesh
  for i,s in enumerate(mesh.static_materials):
   mat=unreal.load_asset(D+'/Materials/'+str(s.material_slot_name));assert mat;mesh.set_material(i,mat)
  assert lib.save_loaded_asset(mesh)
  b=mesh.get_bounding_box();v=[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z];assert all(abs(a-b)<.2 for a,b in zip(v,item['bounds_cm'])),(item['name'],v)
  result.append(dict(name=item['name'],bounds_cm=v,slots=len(mesh.static_materials),triangles=item['triangles']))
 (O/'import_result.json').write_text(json.dumps(result,indent=2))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
