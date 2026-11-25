# 2026-11-26: floor 5's new rule, on the board only the water shows (EV-5-02, the one whose lines are all there): a box the
# water shows on a door's stand that is not on it means that door's cargo is not set down there but handed back at the
# counter (R5_MIRRORED_BOX; 501 on day 7, 508 on day 8). User: "배송할때 물에비치는 상자가 있으면 배송하지 않는다 ...
# 그 상자는 경비실로 반환". Two runs: plain Python (seed), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
NOTES = HERE

# name: (old text, new text)
CHANGES = {
    "EV-5-02": [
        "[5층 배송 수칙]\n1. 화물은 문 옆 받침 위에 두십시오. 두드리지 않아도 됩니다.\n2. 문 아래에서 물결이 번져 나오는 동안에는 그 문에 화물을 두지 마십시오. 물결이 멎은 뒤에 두십시오.\n3. 받침이 물에 잠겨 있으면 그 문에 화물을 두지 마십시오. 화물이 물에 닿아서는 안 됩니다.\n\n수칙은 변경되지 않았습니다.",
        "[5층 배송 수칙]\n1. 화물은 문 옆 받침 위에 두십시오. 두드리지 않아도 됩니다.\n2. 문 아래에서 물결이 번져 나오는 동안에는 그 문에 화물을 두지 마십시오. 물결이 멎은 뒤에 두십시오.\n3. 받침이 물에 잠겨 있으면 그 문에 화물을 두지 마십시오. 화물이 물에 닿아서는 안 됩니다.\n4. 물에 비친 받침에 상자가 놓여 있으면 그 문에 화물을 두지 마십시오. 그 화물은 1층 카운터에 돌려주십시오.\n\n수칙은 변경되지 않았습니다."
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
