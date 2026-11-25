# 2026-11-25: floor 2's three wall reports, sharpened so each "어겼을 때" is a thing seen, and the third-knock rule finally
# has a report that shows it (02조, 204호, 사례 2). Play and judging do not change; the rules' wording in the hints and
# the company's summary changes with them (C++). User: "안된다 된다 ~해야한다가 규칙서 괴담의 핵심이잖아 그러면서 이게
# 불쾌감 주는 상상감을 줘야하고".
#
# Two runs, in this order. Each refuses to run twice.
#   1. Plain Python: rewrites Tools/content_seed/DT_UnchangedEvidence.json, then run
#      Tools/art/Floor02/NoteReadability/make_notes.py so the printed sheets on the wall say the same.
#        python update_evidence_1125_floor2_dread.py
#   2. In the editor, closed first, to change the DataTable and reimport the three printed sheets. Check SAVED=True:
#        UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
NOTES = os.path.join(HERE, "..", "art", "Floor02", "NoteReadability", "textures")

# name: (old text, new text)
CHANGES = {
    "EV-2-N1": (
        "현장 보고 · 탐사 02조 · 21:14\n위치: 2층 204호\n확인: 2회 노크 시 내부에서 똑같이 2회 응답함.\n"
        "사례 1. 응답이 나는 중 적재(조장) → 이후 조장의 노크마다 2회가 더 들림.\n사례 2. 응답이 그친 뒤 적재 → 이상 없음.",
        "현장 보고 · 탐사 02조 · 21:14\n위치: 2층 204호\n확인: 2회 노크 시 내부에서 똑같이 2회 응답함.\n"
        "사례 1. 응답이 나는 중 적재(조장) → 이후 조장의 노크마다 2회가 더 들림.\n"
        "사례 2. 응답을 확인하려고 1회 더 노크 → 안쪽에서 문고리가 천천히 돌아감. 문은 열리지 않음. 대원 손목 부상.\n"
        "사례 3. 응답이 그친 뒤 적재 → 이상 없음."),
    "EV-2-N2": (
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n"
        "사례 1. 불빛이 새는 동안 적재 → 대원 부상.\n사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음.",
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n"
        "사례 1. 불빛이 새는 동안 적재 → 상자를 놓는 손을 따라 문틈의 불빛이 한 뼘 올라옴. 대원 손등 부상.\n"
        "사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음."),
    "EV-2-N3": (
        "현장 보고 · 탐사 04조 · 19:02\n위치: 2층 208호\n확인: 이쪽이 노크하기 전에 내부에서 먼저 두드리는 경우가 있음.\n"
        "사례 1. 내부 소리에 맞춰 함께 노크 → 대원 손목 부상.\n사례 2. 소리가 멈춘 뒤 노크 → 이상 없음.",
        "현장 보고 · 탐사 04조 · 19:02\n위치: 2층 208호\n확인: 이쪽이 노크하기 전에 내부에서 먼저 두드리는 경우가 있음.\n"
        "사례 1. 내부 소리에 이어서 노크 → 두드리던 소리가 문 바로 앞, 손 닿는 높이로 내려옴. 대원 손목 부상.\n"
        "사례 2. 소리가 멈춘 뒤 노크 → 이상 없음."),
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
    for n in (1, 2, 3):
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
