import unreal
from pathlib import Path
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.load_class(None,'/Script/ProjectUnchanged.UnchangedVilla'))
lines=[]
for actor in actors:
    for c in actor.get_components_by_class(unreal.StaticMeshComponent):
        loc=c.get_world_location();mesh=c.get_editor_property('static_mesh')
        if mesh and abs(loc.x-1700)<400 and 150<loc.y<500 and 2360<loc.z<2650:
            s=c.get_world_scale();name=mesh.get_name()
            lines.append(f'{name} {loc.x:.1f} {loc.y:.1f} {loc.z:.1f} scale {s.x:.3f} {s.y:.3f} {s.z:.3f}')
Path(r'C:/Users/c9606/Documents/Codex/2026-10-28/a/floor78_1130/pie_components.txt').write_text('\n'.join(lines),encoding='utf-8')
unreal.log('F78_INSPECTION '+str(len(lines)))
