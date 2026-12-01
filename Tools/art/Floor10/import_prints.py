import unreal
from pathlib import Path

root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/textures'
dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
edit=unreal.MaterialEditingLibrary
for suffix in ['01','01X','02','03','N0','N1','N2','N3','L1','L3','K1','M1','R1']:
    tname='T_F10_Print_'+suffix; mname='M_F10_Print_'+suffix
    target=dest+'/Textures/'+tname
    task=unreal.AssetImportTask(); task.filename=str(root/(tname+'.png')); task.destination_path=dest+'/Textures'
    task.destination_name=tname; task.automated=True; task.replace_existing=True; task.save=True
    tools.import_asset_tasks([task]); tex=lib.load_asset(target)
    if not tex: raise RuntimeError('Failed to import '+target)
    tex.set_editor_property('srgb',True); tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    lib.save_loaded_asset(tex)
    path=dest+'/Materials/'+mname
    if lib.does_asset_exist(path): raise RuntimeError('Refusing to overwrite '+path)
    mat=tools.create_asset(mname,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    sample=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-400,0); sample.texture=tex
    edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    for prop,value in [(unreal.MaterialProperty.MP_ROUGHNESS,.95),(unreal.MaterialProperty.MP_SPECULAR,.05)]:
        c=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-300,200); c.r=value
        edit.connect_material_property(c,'',prop)
    edit.recompile_material(mat)
    if not lib.save_loaded_asset(mat): raise RuntimeError('Failed to save '+path)
    unreal.log('F10_PRINT_OK '+path)
