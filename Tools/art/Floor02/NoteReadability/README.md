# Floor 2 notes and number-plate readability

The three wall notes EV-2-N1, EV-2-N2 and EV-2-N3 now show printed text from the project's current evidence table. They keep their original position, 22 x 28 cm footprint, aiming box, reading UI, availability and photo collection behaviour. The printed sheet sits 0.4 mm in front of its wall. No rule wording was rewritten.

`make_notes.py` reads `Tools/content_seed/DT_UnchangedEvidence.json` and writes PNG, editable SVG and `note_sources.json`. Windows Malgun Gothic and Python/Pillow are required. Rerun it whenever those evidence rows change; `inspect.py` in the Codex review workspace compares printed text against the imported runtime DataTable.

`build_notes.py` runs in Blender and exports the three FBX meshes and packed `Floor02_PrintedNotes.blend`. `import_assets.py` runs in Unreal with PIE stopped. It imports those meshes and textures and assigns diffuse, rough paper materials. The project already cooks `/Game/Unchanged/Art`.

The existing `SM_F2_NumberPlate` now uses dedicated `M_F2_NumberPlateFace` and `M_F2_NumberPlateRim` materials. Its size and digits are unchanged. The dark face uses roughness 0.92 and specular 0.05; the rim uses roughness 0.64. Other objects that use the old shared dark or metal materials are unaffected. Run this import after the base Floor02 asset importer, which can reset material assignments on the plate.

In C++, neon sign spill lights now follow the same occupied-floor range as other lights (both floors during a stair transition). Their emissive signage and flicker remain independent of corridor lamp failures. Floor 4's existing design explicitly retains green stairway guidance after its main lights go out. Floor 2's approved pictogram signs remain unchanged.

Validation: editor C++ build passed; existing EvidenceTable, NotesTakenAlong and Floor4Lamps automation tests passed. PIE checked all three printed meshes and exact runtime text; 202 and 203 number plates were photographed under different lighting. Actual screenshots and floor-visibility checks are in the Codex `floor2_1125/note_readability` workspace. No packaged-build test or new paid generation was performed.
