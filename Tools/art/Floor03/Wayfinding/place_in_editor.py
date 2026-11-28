import unreal,json,traceback
from pathlib import Path
O=Path('C:/Users/c9606/Documents/Codex/2026-10-28/a/floor3_1125/wayfinding');D='/Game/Unchanged/Art/Floor03/Meshes/'
sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
created=[];tag='F3_Wayfinding_20261129'
try:
 assert not level.is_in_play_in_editor(),'Exit PIE before placing the signs.'
 world=unreal.EditorLevelLibrary.get_editor_world();assert world and 'UV_Villa' in world.get_name(),world
 old=[a for a in sub.get_all_level_actors() if tag in [str(x) for x in a.tags]]
 assert not old,'Already placed; refusing to duplicate or replace.'
 def mesh(name,location,yaw,label):
  asset=unreal.load_asset(name if name.startswith('/Game/') else D+name);assert asset,name
  a=sub.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*location),unreal.Rotator(yaw=yaw));assert a
  created.append(a);a.set_actor_label('F3_Guide_'+label);a.tags=[unreal.Name(tag)]
  c=a.static_mesh_component;c.set_static_mesh(asset);c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION);return a
 def red_light(location,label):
  a=sub.spawn_actor_from_class(unreal.PointLight,unreal.Vector(*location),unreal.Rotator());created.append(a);a.set_actor_label('F3_Guide_RedGlow_'+label);a.tags=[unreal.Name(tag)]
  c=a.point_light_component;c.set_mobility(unreal.ComponentMobility.MOVABLE);c.set_intensity_units(unreal.LightUnits.CANDELAS);c.set_intensity(.025);c.set_attenuation_radius(105);c.set_light_color(unreal.LinearColor(1,.055,.025,1),True);c.set_cast_shadows(False);return a
 # 3F elevation is 680 cm. Wall signs are placed just inside wall surfaces.
 arrows=[('Arrow_R',(193,650,694),180,'west_north'),('Arrow_L',(193,-650,694),180,'west_south'),('Arrow_R',(193,1050,694),180,'west_note'),('Arrow_L',(550,93,694),-90,'cross_west'),('Arrow_L',(2750,93,694),-90,'cross_east')]
 for n,p,y,label in arrows:mesh('SM_F3Guide_'+n,p,y,label)
 cabinets=[((188,650,730),180,(-1,0),'west_north'),((188,-650,730),180,(-1,0),'west_south'),((188,1108,730),180,(-1,0),'west_note'),((550,88,730),-90,(0,-1),'cross_west'),((2750,88,730),-90,(0,-1),'cross_east')]
 for (x,y,z),yaw,(dx,dy),label in cabinets:
  mesh('/Game/Unchanged/Art/LobbyTripoReview/Meshes/SM_Tripo_22_hydrant_box',(x,y,z),yaw,'cabinet_'+label)
  p=(x+dx*11,y+dy*11,z+64)
  mesh('SM_F3Guide_RedLamp',p,yaw,'red_lamp_'+label)
  red_light((p[0]+dx*4,p[1]+dy*4,p[2]),label)
 mesh('SM_F3Guide_EmergencyLight',(1050,93,900),-90,'emergency_west')
 mesh('SM_F3Guide_EmergencyLight',(2250,93,900),-90,'emergency_east')
 assert len(created)==22,len(created)
 assert unreal.EditorLevelLibrary.save_current_level(),'Could not save current level'
 info={'success':True,'actors':len(created),'arrow_count':len(arrows),'cabinets':len(cabinets),'red_lights':len(cabinets),'emergency_fixtures':2,'map':world.get_name(),'labels':[a.get_actor_label() for a in created]}
 (O/'placement_result.json').write_text(json.dumps(info,indent=2));unreal.log('F3_WAYFINDING_PLACED '+json.dumps(info))
except Exception:
 for a in reversed(created):sub.destroy_actor(a)
 (O/'placement_error.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
