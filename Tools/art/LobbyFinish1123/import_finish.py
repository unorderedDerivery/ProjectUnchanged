import unreal,json,traceback
from pathlib import Path
O=Path(__file__).resolve().parent
D='/Game/Unchanged/Art/LobbyC'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
def cinput(n):
 p=unreal.CustomInput();p.set_editor_property('input_name',n);return p
def setup(name,s):
 m=unreal.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
 ml.delete_all_material_expressions(m)
 w=ml.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-600,0)
 base=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-600,150);base.constant=unreal.LinearColor(*s['color'],1)
 col=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,0)
 col.set_editor_property('inputs',[cinput('P'),cinput('Base')]);col.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
 grain=s.get('texture_scale')
 if grain:
  col.set_editor_property('code','float n=frac(sin(dot(floor(P*3.2),float3(12.9898,78.233,38.719)))*43758.5453); float low=.5+.5*sin(P.x*.45+sin(P.y*.71+P.z*.3)); float aa=1.0-saturate(length(fwidth(P))*1.4); return Base*(0.98+(n-.5)*0.13*aa+(low-.5)*0.045);')
 else:col.set_editor_property('code','return Base;')
 ml.connect_material_expressions(w,'',col,'P');ml.connect_material_expressions(base,'',col,'Base');ml.connect_material_property(col,'',unreal.MaterialProperty.MP_BASE_COLOR)
 for i,(k,prop) in enumerate([('roughness',unreal.MaterialProperty.MP_ROUGHNESS),('metallic',unreal.MaterialProperty.MP_METALLIC)]):
  n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-200,220+i*100);n.r=s[k];ml.connect_material_property(n,'',prop)
 if s.get('emission'):
  n=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,0,450);n.constant=unreal.LinearColor(*[v*s['emission'] for v in s['color']],1);ml.connect_material_property(n,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
 if grain:
  # Sub-mm roll/stone grain with distance fade, no heavy craters or baked lighting.
  m.set_editor_property('tangent_space_normal',False)
  vn=ml.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-600,650)
  normal=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-200,650)
  normal.set_editor_property('inputs',[cinput('P'),cinput('N')]);normal.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
  normal.set_editor_property('code','float3 d=float3(sin(P.x*11.3+P.y*8.1),sin(P.y*13.1+P.z*7.9),sin(P.z*10.3+P.x*9.3)); float aa=1.0-saturate(length(fwidth(P))*3.0); return normalize(N+(d-N*dot(d,N))*0.018*aa);')
  ml.connect_material_expressions(w,'',normal,'P');ml.connect_material_expressions(vn,'',normal,'N');ml.connect_material_property(normal,'',unreal.MaterialProperty.MP_NORMAL)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 return m
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
 unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
 for s in json.loads((O/'materials.json').read_text()):setup(s['name'],s)
 result=[]
 for item in json.loads((O/'manifest.json').read_text())['assets']:
  task=unreal.AssetImportTask();task.filename=str(O/'fbx'/(item['name']+'.fbx'));task.destination_path=D+'/Meshes';task.destination_name=item['name'];task.automated=True;task.replace_existing=True;task.replace_existing_settings=True;task.save=False;task.factory=unreal.FbxFactory()
  ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
  ui.set_editor_property('reset_to_fbx_on_material_conflict',True)
  imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1.;imp.reorder_material_to_fbx_order=True;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=True
  task.options=ui;tools.import_asset_tasks([task]);mesh=unreal.load_asset(D+'/Meshes/'+item['name']);assert mesh
  for i,s in enumerate(mesh.static_materials):mesh.set_material(i,unreal.load_asset(D+'/Materials/'+str(s.material_slot_name)))
  if item['collision']:
   sm=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem);sm.remove_collisions(mesh);sm.add_simple_collisions(mesh,unreal.ScriptingCollisionShapeType.BOX)
  assert lib.save_loaded_asset(mesh)
  b=mesh.get_bounding_box();size=b.max-b.min
  v=[size.x,size.y,size.z];assert all(abs(a-b)<.2 for a,b in zip(v,item['bounds_cm'])),(item['name'],v)
  result.append(dict(name=item['name'],bounds_cm=v,slots=len(mesh.static_materials),triangles=item['triangles']))
 # Paint continues behind the real skirting. Remove the fake 7cm black material stripe.
 m=unreal.load_asset(D+'/Materials/M_LobbyWorld_Wall')
 for i in range(50):
  n=unreal.find_object(m,'MaterialExpressionCustom_'+str(i))
  if n:
   code=n.get_editor_property('code')
   if 'return h<7.0 ? Stone' in code:n.set_editor_property('code',code.replace('return h<7.0 ? Stone*float3(0.12,0.13,0.12) : finish;','return finish;'))
   if code.strip()=='return P.z<7.0 ? 0.38 : (P.z<90.0 ? 0.67 : 0.83);':n.set_editor_property('code','return P.z<90.0 ? 0.67 : 0.83;')
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 setup('M_LobbyWorld_Ceiling',dict(color=(.58,.565,.51),roughness=.88,metallic=0,texture_scale=190))
 (O/'import_result.json').write_text(json.dumps(result,indent=2))
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
