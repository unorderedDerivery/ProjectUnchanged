# Floor 2 profiled boards — approved November 24

Latest authoring source for `SM_F2_NoticeBoard` and `SM_F2_MapApproved`.
Both use satin aluminum extrusions, mitred corners, an inset gasket and separate printed surfaces. The notice-board backing is dark green felt. The approved directory bitmap and its diagram are unchanged.

Rebuild order: parent base assets, then `../ApprovedDetails`, then **this folder last**. Earlier builders also output the same two mesh names and would restore their superseded frames.

1. Run `make_posters.py` with Python/Pillow. The rules come from the project's EV-2-01 data row, with `rule_source.json` as a portable snapshot. Fonts: Windows Malgun Gothic.
2. Run Blender in background with `--python build_frames.py`. It uses the parent `geometry.py` and creates the packed Blend and FBX files.
3. Stop Unreal PIE. Run `import_frames.py` in the editor Python environment. FBX uses centimeters, +X front, +Z up, separate material slots. Legacy FBX scene-unit conversion is explicitly enabled on reimport.

Printed notices use lossless texture compression to retain fine ink. The map material reuses the exact approved directory texture. No extra Tripo generation or paid service was used.

Validated in PIE: both frames, close printed text, original F2 rule-reading interaction; unchanged directory diagram. Latest board work is asset-only. A packaged build has not been run.
