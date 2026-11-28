import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Documents/Codex/2026-10-28/a/floor3_1125/wayfinding');lib=unreal.EditorAssetLibrary;ml=unreal.MaterialEditingLibrary
try:
 level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);assert not level.is_in_play_in_editor()
 allactors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
 group=[a for a in allactors if 'F3_Wayfinding_20261129' in [str(t) for t in a.tags]];assert len(group)==22,len(group)
 for a in group:
  label=a.get_actor_label()
  if label.startswith('F3_Guide_RedGlow_'):a.point_light_component.set_intensity(.025)
  if label in ['F3_Guide_west_north','F3_Guide_west_south','F3_Guide_west_note']:
   p=a.get_actor_location();p.x=193;a.set_actor_location(p,False,False)
  if label in ['F3_Guide_cross_west','F3_Guide_cross_east']:
   p=a.get_actor_location();p.y=93;a.set_actor_location(p,False,False)
  if label in ['F3_Guide_emergency_west','F3_Guide_emergency_east']:
   p=a.get_actor_location();p.y=93;a.set_actor_location(p,False,False)
 for name,old,new in [('M_F3Guide_Phosphor',.12,.45),('M_F3Guide_Red',.32,.12)]:
  mat=lib.load_asset('/Game/Unchanged/Art/Floor03/Materials/'+name);assert mat
  if 'Phosphor' in name:mat.set_editor_property('two_sided',True)
  hit=0
  for n in ml.get_material_expressions(mat):
   if isinstance(n,unreal.MaterialExpressionConstant) and abs(n.get_editor_property('r')-old)<.0001:n.set_editor_property('r',new);hit+=1
  assert hit==1,(name,hit);ml.recompile_material(mat);assert lib.save_loaded_asset(mat)
 assert unreal.EditorLevelLibrary.save_current_level()
 (O/'tune_result.json').write_text(json.dumps({'success':True,'red_candelas':.025,'arrow_material_two_sided':True,'arrows_moved_outside_wall':5},indent=2))
except Exception:
 (O/'tune_error.txt').write_text(traceback.format_exc());raise
