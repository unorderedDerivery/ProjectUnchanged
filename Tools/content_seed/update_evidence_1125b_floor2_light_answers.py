# 2026-11-25 (second): 01조's report at 202 said only what the board's rule 3 already says. It now also says what the
# game does and the board does not: the second knock lights the door at once (UnchangedDeliverySubsystem::KnockDoor). So
# the knock that rule 1 asks for is what calls it to the door. Play and judging do not change.
# User: "2번은 좀 심각한거 같고" / "2번 진행해줘".
#
# Two runs, in this order. Each refuses to run twice.
#   1. Plain Python: rewrites Tools/content_seed/DT_UnchangedEvidence.json, then run
#      Tools/art/Floor02/NoteReadability/make_notes.py so the printed sheet on the wall says the same.
#   2. In the editor, closed first. Check SAVED=True:
#        UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
NOTES = os.path.join(HERE, "..", "art", "Floor02", "NoteReadability", "textures")

# name: (old text, new text)
CHANGES = {
    "EV-2-N2": (
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n"
        "사례 1. 불빛이 새는 동안 적재 → 상자를 놓는 손을 따라 문틈의 불빛이 한 뼘 올라옴. 대원 손등 부상.\n"
        "사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음.",
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 해당 호실은 단전 상태임. 2회째 노크와 동시에 문 아래로 불빛이 켜짐.\n"
        "사례 1. 불빛이 새는 동안 적재 → 상자를 놓는 손을 따라 문틈의 불빛이 한 뼘 올라옴. 대원 손등 부상.\n"
        "사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음."),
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
    for n in (2,):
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
