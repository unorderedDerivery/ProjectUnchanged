import unreal,json
from pathlib import Path
O=Path(__file__).resolve().parent
D='/Game/Unchanged/Art/Floor02'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
def constant(m,prop,value):
    n=ml.create_material_expression(m,unreal.MaterialExpressionConstant,-280,200);n.r=value;ml.connect_material_property(n,'',prop)
def material(name,color=None,texture=None,rough=.95,metal=0,spec=.08):
    m=lib.load_asset(D+'/Materials/'+name) or tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    ml.delete_all_material_expressions(m)
    if texture:
        node=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-350,0);node.texture=texture
        ml.connect_material_property(node,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
        m.set_editor_property('two_sided',True)
    else:
        node=ml.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-350,0);node.constant=unreal.LinearColor(*color,1)
        ml.connect_material_property(node,'',unreal.MaterialProperty.MP_BASE_COLOR)
    constant(m,unreal.MaterialProperty.MP_ROUGHNESS,rough)
    constant(m,unreal.MaterialProperty.MP_METALLIC,metal)
    constant(m,unreal.MaterialProperty.MP_SPECULAR,spec)
    ml.recompile_material(m);assert lib.save_loaded_asset(m);return m
items=json.loads((O/'manifest.json').read_text())
materials={}
for item in items:
    task=unreal.AssetImportTask();task.filename=str(O/'textures'/(item['texture']+'.png'));task.destination_path=D+'/Textures';task.destination_name=item['texture'];task.automated=True;task.replace_existing=True;task.save=False
    tools.import_asset_tasks([task]);t=lib.load_asset(D+'/Textures/'+item['texture']);assert t
    t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    t.set_editor_property('srgb',True)
    t.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);t.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    lib.save_loaded_asset(t);materials[item['material']]=material(item['material'],texture=t)
previous=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
try:
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    for item in items:
        t=unreal.AssetImportTask();t.filename=str(O/'fbx'/(item['name']+'.fbx'));t.destination_path=D+'/Meshes';t.destination_name=item['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.factory=unreal.FbxFactory()
        ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
        imp=ui.static_mesh_import_data;imp.combine_meshes=True;imp.convert_scene=True;imp.convert_scene_unit=True;imp.force_front_x_axis=False;imp.import_uniform_scale=1;imp.auto_generate_collision=False;imp.generate_lightmap_u_vs=False;t.options=ui
        tools.import_asset_tasks([t]);mesh=lib.load_asset(D+'/Meshes/'+item['name']);assert mesh
        mesh.set_material(0,materials[item['material']]);assert lib.save_loaded_asset(mesh)
        bounds=mesh.get_bounding_box();size=[bounds.max.x-bounds.min.x,bounds.max.y-bounds.min.y,bounds.max.z-bounds.min.z]
        assert abs(size[1]-22)<.1 and abs(size[2]-28)<.1,size
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(previous))
# The dark inset gets its own matte enamel. Do not change the shared dark material on locks and door seals.
face=material('M_F2_NumberPlateFace',(.009,.016,.013),rough=.92,spec=.05)
rim=material('M_F2_NumberPlateRim',(.23,.25,.23),rough=.64,metal=.70,spec=.3)
plate=lib.load_asset(D+'/Meshes/SM_F2_NumberPlate');assert plate
for i,slot in enumerate(plate.static_materials):
    name=str(slot.get_editor_property('imported_material_slot_name')) or str(slot.material_slot_name)
    if name=='M_F2_Dark':plate.set_material(i,face)
    elif name=='M_F2_Metal':plate.set_material(i,rim)
    else:raise AssertionError(name)
assert lib.save_loaded_asset(plate)
result={'printed_notes':len(items),'number_plate_slots':[s.material_interface.get_name() for s in plate.static_materials]}
(O/'import_result.json').write_text(json.dumps(result,indent=2))
