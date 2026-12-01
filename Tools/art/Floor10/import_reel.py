import unreal, json
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10'
dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
name='SM_CableReel'
ui=unreal.FbxImportUI(); ui.automated_import_should_detect_type=False
ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
ui.import_as_skeletal=False; ui.import_materials=False; ui.import_textures=False; ui.import_animations=False
ui.static_mesh_import_data.combine_meshes=True; ui.static_mesh_import_data.convert_scene=True
ui.static_mesh_import_data.convert_scene_unit=True; ui.static_mesh_import_data.auto_generate_collision=False
ui.static_mesh_import_data.generate_lightmap_u_vs=False
old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
try:
    task=unreal.AssetImportTask(); task.filename=str(root/'models'/('SM_CableReel.fbx'))
    task.destination_path=dest+'/Meshes'; task.destination_name=name; task.automated=True
    task.replace_existing=True; task.save=True; task.options=ui; task.factory=unreal.FbxFactory()
    tools.import_asset_tasks([task]); mesh=lib.load_asset(dest+'/Meshes/'+name)
    if not mesh: raise RuntimeError('Reel import failed')
    slots=[]
    for i,slot in enumerate(mesh.static_materials):
        slotname=str(slot.get_editor_property('imported_material_slot_name'))
        m=lib.load_asset(dest+'/Materials/'+slotname)
        if not m: raise RuntimeError('Unknown material '+slotname)
        mesh.set_material(i,m); slots.append(slotname)
    if not lib.save_loaded_asset(mesh): raise RuntimeError('Could not save reel')
    b=mesh.get_bounding_box()
    report={'min':[b.min.x,b.min.y,b.min.z],'max':[b.max.x,b.max.y,b.max.z],'slots':slots}
    (root/'reel_import_result.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    unreal.log('F10_REEL_IMPORT_OK')
finally:
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
