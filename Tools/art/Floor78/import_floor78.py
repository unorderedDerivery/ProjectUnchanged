"""Import 7/8 floor drafts in isolation; never replace existing project assets."""
import json, os, traceback
import unreal

root = os.path.join(unreal.Paths.project_dir(), 'Tools', 'art', 'Floor78')
dest = '/Game/Unchanged/Art/Floor78'
lib = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary

def load(path):
    a = lib.load_asset(path)
    if not a: raise RuntimeError('Missing asset: ' + path)
    return a

def import_asset(file_path, subdir, name, options=None, factory=None, overwrite=False):
    target = dest + '/' + subdir + '/' + name
    if lib.does_asset_exist(target) and not overwrite: return load(target)
    task = unreal.AssetImportTask()
    task.filename = file_path
    task.destination_path = dest + '/' + subdir
    task.destination_name = name
    task.automated = True
    task.replace_existing = overwrite
    task.save = True
    if options: task.options = options
    if factory: task.factory = factory
    at.import_asset_tasks([task])
    return load(target)

def make_material(name, rgb=None, texture=None, masked=False, metal=0.0, rough=.85):
    path=dest+'/Materials/'+name
    if lib.does_asset_exist(path): return load(path)
    m=at.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    if masked:
        m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property('two_sided',True)
        m.set_editor_property('opacity_mask_clip_value',0.125)
    if texture:
        t=edit.create_material_expression(m,unreal.MaterialExpressionTextureSample,-500,0)
        t.texture=texture
        if masked:
            c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-500,-200)
            c.constant=unreal.LinearColor(.56,.53,.46,1)
            edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
            edit.connect_material_property(t,'A',unreal.MaterialProperty.MP_OPACITY_MASK)
        else: edit.connect_material_property(t,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        c=edit.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-500,0)
        c.constant=unreal.LinearColor(*(rgb or (.25,.25,.25)),1)
        edit.connect_material_property(c,'',unreal.MaterialProperty.MP_BASE_COLOR)
    for prop,value in ((unreal.MaterialProperty.MP_METALLIC,metal),(unreal.MaterialProperty.MP_ROUGHNESS,rough)):
        c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-300,250)
        c.r=value
        edit.connect_material_property(c,'',prop)
    edit.recompile_material(m)
    if not lib.save_loaded_asset(m): raise RuntimeError('Could not save material: '+name)
    return m

