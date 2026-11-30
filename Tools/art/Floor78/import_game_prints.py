import json, os, unreal

root=os.path.join(unreal.Paths.project_dir(),'Tools','art','Floor78','evidence_prints')
dest='/Game/Unchanged/Art/Floor78'
lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();edit=unreal.MaterialEditingLibrary
items=json.load(open(os.path.join(root,'manifest.json'),encoding='utf-8'))['items']

def printed_material(name, texture):
    path=dest+'/Materials/'+name
    if lib.does_asset_exist(path): return lib.load_asset(path)
    m=tools.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    m.set_editor_property('two_sided',True)
    node=edit.create_material_expression(m,unreal.MaterialExpressionTextureSample,-350,0);node.texture=texture
    edit.connect_material_property(node,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.95),(unreal.MaterialProperty.MP_SPECULAR,.05)]:
        c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-350,250);c.r=value;edit.connect_material_property(c,'',prop)
    edit.recompile_material(m)
    if not lib.save_loaded_asset(m): raise RuntimeError('Could not save '+path)
    return m

for item in items:
    path=dest+'/Textures/'+item['texture']
    if lib.does_asset_exist(path): texture=lib.load_asset(path)
    else:
        task=unreal.AssetImportTask();task.filename=os.path.join(root,item['texture']+'.png')
        task.destination_path=dest+'/Textures';task.destination_name=item['texture']
        task.automated=True;task.replace_existing=False;task.save=True
        tools.import_asset_tasks([task]);texture=lib.load_asset(path)
    if not texture: raise RuntimeError('Missing texture '+path)
    texture.set_editor_property('srgb',True)
    texture.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    lib.save_loaded_asset(texture)
    printed_material(item['material'],texture)

maptex=lib.load_asset('/Game/Unchanged/Data/Photos/T_EV7_Map13')
if not maptex: raise RuntimeError('13-team map texture missing')
printed_material('M_F78_Print_7_MAP',maptex)
unreal.log('F78_EVIDENCE_PRINTS_OK '+str(len(items)))
