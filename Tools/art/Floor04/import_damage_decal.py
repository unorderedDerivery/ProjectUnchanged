import unreal, json, traceback
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04'); D='/Game/Unchanged/Art/Floor04'
lib=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); ml=unreal.MaterialEditingLibrary
try:
 t=unreal.AssetImportTask();t.filename=str(O/'textures/T_F4_Gouges_01.png');t.destination_path=D+'/Textures';t.destination_name='T_F4_Gouges_01';t.automated=True;t.replace_existing=True;t.save=True;tools.import_asset_tasks([t]);tex=lib.load_asset(D+'/Textures/T_F4_Gouges_01');assert tex
 tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP);assert lib.save_loaded_asset(tex)
 name='M_F4_Gouges_01';path=D+'/Materials/'+name
 m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,D+'/Materials',unreal.Material,unreal.MaterialFactoryNew());ml.delete_all_material_expressions(m)
 m.set_editor_property('material_domain',unreal.MaterialDomain.MD_DEFERRED_DECAL);m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
 t=ml.create_material_expression(m,unreal.MaterialExpressionTextureSample,-700,0);t.texture=tex;ml.connect_material_property(t,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
 c=ml.create_material_expression(m,unreal.MaterialExpressionCustom,-300,200);i=unreal.CustomInput();i.set_editor_property('input_name','A');c.set_editor_property('inputs',[i]);c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1);c.set_editor_property('code','return smoothstep(0.10,0.65,A);');ml.connect_material_expressions(t,'A',c,'A');ml.connect_material_property(c,'',unreal.MaterialProperty.MP_OPACITY)
 ml.recompile_material(m);assert lib.save_loaded_asset(m)
 (O/'damage_decal_import.json').write_text(json.dumps({'success':True,'material':path},indent=2));unreal.log('FLOOR4_DAMAGE_DECAL_IMPORTED')
except Exception:
 (O/'damage_decal_import_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
