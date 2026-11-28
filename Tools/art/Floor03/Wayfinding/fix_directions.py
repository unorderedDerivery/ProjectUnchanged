import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Documents/Codex/2026-10-28/a/floor3_1125/wayfinding')
try:
 assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
 actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
 desired={'F3_Guide_west_north':'SM_F3Guide_Arrow_R','F3_Guide_west_note':'SM_F3Guide_Arrow_R','F3_Guide_west_south':'SM_F3Guide_Arrow_L'}
 for label,name in desired.items():
  found=[a for a in actors if a.get_actor_label()==label and 'F3_Wayfinding_20261129' in [str(t) for t in a.tags]];assert len(found)==1,label
  m=unreal.load_asset('/Game/Unchanged/Art/Floor03/Meshes/'+name);assert m;found[0].static_mesh_component.set_static_mesh(m)
 assert unreal.EditorLevelLibrary.save_current_level()
 (O/'directions_result.json').write_text(json.dumps({'success':True,'swapped':desired},indent=2))
except Exception:(O/'directions_error.txt').write_text(traceback.format_exc());raise
