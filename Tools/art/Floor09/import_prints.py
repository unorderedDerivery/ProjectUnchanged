import unreal
from pathlib import Path

root = Path(unreal.Paths.project_dir()) / 'Tools/art/Floor09/textures'
dest = '/Game/Unchanged/Art/Floor09'
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary

for suffix in ['PostingRules', 'Directory', 'Note_N1', 'Note_N2', 'Note_N3']:
    texname = 'T_F9_' + suffix
    matname = 'M_F9_' + suffix
    task = unreal.AssetImportTask()
    task.filename = str(root / (texname + '.png'))
    task.destination_path = dest + '/Textures'
    task.destination_name = texname
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])
    texture = lib.load_asset(dest + '/Textures/' + texname)
    if not texture:
        raise RuntimeError('Missing imported texture: ' + texname)
    texture.set_editor_property('srgb', True)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    if not lib.save_loaded_asset(texture):
        raise RuntimeError('Could not save ' + texname)
    path = dest + '/Materials/' + matname
    material = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(matname, dest + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    edit.delete_all_material_expressions(material)
    material.set_editor_property('two_sided', True)
    sample = edit.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 0)
    sample.texture = texture
    edit.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    for prop, value in [(unreal.MaterialProperty.MP_ROUGHNESS, .95), (unreal.MaterialProperty.MP_SPECULAR, .05)]:
        constant = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 200)
        constant.r = value
        edit.connect_material_property(constant, '', prop)
    edit.recompile_material(material)
    if not lib.save_loaded_asset(material):
        raise RuntimeError('Could not save ' + path)
    unreal.log('F9_PRINT_OK ' + path)
