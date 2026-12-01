import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/surfaces'; dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools();edit=unreal.MaterialEditingLibrary
t=unreal.AssetImportTask();t.filename=str(root/'T_F10_DoorFilm.png');t.destination_path=dest+'/Textures';t.destination_name='T_F10_DoorFilm';t.automated=True;t.save=True;t.replace_existing=False
tools.import_asset_tasks([t]);texture=lib.load_asset(dest+'/Textures/T_F10_DoorFilm')
if not texture:raise RuntimeError('Door film texture import failed')
path=dest+'/Materials/M_F10_DoorFilm'
if lib.does_asset_exist(path):raise RuntimeError('Refusing to replace '+path)
m=tools.create_asset('M_F10_DoorFilm',dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
sample=edit.create_material_expression(m,unreal.MaterialExpressionTextureSample,-400,0);sample.texture=texture
edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
for prop,val in [(unreal.MaterialProperty.MP_ROUGHNESS,.38),(unreal.MaterialProperty.MP_SPECULAR,.4)]:
    c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,200);c.r=val;edit.connect_material_property(c,'',prop)
edit.recompile_material(m);lib.save_loaded_asset(m);unreal.log('F10_DOOR_FILM_OK')
