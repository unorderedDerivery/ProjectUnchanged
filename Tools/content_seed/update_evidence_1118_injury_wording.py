# 2026-11-18: the four reports that still said "대원 발목을 잡힘" say "대원 발목 부상", as floor 6's 12조 sheets do
# ("손 부상", "팔 부상"). EV-4-N4 and EV-5-N2 are the reports; EV-5-C4 and EV-6-C1 are what copied them onto the floor above,
# and are changed with them. Other crews are hurt in the body; only the player character's flowers wither.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

ROWS = {"EV-4-N4", "EV-5-N2", "EV-5-C4", "EV-6-C1"}
OLD = "대원 발목을 잡힘"
NEW = "대원 발목 부상"

library = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not library.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


def apply(rows):
    out = []
    done = set()
    for r in rows:
        r = dict(r)
        if r["Name"] in ROWS:
            if r["RawText"].count(OLD) != 1:
                raise RuntimeError("already applied, or %s no longer reads as expected" % r["Name"])
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            done.add(r["Name"])
        elif OLD in r["RawText"]:
            raise RuntimeError("%s says it too and is not on the list" % r["Name"])
        out.append(r)
    if done != ROWS:
        raise RuntimeError("missing rows: %s" % sorted(ROWS - done))
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name in sorted(ROWS):
    if NEW not in after[name]["RawText"] or OLD in after[name]["RawText"]:
        raise RuntimeError("the change did not land for %s; not saving" % name)
    unreal.log_warning(name + " -> " + after[name]["RawText"].split("\n")[3])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
