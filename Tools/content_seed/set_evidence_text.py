# Rewords records: sets RawText (or other named fields) of the rows named in a patch file, in the asset and in the seed json alike.
# For wording fixes that change nothing else; anything that changes what a record says or when it appears gets its own dated script.
# The patch is a json object {"EV-3-T3": "new text", "EV-3-N5": {"RecoveryDay": 3, "FoundAt": "..."}}; its path comes in UNCHANGED_EVIDENCE_PATCH.
# Run with the editor closed and check that SAVED=True is logged:
#   set UNCHANGED_EVIDENCE_PATCH=<patch.json>
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

with open(os.environ["UNCHANGED_EVIDENCE_PATCH"], encoding="utf-8") as f:
    NEW = json.load(f)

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
    missing = set(NEW) - {r["Name"] for r in rows}
    if missing:
        raise RuntimeError("no such rows: %s" % sorted(missing))
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] in NEW:
            # a plain string is the new text; an object sets the fields it names (RawText, FoundAt, RecoveryDay, DesignNote)
            change = NEW[r["Name"]]
            r.update({"RawText": change} if isinstance(change, str) else change)
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, text in NEW.items():
    want = {"RawText": text} if isinstance(text, str) else text
    if any(after.get(name, {}).get(field) != value for field, value in want.items()):
        raise RuntimeError("the change did not land for %s; not saving" % name)
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=%s rows=%s" % (saved, sorted(NEW)))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
