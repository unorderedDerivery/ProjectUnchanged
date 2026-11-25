# 2026-11-26: floor 5's company delivery record said 03조 delivered on floor 5, while 11조's report on the same floor rules
# out reports under 03조's name there ("03조의 배정은 3층까지임"), which is how its fakes are told apart. The real record's
# first line is now 09조 (the team whose report hangs by floor 5's board), and so is the fake that copies that line five
# times (EV-5-C3). No printed sheet carries these.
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
    "EV-5-N7": [
        "5층 배송 기록 · 회사 보관용\n\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-2 · 탐사 05조 · 송장 506 · 벽의 문패 506 · 물에 비친 문패 508 · 벽의 506에 둠 · 결과: 미복귀\n05-3 · 탐사 07조 · 송장 506 · 벽의 문패 508 · 물에 비친 문패 506 · 물의 506에 둠 · 결과: 복귀\n05-4 · 탐사 08조 · 송장 507 · 벽의 문패 507 · 물에 비친 문패 505 · 벽의 507에 둠 · 결과: 미복귀\n05-5 · 탐사 11조 · 송장 502 · 벽의 문패 504 · 물에 비친 문패 502 · 물의 502에 둠 · 결과: 복귀",
        "5층 배송 기록 · 회사 보관용\n\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-2 · 탐사 05조 · 송장 506 · 벽의 문패 506 · 물에 비친 문패 508 · 벽의 506에 둠 · 결과: 미복귀\n05-3 · 탐사 07조 · 송장 506 · 벽의 문패 508 · 물에 비친 문패 506 · 물의 506에 둠 · 결과: 복귀\n05-4 · 탐사 08조 · 송장 507 · 벽의 문패 507 · 물에 비친 문패 505 · 벽의 507에 둠 · 결과: 미복귀\n05-5 · 탐사 11조 · 송장 502 · 벽의 문패 504 · 물에 비친 문패 502 · 물의 502에 둠 · 결과: 복귀"
    ],
    "EV-5-C3": [
        "5층 배송 기록 · 회사 보관용\n\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀",
        "5층 배송 기록 · 회사 보관용\n\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-1 · 탐사 09조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀"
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
