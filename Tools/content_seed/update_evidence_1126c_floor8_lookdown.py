# 2026-11-26: floor 8's board line 1 is a new rule, "다리 위에서는 아래를 내려다보지 마십시오" (R8_NO_LOOK_DOWN). What it
# said before (the green lamp does not go out for an empty hand) was floor 8's condition of the shared board's line 3 and
# moves there. Line numbers stay, so 11조's red letters ("여덟층넷째는참") still point at the bell line.
# Two runs: plain Python (rewrites DT_UnchangedEvidence.json), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
NOTES = HERE

# name: (old text, new text)
CHANGES = {
    "EV-78-01": [
        "[7·8층 공통 수칙]\n1. 화물은 문 앞에 두십시오.\n2. 발소리가 따라오면 멈춰서 돌아보십시오. 층 안의 계단에서도 같습니다.\n3. 이 두 층의 등은 흰 것뿐입니다. 초록 불은 끄고 지나가십시오.\n4. 못으로 박힌 종이는 촬영하지 마십시오.\n5. 발자국이 찍힌 길로 되돌아가지 마십시오.\n수칙은 변경되지 않았습니다.",
        "[7·8층 공통 수칙]\n1. 화물은 문 앞에 두십시오.\n2. 발소리가 따라오면 멈춰서 돌아보십시오. 층 안의 계단에서도 같습니다.\n3. 이 두 층의 등은 흰 것뿐입니다. 초록 불은 끄고 지나가십시오. 8층에서는 빈손일 때 꺼지지 않습니다.\n4. 못으로 박힌 종이는 촬영하지 마십시오.\n5. 발자국이 찍힌 길로 되돌아가지 마십시오.\n수칙은 변경되지 않았습니다."
    ],
    "EV-8-01": [
        "[8층 배송 수칙]\n1. 빈손일 때는 초록 불이 꺼지지 않습니다. 돌아가십시오.\n2. 다리는 화물을 든 채로만 건너십시오.\n3. 보내는 이가 같은 화물은 이어서 두지 마십시오.\n수칙은 변경되지 않았습니다.",
        "[8층 배송 수칙]\n1. 다리 위에서는 아래를 내려다보지 마십시오.\n2. 다리는 화물을 든 채로만 건너십시오.\n3. 보내는 이가 같은 화물은 이어서 두지 마십시오.\n수칙은 변경되지 않았습니다."
    ],
    "EV-8-02": [
        "[8층 배송 수칙]\n1. 빈손일 때는 초록 불이 꺼지지 않습니다. 돌아가십시오.\n2. 다리는 화물을 든 채로만 건너십시오.\n3. 보내는 이가 같은 화물은 이어서 두지 마십시오.\n4. 누르지 않았는데 벨이 울린 집에는, 다른 화물을 든 채로 두지 마십시오.\n수칙은 변경되지 않았습니다.",
        "[8층 배송 수칙]\n1. 다리 위에서는 아래를 내려다보지 마십시오.\n2. 다리는 화물을 든 채로만 건너십시오.\n3. 보내는 이가 같은 화물은 이어서 두지 마십시오.\n4. 누르지 않았는데 벨이 울린 집에는, 다른 화물을 든 채로 두지 마십시오.\n수칙은 변경되지 않았습니다."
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
