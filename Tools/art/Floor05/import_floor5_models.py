"""Run inside Unreal Editor only when visual inspection is available.

Imports floor-5 stand models and the approved-style directory; does not alter
water, levels, saves, rule data, lighting, or existing floor art.
"""
import os
import unreal

ROOT = os.path.join(unreal.Paths.project_dir(), 'Tools', 'art', 'Floor05')
DEST = '/Game/Unchanged/Art/Floor05'
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary


def import_file(filename, folder, name, options=None):
    path = DEST + '/' + folder + '/' + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    task = unreal.AssetImportTask()
    task.filename = os.path.join(ROOT, filename)
    task.destination_path = DEST + '/' + folder
    task.destination_name = name
    task.automated = True
    task.replace_existing = False
    task.save = True
    if options is not None:
        task.options = options
    tools.import_asset_tasks([task])
    result = assets.load_asset(path)
    if not result:
        raise RuntimeError('Import failed: ' + path)
    return result


def texture(filename, name, normal=False):
    tex = import_file(filename, 'Textures', name)
    if normal:
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        # Blender's exported normals use OpenGL's positive Y; Unreal uses DirectX.
        tex.set_editor_property('flip_green_channel', True)
    assets.save_loaded_asset(tex)
    return tex


def material(name, base, normal=None):
    path = DEST + '/Materials/' + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    mat = tools.create_asset(name, DEST + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Material create failed: ' + path)
    color = edit.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 0)
    color.texture = base
    edit.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    if normal:
        n = edit.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 220)
        n.texture = normal
        n.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        edit.connect_material_property(n, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    rough = edit.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 420)
    rough.r = .88
    edit.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


base = texture('T_Stand_Concrete_BaseColor.png', 'T_F5_Stand_Concrete_BaseColor')
norm = texture('T_Stand_Concrete_Normal.png', 'T_F5_Stand_Concrete_Normal', True)
concrete = material('M_F5_Stand_Concrete', base, norm)

for source_name in ('SM_F5_Stand_Low', 'SM_F5_Stand_High'):
    name = source_name + '_V2'
    options = unreal.FbxImportUI()
    options.set_editor_property('import_mesh', True)
    options.set_editor_property('import_materials', False)
    options.set_editor_property('import_textures', False)
    options.set_editor_property('import_as_skeletal', False)
    options.static_mesh_import_data.set_editor_property('combine_meshes', True)
    options.static_mesh_import_data.set_editor_property('auto_generate_collision', False)
    mesh = import_file(source_name + '.fbx', 'Meshes', name, options)
    mesh.set_material(0, concrete)
    assets.save_loaded_asset(mesh)

map_texture = texture('T_F5_Directory.png', 'T_F5_Directory')
map_material = material('M_F5_Directory', map_texture)
map_path = DEST + '/Meshes/SM_F5_Map'
if not assets.does_asset_exist(map_path):
    board = assets.duplicate_asset('/Game/Unchanged/Art/Floor03/Meshes/SM_F3_Map', map_path)
    if not board:
        raise RuntimeError('Could not duplicate approved floor-3 directory mesh')
    found = False
    for i in range(len(board.static_materials)):
        existing = board.get_material(i)
        if existing and existing.get_name() == 'M_F3_Directory':
            board.set_material(i, map_material)
            found = True
    if not found:
        raise RuntimeError('Floor-3 map paper material slot not found; inspect before saving')
    assets.save_loaded_asset(board)

unreal.log('Floor 5 model import finished; inspect dimensions, reflections and water gameplay in PIE.')
