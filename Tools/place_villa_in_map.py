# Puts one AUnchangedVilla actor into UV_Villa so the layout is drawn when the map opens in the editor.
# The game mode finds this actor in play instead of spawning its own.
# Run (editor closed):
#   UnrealEditor-Cmd.exe ProjectUnchanged.uproject -run=pythonscript -script="<abs path>/Tools/place_villa_in_map.py" -unattended -nullrhi

import unreal

MAP_PATH = "/Game/Unchanged/Maps/UV_Villa"

if not unreal.EditorLevelLibrary.load_level(MAP_PATH):
    raise RuntimeError(f"could not load {MAP_PATH}")

villa_class = unreal.load_class(None, "/Script/ProjectUnchanged.UnchangedVilla")
actors = unreal.EditorLevelLibrary.get_all_level_actors()
existing = [a for a in actors if a.get_class() == villa_class]

if existing:
    print("villa already placed:", len(existing))
else:
    unreal.EditorLevelLibrary.spawn_actor_from_class(villa_class, unreal.Vector(0, 0, 0))
    if not unreal.EditorLevelLibrary.save_current_level():
        raise RuntimeError("saving the map failed")
    print("villa placed in", MAP_PATH)
