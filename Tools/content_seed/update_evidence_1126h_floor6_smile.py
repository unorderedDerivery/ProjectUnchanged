# 2026-11-26: floor 6's two boards get a fourth line. The office's (left): "물에 비친 자신보다 먼저 웃지 마십시오." An
# original line, so it is true; nobody here can smile, so it is always kept and nothing judges it. What copies shapes on
# this floor learns them from whoever shows them first. The right board copies it with its words moved, as it copies
# everything: "자신에게 비친 물보다 먼저 웃지 마십시오." It takes the place of rule 9 (the second red line), which is gone.
# Two runs: plain Python (seed), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
NOTES = HERE

# name: (old text, new text)
CHANGES = {
    "EV-6-01": [
        "[6층 배송 수칙]\n1. 화물은 문 옆 선반 위에 두십시오.\n2. 화물을 물에 담그지 마십시오.\n3. 물이 벽의 빨간 줄을 넘으면 계단참으로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n\n수칙은 변경되지 않았습니다.",
        "[6층 배송 수칙]\n1. 화물은 문 옆 선반 위에 두십시오.\n2. 화물을 물에 담그지 마십시오.\n3. 물이 벽의 빨간 줄을 넘으면 계단참으로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n4. 물에 비친 자신보다 먼저 웃지 마십시오.\n\n수칙은 변경되지 않았습니다."
    ],
    "EV-6-02": [
        "[6층 배송 수칙]\n1. 화물은 물에 두십시오.\n2. 화물을 문 옆 선반 위에 담그지 마십시오.\n3. 물이 계단참을 넘으면 벽의 빨간 줄로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n\n수칙은 변경되지 않았습니다.",
        "[6층 배송 수칙]\n1. 화물은 물에 두십시오.\n2. 화물을 문 옆 선반 위에 담그지 마십시오.\n3. 물이 계단참을 넘으면 벽의 빨간 줄로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n4. 자신에게 비친 물보다 먼저 웃지 마십시오.\n\n수칙은 변경되지 않았습니다."
    ]
}


def apply(rows):
    out, done = [], set()
    for r in rows:
        r = dict(r)
        if r["Name"] in CHANGES:
            old, new = CHANGES[r["Name"]]
            if r["RawText"] != old:
                raise RuntimeError("%s: already applied, or the record no longer reads as expected" % r["Name"])
            r["RawText"] = new
            done.add(r["Name"])
        out.append(r)
    if done != set(CHANGES):
        raise RuntimeError("missing: %s" % sorted(set(CHANGES) - done))
    return out


try:
    import unreal
except ImportError:
    unreal = None

if unreal is None:
    with open(SEED_JSON, encoding="utf-8") as f:
        seed = json.load(f)
    with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
        json.dump(apply(seed), f, ensure_ascii=False, indent=2)
        f.write("\n")
    print("seed updated: %s. Now run make_notes.py, then this file in the editor." % sorted(CHANGES))
else:
    ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
    library = unreal.DataTableFunctionLibrary

    def export_rows(table):
        path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
        if not library.export_data_table_to_json_file(table, path):
            raise RuntimeError("export failed")
        with open(path, encoding="utf-8") as f:
            rows = json.load(f)
        os.remove(path)
        return rows

    table = unreal.load_asset(ASSET)
    wanted = apply(export_rows(table))
    if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
        raise RuntimeError("fill failed")
    after = {r["Name"]: r for r in export_rows(table)}
    for name, (old, new) in CHANGES.items():
        if after[name]["RawText"] != new:
            raise RuntimeError("the change did not land for %s; not saving" % name)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)

    # the printed sheets on the wall, made from the seed by make_notes.py
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for n in ():
        name = "T_F2_Note_N%d" % n
        task = unreal.AssetImportTask()
        task.filename = os.path.abspath(os.path.join(NOTES, name + ".png"))
        task.destination_path = "/Game/Unchanged/Art/Floor02/Textures"
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = False
        tools.import_asset_tasks([task])
        tex = unreal.EditorAssetLibrary.load_asset("/Game/Unchanged/Art/Floor02/Textures/" + name)
        if not tex:
            raise RuntimeError("texture import failed: " + name)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        saved = unreal.EditorAssetLibrary.save_loaded_asset(tex, False) and saved
    unreal.log_warning("SAVED=%s rows=%s" % (saved, sorted(CHANGES)))
    if not saved:
        raise RuntimeError("save failed")
