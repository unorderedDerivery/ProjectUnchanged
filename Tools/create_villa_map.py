# Creates the empty map that hosts the procedural villa slice.
# Run: UnrealEditor-Cmd.exe ProjectUnchanged.uproject -run=pythonscript -script="<abs path>/Tools/create_villa_map.py"
# The map stays empty on purpose: AUnchangedGameMode spawns AUnchangedVilla at runtime.
import unreal

MAP_DIR = "/Game/Unchanged/Maps"
MAP_NAME = "UV_Villa"
MAP_PATH = f"{MAP_DIR}/{MAP_NAME}"

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.log(f"[create_villa_map] {MAP_PATH} already exists, nothing to do")
else:
    world = unreal.AssetToolsHelpers.get_asset_tools().create_asset(MAP_NAME, MAP_DIR, unreal.World, unreal.WorldFactory())
    if world is None:
        raise RuntimeError("[create_villa_map] failed to create world asset")
    if not unreal.EditorAssetLibrary.save_loaded_asset(world, False):
        raise RuntimeError("[create_villa_map] failed to save world asset")
    unreal.log(f"[create_villa_map] created {MAP_PATH}")
