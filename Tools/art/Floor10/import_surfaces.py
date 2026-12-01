import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir())/'Tools/art/Floor10/surfaces'
dest='/Game/Unchanged/Art/Floor10'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); edit=unreal.MaterialEditingLibrary
entries=[('ConcreteWall',.91),('ConcreteFloor',.90),('ConcreteSlab',.93),('FloorSheet',.46)]
def inp(n):
    x=unreal.CustomInput(); x.set_editor_property('input_name',n); return x
for suffix,rough in entries:
    tname='T_F10_'+suffix; mname='M_F10_'+suffix
    task=unreal.AssetImportTask(); task.filename=str(root/(tname+'.png')); task.destination_path=dest+'/Textures'; task.destination_name=tname
    task.automated=True; task.replace_existing=False; task.save=True; tools.import_asset_tasks([task])
    texture=lib.load_asset(dest+'/Textures/'+tname)
    if not texture: raise RuntimeError('Missing texture '+tname)
    path=dest+'/Materials/'+mname
    if lib.does_asset_exist(path): raise RuntimeError('Refusing to overwrite '+path)
    mat=tools.create_asset(mname,dest+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    p=edit.create_material_expression(mat,unreal.MaterialExpressionWorldPosition,-900,0)
    normal=edit.create_material_expression(mat,unreal.MaterialExpressionVertexNormalWS,-900,200)
    uv=edit.create_material_expression(mat,unreal.MaterialExpressionCustom,-650,0)
    uv.set_editor_property('inputs',[inp('P'),inp('N')]); uv.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    uv.set_editor_property('code','float2 q=abs(N.z)>.7?P.xy:(abs(N.x)>abs(N.y)?P.yz:P.xz); return frac(q/200.0);')
    edit.connect_material_expressions(p,'',uv,'P'); edit.connect_material_expressions(normal,'',uv,'N')
    sample=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-400,0); sample.texture=texture
    edit.connect_material_expressions(uv,'',sample,'UVs'); edit.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    n=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-300,200); n.r=rough
    edit.connect_material_property(n,'',unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(mat)
    if not lib.save_loaded_asset(mat): raise RuntimeError('Save failed '+path)
    unreal.log('F10_SURFACE_OK '+path)
