import os, json, traceback
import unreal

root = os.path.join(unreal.Paths.project_dir(), 'Tools', 'art', 'Floor10')
dest = '/Game/Unchanged/Art/Floor10'
lib = unreal.EditorAssetLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
spec = {
 'M_F10_Steel': ((.085,.09,.085), .7,.48,False),
 'M_F10_Rubber': ((.025,.027,.026), .05,.85,False),
 'M_F10_WorkYellow': ((.45,.30,.045), .12,.53,False),
 'M_F10_Lens': ((.75,.70,.55), .05,.28,True),
 'M_F10_Hardware': ((.27,.28,.26), .78,.36,False),
 'M_F10_ReelOrange': ((.48,.19,.035), .08,.58,False),
 'M_F10_PlugPale': ((.76,.75,.68), .0,.55,False),
}
names = ['SM_WorkLampStand','SM_WorkLampHead','SM_CableReel','SM_LampCable','SM_LampCableLoose']
def material(name, color, metal, rough, emissive):
    target=dest+'/Materials/'+name
    if lib.does_asset_exist(target): return lib.load_asset(target)
    m=assets.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0)
    c.constant=unreal.LinearColor(*color,1); edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
    if emissive: edit.connect_material_property(c,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    for prop,val in ((unreal.MaterialProperty.MP_METALLIC,metal),(unreal.MaterialProperty.MP_ROUGHNESS,rough)):
        n=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,150); n.r=val; edit.connect_material_property(n,'',prop)
    edit.recompile_material(m); lib.save_loaded_asset(m)
    return m
try:
    mats={name:material(name,*args) for name,args in spec.items()}
    report={}
    old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    try:
        for name in names:
            target=dest+'/Meshes/'+name
            ui=unreal.FbxImportUI(); ui.automated_import_should_detect_type=False
            ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
            ui.import_as_skeletal=False; ui.import_materials=False; ui.import_textures=False; ui.import_animations=False
            ui.static_mesh_import_data.combine_meshes=True; ui.static_mesh_import_data.convert_scene=True
            ui.static_mesh_import_data.convert_scene_unit=True; ui.static_mesh_import_data.auto_generate_collision=False
            ui.static_mesh_import_data.generate_lightmap_u_vs=False
            task=unreal.AssetImportTask(); task.filename=os.path.join(root,'models',name+'.fbx')
            task.destination_path=dest+'/Meshes'; task.destination_name=name; task.automated=True; task.save=True
            task.replace_existing=True; task.options=ui; task.factory=unreal.FbxFactory()
            assets.import_asset_tasks([task]); mesh=lib.load_asset(target)
            if not mesh: raise RuntimeError('Import failed '+name)
            slots=[]
            for i,slot in enumerate(mesh.static_materials):
                slotname=str(slot.get_editor_property('imported_material_slot_name'))
                if slotname not in mats: raise RuntimeError('Unexpected material '+name+' '+slotname)
                mesh.set_material(i,mats[slotname]); slots.append(slotname)
            lib.save_loaded_asset(mesh)
            b=mesh.get_bounding_box()
            report[name]={'min':[b.min.x,b.min.y,b.min.z], 'max':[b.max.x,b.max.y,b.max.z], 'materials':slots}
    finally: unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
    with open(os.path.join(root,'lamp_import_result.json'),'w',encoding='utf-8') as f: json.dump(report,f,indent=2)
    unreal.log('FLOOR10_LAMP_IMPORT_OK')
except Exception:
    with open(os.path.join(root,'lamp_import_error.txt'),'w',encoding='utf-8') as f: f.write(traceback.format_exc())
    raise