def make_surface(name, texture, wall):
    path=dest+'/Materials/'+name
    if lib.does_asset_exist(path): return load(path)
    m=at.create_asset(name,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    def input_def(n):
        x=unreal.CustomInput(); x.set_editor_property('input_name',n);return x
    p=edit.create_material_expression(m,unreal.MaterialExpressionWorldPosition,-900,0)
    n=edit.create_material_expression(m,unreal.MaterialExpressionVertexNormalWS,-900,200)
    uv=edit.create_material_expression(m,unreal.MaterialExpressionCustom,-650,0)
    uv.set_editor_property('inputs',[input_def('P'),input_def('N')])
    uv.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    uv.set_editor_property('code','float2 q=abs(N.z)>.7?P.xy:(abs(N.x)>abs(N.y)?P.yz:P.xz); return frac(q/200.0);')
    edit.connect_material_expressions(p,'',uv,'P');edit.connect_material_expressions(n,'',uv,'N')
    sample=edit.create_material_expression(m,unreal.MaterialExpressionTextureSample,-400,0);sample.texture=texture
    edit.connect_material_expressions(uv,'',sample,'UVs')
    if wall:
        color=edit.create_material_expression(m,unreal.MaterialExpressionCustom,-100,0)
        color.set_editor_property('inputs',[input_def('C'),input_def('P')])
        color.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        color.set_editor_property('code','float z=fmod(P.z+0.01,340.0); return C*lerp(float3(.30,.39,.34),float3(.78,.76,.69),step(108.0,z));')
        edit.connect_material_expressions(sample,'RGB',color,'C');edit.connect_material_expressions(p,'',color,'P')
        edit.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
    else: edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    c=edit.create_material_expression(m,unreal.MaterialExpressionConstant,-350,300);c.r=.92
    edit.connect_material_property(c,'',unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(m)
    if not lib.save_loaded_asset(m): raise RuntimeError('Could not save '+name)
    return m

try:
    textures={}
    for name in ['T_F78_Bootprint_L_padded','T_F78_Wall','T_F78_Floor','T_F78_Brick','T_F78_Plywood','T_F78_Concrete','T_F78_Cardboard']:
        textures[name]=import_asset(os.path.join(root,'textures',name+'.png'),'Textures',name)
    spec={
      'M_F78_AgedMetal':((.21,.215,.19),None,.7,.58),
      'M_F78_DarkFittings':((.075,.073,.06),None,.55,.66),
      'M_F78_Diffuser':((.65,.62,.51),None,0,.45),
      'M_F78_Mortar':((.24,.22,.19),None,0,.95),
      'M_F78_WornWood':(None,'T_F78_Plywood',0,.88),
      'M_F78_PlywoodEdge':(None,'T_F78_Plywood',0,.92),
      'M_F78_DryConcrete':(None,'T_F78_Concrete',0,.96),
      'M_F78_DryConcreteVar':(None,'T_F78_Concrete',0,.96),
      'M_F78_Cardboard':(None,'T_F78_Cardboard',0,.95),
      'M_F78_AgedPaperTape':((.38,.32,.23),None,0,.78),
      'M_F78_LabelBlank':((.65,.63,.55),None,0,.95),
      'M_F78_CableRubber':((.045,.045,.04),None,0,.9),
      'M_F78_NailSilver':((.56,.57,.55),None,.8,.46),
      'M_F78_AlarmRed':((.24,.035,.026),None,.35,.68),
      'M_F78_BluePilotLens':((.035,.15,.36),None,0,.3),
      'M_F78_AmberLampLens':((.65,.30,.075),None,0,.45)}
    for i in range(5): spec['M_F78_Brick_%02d'%i]=(None,'T_F78_Brick',0,.87)
    mats={name:make_material(name,rgb,textures.get(tex),False,metal,rough) for name,(rgb,tex,metal,rough) in spec.items()}
    mats['M_F78_DustFootprint']=make_material('M_F78_DustFootprint',texture=textures['T_F78_Bootprint_L_padded'],masked=True,rough=1)
    make_surface('M_F78_Wall',textures['T_F78_Wall'],True)
    make_surface('M_F78_Floor',textures['T_F78_Floor'],False)
    names=['SM_F78_Conduit200','SM_F78_BulkheadLight','SM_F78_BrickedDoor_V2','SM_F78_Footprint_L','SM_F78_Footprint_R','SM_F78_CableBundle200','SM_F78_EmbeddedParcel','SM_F78_NoteNail','SM_F78_AlarmBellBlue','SM_F78_SodiumWallLamp','SM_F78_StairTread200','SM_F78_BridgeCap100','SM_F78_MaterialPile']
    result={}
    old=unreal.SystemLibrary.get_console_variable_int_value('Interchange.FeatureFlags.Import.FBX')
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    try:
        for name in names:
            ui=unreal.FbxImportUI();ui.automated_import_should_detect_type=False
            ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
            ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.import_animations=False
            data=ui.static_mesh_import_data;data.combine_meshes=True;data.convert_scene=True;data.convert_scene_unit=True
            data.auto_generate_collision=False;data.generate_lightmap_u_vs=False
            data.import_uniform_scale=1.0
            # A fresh asset is necessary: FBX reimport can retain the original
            # import scale even if a new scale is provided in AssetImportTask.
            mesh=import_asset(os.path.join(root,'models',name+'.fbx'),'Meshes',name+'_UE',ui,unreal.FbxFactory())
            slots=[]
            for i,slot in enumerate(mesh.static_materials):
                slotname=str(slot.get_editor_property('imported_material_slot_name'))
                if slotname not in mats: raise RuntimeError('Unknown material '+name+' '+slotname)
                mesh.set_material(i,mats[slotname]);slots.append(slotname)
            if not lib.save_loaded_asset(mesh): raise RuntimeError('Mesh save failed: '+name)
            b=mesh.get_bounding_box(); result[name]={'bounds_cm':[b.max.x-b.min.x,b.max.y-b.min.y,b.max.z-b.min.z], 'slots':slots}
    finally: unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX '+str(old))
    with open(os.path.join(root,'import_result.json'),'w',encoding='utf-8') as f: json.dump(result,f,indent=2)
    unreal.log('FLOOR78_IMPORT_OK')
except Exception:
    with open(os.path.join(root,'import_error.txt'),'w',encoding='utf-8') as f: f.write(traceback.format_exc())
    raise
