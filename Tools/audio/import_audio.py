# Imports Tools/audio/wav/*.wav into /Game/Unchanged/Audio. Run by the editor commandlet:
# UnrealEditor-Cmd.exe ProjectUnchanged.uproject -run=pythonscript -script="Tools/audio/import_audio.py" -unattended -nullrhi

import glob
import os
import unreal

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wav")
DEST = "/Game/Unchanged/Audio"
LOOPING = {"SW_Ambience", "SW_Follow", "SW_Dread", "SW_Wade", "SW_LampHum", "SW_LampHumTube"}
# UNCHANGED_AUDIO_ONLY="SW_A,SW_B" imports just those, so sounds that didn't change keep their assets untouched
ONLY = {name for name in os.environ.get("UNCHANGED_AUDIO_ONLY", "").split(",") if name}

tasks = []
for path in glob.glob(os.path.join(SRC, "*.wav")):
    if ONLY and os.path.splitext(os.path.basename(path))[0] not in ONLY:
        continue
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DEST
    task.replace_existing = True
    task.automated = True
    task.save = True
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for name in LOOPING:
    if ONLY and name not in ONLY:
        continue
    wave = unreal.load_asset(DEST + "/" + name)
    wave.set_editor_property("looping", True)
    unreal.EditorAssetLibrary.save_loaded_asset(wave)

print("imported", len(tasks), "sounds")
