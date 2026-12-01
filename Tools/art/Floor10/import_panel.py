import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/models'
dest='/Game/Unchanged/Art/Floor10'; lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools(); edit=unreal.MaterialEditingLibrary
mats={}
for name,color,emission,rough in [('M_F10_PanelFrame',(.45,.47,.46),False,.55),('M_F10_PanelDiffuser',(.8,.83,.84),True,.68)]:
    path=dest+'/Materials/'+name
    if lib.does_asset_exist(path): mats[name]=lib.load_asset(path); continue
    m=tools.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0); c.constant=unreal.LinearColor(*color,1)
    edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
    if emission: edit.connect_material_property(c,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    n=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,200);n.r=rough
    edit.connect_material_property(n,'',unreal.MaterialProperty.MP_ROUGHNESS); edit.recompile_material(m); lib.save_loaded_asset(m); mats[name]=m
ui=unreal.FbxImportUI(); ui.automated_import_should_detect_type=False; ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.convert_scene=True;ui.static_mesh_import_data.convert_scene_unit=True
ui.static_mesh_import_data.auto_generate_collision=False;ui.static_mesh_import_data.generate_lightmap_u_vs=False
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
try:
    task=unreal.AssetImportTask();task.filename=str(root/'SM_F10_CeilingPanel.fbx');task.destination_path=dest+'/Meshes'
    task.destination_name='SM_F10_CeilingPanel';task.automated=True;task.save=True;task.replace_existing=False;task.options=ui;task.factory=unreal.FbxFactory()
    tools.import_asset_tasks([task]);mesh=lib.load_asset(dest+'/Meshes/SM_F10_CeilingPanel')
    if not mesh:raise RuntimeError('Panel import failed')
    for i,slot in enumerate(mesh.static_materials):
        name=str(slot.get_editor_property('imported_material_slot_name'))
        if name not in mats:raise RuntimeError('Unknown slot '+name)
        mesh.set_material(i,mats[name])
    lib.save_loaded_asset(mesh); unreal.log('F10_PANEL_IMPORT_OK')
finally:unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
